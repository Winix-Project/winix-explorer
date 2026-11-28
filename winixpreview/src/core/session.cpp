// SPDX-License-Identifier: GPL-3.0-or-later
#include <winixpreview/session.h>
#include <winixpreview/settings.h>
#include "../inputlimits.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTemporaryFile>
#include <QtConcurrentRun>
#include <memory>
#include <utility>
#include <fcntl.h>
#include <linux/magic.h>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <unistd.h>

namespace WinixPreview {
namespace {
struct OpenedFile {
    int fd = -1;
    QString error;
    bool network = false;
    ~OpenedFile() { if (fd >= 0) { ::close(fd); } }
};

QString validateFile(int fd, qint64 inputSizeLimit)
{
    struct stat info {};
    if (fd < 0 || ::fstat(fd, &info) != 0 || !S_ISREG(info.st_mode) || info.st_size < 0) {
        return QStringLiteral("Select a readable regular file.");
    }
    if (info.st_size > inputSizeLimit) {
        return previewSizeLimitError(inputSizeLimit);
    }
    return {};
}

QStringList sandboxArguments(const QString &worker, const QString &bwrap, bool hasInput)
{
    QStringList args{QStringLiteral("--user"), QStringLiteral("--scope"), QStringLiteral("--quiet"),
        QStringLiteral("--collect"), QStringLiteral("-p"), QStringLiteral("MemoryMax=512M"),
        QStringLiteral("-p"), QStringLiteral("MemorySwapMax=0"),
        QStringLiteral("-p"), QStringLiteral("TasksMax=32"), QStringLiteral("-p"), QStringLiteral("CPUQuota=100%"), bwrap,
        QStringLiteral("--unshare-user"), QStringLiteral("--unshare-pid"), QStringLiteral("--unshare-ipc"),
        QStringLiteral("--unshare-net"), QStringLiteral("--disable-userns"), QStringLiteral("--die-with-parent"),
        QStringLiteral("--new-session"), QStringLiteral("--cap-drop"), QStringLiteral("ALL"), QStringLiteral("--clearenv"),
        QStringLiteral("--ro-bind"), QStringLiteral("/usr"), QStringLiteral("/usr"),
        QStringLiteral("--symlink"), QStringLiteral("usr/bin"), QStringLiteral("/bin"),
        QStringLiteral("--symlink"), QStringLiteral("usr/lib"), QStringLiteral("/lib"),
        QStringLiteral("--symlink"), QStringLiteral("usr/lib64"), QStringLiteral("/lib64"),
        QStringLiteral("--ro-bind-try"), QStringLiteral("/etc/fonts"), QStringLiteral("/etc/fonts"),
        QStringLiteral("--ro-bind-try"), QStringLiteral("/var/cache/fontconfig"), QStringLiteral("/var/cache/fontconfig"),
        QStringLiteral("--ro-bind-try"), QStringLiteral("/etc/alternatives"), QStringLiteral("/etc/alternatives"),
        QStringLiteral("--ro-bind-try"), QStringLiteral("/etc/ImageMagick-7"), QStringLiteral("/etc/ImageMagick-7"),
        QStringLiteral("--proc"), QStringLiteral("/proc"), QStringLiteral("--dev"), QStringLiteral("/dev"),
        QStringLiteral("--size"), QStringLiteral("67108864"), QStringLiteral("--tmpfs"), QStringLiteral("/tmp"),
        QStringLiteral("--setenv"), QStringLiteral("HOME"), QStringLiteral("/tmp"),
        QStringLiteral("--setenv"), QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("offscreen"),
        QStringLiteral("--setenv"), QStringLiteral("XDG_RUNTIME_DIR"), QStringLiteral("/tmp/runtime"),
        QStringLiteral("--ro-bind"), worker, QStringLiteral("/app/winixpreview-worker"),
        QStringLiteral("--chdir"), QStringLiteral("/tmp")};
    if (hasInput) {
        args << QStringLiteral("--ro-bind-fd") << QStringLiteral("3") << QStringLiteral("/input/document");
    }
    args << QStringLiteral("/app/winixpreview-worker");
    return args;
}
}
Session::Session(QObject *parent) : QObject(parent)
{
    m_deadline.setSingleShot(true);
    connect(&m_deadline, &QTimer::timeout, this, [this] { fail(tr("Preview exceeded its time limit.")); });
}
Session::~Session()
{
    cancel();
    for (auto process : findChildren<QProcess *>(QString(), Qt::FindDirectChildrenOnly)) {
        if (process->state() != QProcess::NotRunning) {
            process->kill();
            process->waitForFinished(1000);
        }
    }
}
void Session::setWorkerExecutable(const QString &path)
{
    m_workerPath = path;
}
void Session::setVideoThumbnailPolicy(const VideoThumbnailPolicy &policy)
{
    m_thumbnailPolicy = policy;
}
QString Session::workerExecutable() const
{
    if (!m_workerPath.isEmpty()) {
        return m_workerPath;
    }
    const QString beside = QCoreApplication::applicationDirPath() + QStringLiteral("/winixpreview-worker");
    if (QFileInfo::exists(beside)) {
        return beside;
    }
    const QString relative = QCoreApplication::applicationDirPath() + QStringLiteral("/../libexec/winixpreview/winixpreview-worker");
    if (QFileInfo::exists(relative)) {
        return relative;
    }
    return QStringLiteral(WINIXPREVIEW_LIBEXECDIR "/winixpreview-worker");
}
void Session::open(const QUrl &url)
{
    open(url, Settings::instance()->options());
}
void Session::open(const QUrl &url, const PreviewOptions &options)
{
    if (!url.isLocalFile()) {
        fail(tr("This release previews local files. Download this item first."));
        return;
    }
    m_options = options;
    openPath(url.toLocalFile(), url.fileName(), false);
}
void Session::openNetworkPath(const QString &path, const QString &name)
{
    m_options = Settings::instance()->options();
    openPath(path, name, true);
}
void Session::openSnapshot(std::unique_ptr<QTemporaryFile> snapshot, const QString &name)
{
    cancel();
    m_capabilitiesOnly = false;
    m_stderr.clear();
    m_sourceName = name.left(512);
    m_options = Settings::instance()->options();
    const auto inputSizeLimit = Settings::instance()->previewSizeLimit();
    // Bubblewrap resolves the descriptor to its source path before binding it.
    // Keep the private name alive until the worker handshake confirms the bind.
    if (!snapshot || !snapshot->isOpen()) {
        fail(tr("The temporary preview file could not be opened."));
        return;
    }
    const auto path = QFile::encodeName(snapshot->fileName());
    m_inputFd = ::open(path.constData(), O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW);
    struct stat original {}, reopened {};
    if (m_inputFd < 0 || ::fstat(snapshot->handle(), &original) != 0 || ::fstat(m_inputFd, &reopened) != 0
        || original.st_dev != reopened.st_dev || original.st_ino != reopened.st_ino) {
        fail(tr("The temporary preview file could not be opened."));
        return;
    }
    const QString error = validateFile(m_inputFd, inputSizeLimit);
    if (!error.isEmpty()) {
        fail(error);
        return;
    }
    m_snapshot = std::move(snapshot);
    startWorker(inputSizeLimit);
}
void Session::queryCapabilities()
{
    cancel();
    m_capabilitiesOnly = true;
    m_stderr.clear();
    m_sourceName.clear();
    startWorker(DefaultPreviewSizeLimit);
}
void Session::cancel()
{
    ++m_generation;
    m_deadline.stop();
    m_requests.clear();
    m_reader.clear();
    m_pendingId = 0;
    m_handshake = false;
    m_networkInput = false;
    if (m_inputFd >= 0) {
        ::close(m_inputFd);
        m_inputFd = -1;
    }
    m_snapshot.reset();
    if (m_process) {
        QProcess *old = m_process;
        m_process = nullptr;
        old->disconnect(this);
        connect(old, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), old, &QObject::deleteLater);
        if (old->state() == QProcess::NotRunning) {
            old->deleteLater();
        } else {
            old->kill();
        }
    }
}
void Session::fail(const QString &message)
{
    cancel();
    Q_EMIT failed(message);
}
void Session::openPath(const QString &path, const QString &name, bool networkPath)
{
    cancel();
    m_capabilitiesOnly = false;
    m_stderr.clear();
    m_sourceName = name.left(512);
    const auto inputSizeLimit = Settings::instance()->previewSizeLimit();
    const auto generation = m_generation;
    auto watcher = new QFutureWatcher<std::shared_ptr<OpenedFile>>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, generation, inputSizeLimit] {
        const auto opened = watcher->result();
        watcher->deleteLater();
        if (generation != m_generation) {
            return;
        }
        if (!opened->error.isEmpty()) {
            fail(opened->error);
            return;
        }
        m_networkInput = opened->network;
        m_inputFd = std::exchange(opened->fd, -1);
        startWorker(inputSizeLimit);
    });
    m_deadline.start(networkPath ? 20000 : 12000);
    watcher->setFuture(QtConcurrent::run([path = QFile::encodeName(path), networkPath, inputSizeLimit] {
        auto opened = std::make_shared<OpenedFile>();
        // Pin the inode before starting the decoder. Opening happens outside the GUI thread.
        opened->fd = ::open(path.constData(), O_RDONLY | O_CLOEXEC | O_NONBLOCK);
        struct statfs fs {};
        if (opened->fd >= 0 && ::fstatfs(opened->fd, &fs) == 0) {
            const auto type = static_cast<unsigned long>(fs.f_type);
            const bool networkFuse = type == FUSE_SUPER_MAGIC
                && (networkPath || QStorageInfo(QFile::decodeName(path)).fileSystemType() == "fuse.sshfs");
            opened->network = type == NFS_SUPER_MAGIC || type == SMB_SUPER_MAGIC
                || type == CIFS_SUPER_MAGIC || type == SMB2_SUPER_MAGIC || networkFuse;
        }
        if (networkPath && !opened->network) {
            opened->error = QStringLiteral("The network file could not be opened for direct reading.");
            return opened;
        }
        opened->error = validateFile(opened->fd, inputSizeLimit);
        return opened;
    }));
}
void Session::startWorker(qint64 inputSizeLimit)
{
    const QString worker = QFileInfo(workerExecutable()).absoluteFilePath();
    const QString bwrap = QFileInfo(worker).absolutePath() + QStringLiteral("/winixpreview-bwrap");
    const QString systemdRun = QStandardPaths::findExecutable(QStringLiteral("systemd-run"));
    if (!QFileInfo(worker).isExecutable() || !QFileInfo(bwrap).isExecutable() || systemdRun.isEmpty()) {
        fail(tr("Install the complete Winix Preview runtime and a systemd user session."));
        return;
    }
    const auto args = sandboxArguments(worker, bwrap, !m_capabilitiesOnly);
    auto process = new QProcess(this);
    m_process = process;
    QProcess::UnixProcessParameters unixParameters;
    unixParameters.flags = QProcess::UnixProcessFlag::CloseFileDescriptors;
    unixParameters.lowestFileDescriptorToClose = 4;
    process->setUnixProcessParameters(unixParameters);
    const int inputFd = m_inputFd;
    process->setChildProcessModifier([inputFd] {
        if (inputFd >= 0) {
            if (::dup2(inputFd, 3) < 0 || ::fcntl(3, F_SETFD, 0) < 0) {
                ::_exit(125);
            }
        }
    });
    connect(process, &QProcess::started, this, [this, process] {
        if (process == m_process && m_inputFd >= 0) {
            ::close(m_inputFd);
            m_inputFd = -1;
        }
    });
    connect(process, &QProcess::readyReadStandardError, this, [this, process] {
        if (process == m_process) {
            const auto data = process->readAllStandardError();
            if (m_stderr.size() < 4096) {
                m_stderr += data.left(4096 - m_stderr.size());
            }
        }
    });
    connect(process, &QProcess::readyReadStandardOutput, this, [this, process, inputSizeLimit] {
        readWorkerOutput(process, inputSizeLimit);
    });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (process == m_process && error == QProcess::FailedToStart) {
            fail(tr("Could not start the sandbox launcher."));
        }
    });
    connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
        [this, process](int, QProcess::ExitStatus) {
            if (process == m_process) {
                const QString details = QString::fromLocal8Bit(m_stderr).trimmed().left(800);
                fail(tr("Preview process stopped. %1").arg(details));
            }
        });
    m_deadline.start(12000);
    process->start(systemdRun, args);
}

void Session::readWorkerOutput(QProcess *process, qint64 inputSizeLimit)
{
    while (process == m_process && process->bytesAvailable() > 0) {
        QList<Message> messages;
        QString error;
        if (!m_reader.append(process->read(64 * 1024), messages, error)) {
            fail(error);
            return;
        }
        for (const auto &message : messages) {
            // A signal handler can cancel or replace this worker.
            if (process != m_process) {
                return;
            }
            if (!m_handshake) {
                handleWorkerHello(message.header, inputSizeLimit);
            } else {
                dispatchWorkerReply(message);
                if (process == m_process) {
                    sendNext();
                }
            }
        }
    }
}

void Session::handleWorkerHello(const QJsonObject &header, qint64 inputSizeLimit)
{
    if (header.value("protocol").toInt() != ProtocolVersion || header.value("op") != "hello") {
        fail(tr("Incompatible worker protocol."));
        return;
    }
    if (inputSizeLimit != DefaultPreviewSizeLimit && !header.value("configurableInputLimit").toBool()) {
        fail(tr("Update the Winix Preview worker to use a custom preview size limit."));
        return;
    }
    m_handshake = true;
    m_deadline.stop();
    m_snapshot.reset();
    request({{"op", m_capabilitiesOnly ? "capabilities" : "open"},
        {"name", m_sourceName}, {"options", m_options.toJson()},
        {"thumbnailPolicy", m_thumbnailPolicy.toJson()}, {"inputLimitBytes", inputSizeLimit}});
}

void Session::dispatchWorkerReply(const Message &message)
{
    const auto &header = message.header;
    if (header.value("id").toInteger() != m_pendingId || m_pendingId == 0) {
        fail(tr("Unexpected worker response."));
        return;
    }
    m_pendingId = 0;
    m_deadline.stop();
    if (header.contains("error")) {
        fail(header.value("error").toString());
        return;
    }
    const auto op = header.value("op").toString();
    if (op == "open") {
        Q_EMIT ready(header);
    } else if (op == "capabilities") {
        Q_EMIT capabilities(header);
    } else {
        Q_EMIT reply(header, message.payload);
    }
}

void Session::request(QJsonObject request)
{
    if (!m_handshake || !m_process) {
        return;
    }
    if (m_requests.size() >= 16) {
        fail(tr("Too many pending preview requests."));
        return;
    }
    request.insert("id", m_nextId++);
    m_requests.enqueue(request);
    sendNext();
}
void Session::sendNext()
{
    if (!m_process || m_pendingId || m_requests.isEmpty()) {
        return;
    }
    const auto request = m_requests.dequeue();
    m_pendingId = request.value("id").toInteger();
    const auto frame = encodeMessage({request, {}});
    if (frame.isEmpty() || m_process->write(frame) != frame.size()) {
        fail(tr("Could not send preview request."));
        return;
    }
    m_deadline.start(m_networkInput ? 20000 : 8000);
}
}
