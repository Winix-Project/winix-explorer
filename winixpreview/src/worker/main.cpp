// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include "../inputlimits.h"
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QMimeDatabase>
#include <QSocketNotifier>
#include <seccomp.h>
#include <cerrno>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <unistd.h>

using namespace WinixPreview;
namespace {
bool restrictSystemCalls()
{
    const auto filter = seccomp_init(SCMP_ACT_ALLOW);
    if (!filter) {
        return false;
    }
    const char *blocked[] = {"execve", "execveat", "socket", "socketpair", "connect", "ptrace", "mount", "umount2",
        "unshare", "setns", "bpf", "keyctl", "process_vm_readv", "process_vm_writev", "io_uring_setup"};
    bool valid = seccomp_attr_set(filter, SCMP_FLTATR_CTL_TSYNC, 1) == 0;
    for (const auto name : blocked) {
        const int syscall = seccomp_syscall_resolve_name(name);
        if (syscall != __NR_SCMP_ERROR) {
            valid = valid && seccomp_rule_add(filter, SCMP_ACT_ERRNO(EPERM), syscall, 0) == 0;
        }
    }
    valid = valid && seccomp_load(filter) == 0;
    seccomp_release(filter);
    return valid;
}
bool writeMessage(const Message &message)
{
    const QByteArray bytes = encodeMessage(message);
    if (bytes.isEmpty()) {
        return false;
    }
    qsizetype offset = 0;
    while (offset < bytes.size()) {
        const auto written = ::write(STDOUT_FILENO, bytes.constData() + offset, static_cast<size_t>(bytes.size() - offset));
        if (written < 0 && errno == EINTR) {
            continue;
        }
        if (written <= 0) {
            return false;
        }
        offset += written;
    }
    return true;
}
}
int main(int argc, char **argv)
{
    // Refuse direct use. The launcher creates this read-only mount inside its namespace.
    if (QFile::exists(QStringLiteral("/home")) || qEnvironmentVariable("QT_QPA_PLATFORM") != "offscreen") {
        return 125;
    }
    QDir().mkdir(QStringLiteral("/tmp/runtime"));
    QFile::setPermissions(QStringLiteral("/tmp/runtime"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    QApplication app(argc, argv);
    // Embedded images retain this budget; standalone image reads raise it
    // temporarily through StandaloneImageAllocationLimit.
    QImageReader::setAllocationLimit(96);
    if (::prctl(PR_SET_DUMPABLE, 0) != 0 || !restrictSystemCalls()) {
        return 126;
    }
    const int socket = ::socket(AF_INET, SOCK_STREAM, 0);
    if (socket >= 0 || errno != EPERM) {
        if (socket >= 0) { ::close(socket); }
        return 126;
    }
    if (!writeMessage({{{"op", "hello"}, {"protocol", ProtocolVersion}, {"configurableInputLimit", true}}, {}})) {
        return 1;
    }
    MessageReader reader;
    std::unique_ptr<Backend> backend;
    QSocketNotifier notifier(STDIN_FILENO, QSocketNotifier::Read);
    QObject::connect(&notifier, &QSocketNotifier::activated, &app, [&] {
        char buffer[16384];
        const auto size = ::read(STDIN_FILENO, buffer, sizeof buffer);
        if (size <= 0) {
            app.quit();
            return;
        }
        QList<Message> messages;
        QString error;
        if (!reader.append(QByteArray(buffer, size), messages, error)) {
            app.exit(2);
            return;
        }
        for (const auto &message : messages) {
            const auto &request = message.header;
            const QString op = request.value("op").toString();
            Message response;
            if (!message.payload.isEmpty()) {
                response = errorMessage(QStringLiteral("Requests cannot contain binary payloads."));
            } else if (op == "capabilities") {
                response.header = capabilities();
            } else if (op == "open") {
                const auto optionsValue = request.value("options");
                const auto options = PreviewOptions::fromJson(optionsValue.toObject());
                const auto policyValue = request.value("thumbnailPolicy");
                const auto policy = VideoThumbnailPolicy::fromJson(policyValue.toObject());
                const auto sizeLimitValue = request.value("inputLimitBytes");
                const auto inputSizeLimit = sizeLimitValue.isUndefined() ? DefaultPreviewSizeLimit : sizeLimitValue.toInteger(-1);
                if (!isPreviewSizeLimit(inputSizeLimit)) {
                    response = errorMessage(QStringLiteral("Invalid preview size limit."));
                } else if ((!optionsValue.isUndefined() && !optionsValue.isObject()) || !options
                    || (!policyValue.isUndefined() && !policyValue.isObject()) || !policy) {
                    response = errorMessage(QStringLiteral("Invalid preview options."));
                } else {
                    QFile file(QStringLiteral("/input/document"));
                    if (!file.open(QIODevice::ReadOnly)) {
                        response = errorMessage(QStringLiteral("No input file was provided by the sandbox."));
                    } else if (const auto fileSize = file.size(); fileSize > inputSizeLimit) {
                        response = errorMessage(previewSizeLimitError(inputSizeLimit));
                    } else {
                        const auto prefix = file.read(65536);
                        const auto name = request.value("name").toString().left(512);
                        const QString mime = QMimeDatabase().mimeTypeForFileNameAndData(name, prefix).name();
                        const Input input{file.fileName(), name, mime, prefix, *options, *policy};
                        for (const auto &descriptor : backendRegistry()) {
                            if (descriptor.matches(input)) {
                                backend = descriptor.create();
                                response.header = backend->open(input);
                                break;
                            }
                        }
                        response.header.insert("mime", mime);
                        response.header.insert("name", name);
                        response.header.insert("fileSize", fileSize);
                    }
                }
            } else if (backend) {
                response = backend->handle(request);
            } else {
                response = errorMessage(QStringLiteral("Open a document before requesting content."));
            }
            response.header.insert("id", request.value("id"));
            response.header.insert("op", op);
            if (op == "render") {
                response.header.insert("requestWidth", request.value("width"));
            }
            if (!writeMessage(response)) {
                app.exit(3);
                return;
            }
        }
    });
    return app.exec();
}
