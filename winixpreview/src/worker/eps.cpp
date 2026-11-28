// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include "rendering.h"
#include <QFile>
#include <QFileInfo>
#include <QLibrary>
#include <QTemporaryDir>
#include <QtEndian>
#include <cmath>
#if WINIXPREVIEW_WITH_GHOSTSCRIPT
#include <gserrors.h>
#include <iapi.h>
#endif

namespace WinixPreview {
namespace {
constexpr auto GhostscriptUnavailable = "EPS preview requires Ghostscript 10 and a build with Ghostscript support.";

bool epsHeader(const QByteArray &data)
{
    const auto line = data.first(qMin<qsizetype>(data.size(), 128)).split('\n').first();
    return line.startsWith("%!PS-Adobe-") && line.contains(" EPSF-");
}

bool binaryEpsHeader(const QByteArray &data)
{
    return data.startsWith("\xc5\xd0\xd3\xc6");
}

#if WINIXPREVIEW_WITH_GHOSTSCRIPT
constexpr qsizetype DscWindow = 65536;

QSizeF dscBounds(QByteArray data)
{
    QSizeF standard;
    data.replace('\r', '\n');
    for (const auto &line : data.split('\n')) {
        const bool precise = line.startsWith("%%HiResBoundingBox:");
        if (!precise && !line.startsWith("%%BoundingBox:")) {
            continue;
        }
        const auto values = line.mid(line.indexOf(':') + 1).simplified().split(' ');
        if (values.size() != 4) {
            continue;
        }
        double coordinates[4];
        bool valid = true;
        for (int index = 0; index < 4; ++index) {
            bool ok = false;
            coordinates[index] = values[index].toDouble(&ok);
            valid = valid && ok && std::abs(coordinates[index]) <= 1000000;
        }
        const QSizeF bounds(coordinates[2] - coordinates[0], coordinates[3] - coordinates[1]);
        if (valid && !bounds.isEmpty()) {
            if (precise) {
                return bounds;
            }
            standard = bounds;
        }
    }
    return standard;
}

QSizeF epsBounds(const Input &input)
{
    QFile file(input.path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    qint64 offset = 0;
    qint64 length = file.size();
    auto header = input.prefix;
    if (binaryEpsHeader(header)) {
        if (header.size() < 30) {
            return {};
        }
        offset = qFromLittleEndian<quint32>(header.constData() + 4);
        length = qFromLittleEndian<quint32>(header.constData() + 8);
        if (offset < 30 || length <= 0 || offset + length > file.size() || !file.seek(offset)) {
            return {};
        }
        header = file.read(qMin<qint64>(length, DscWindow));
    }
    if (!epsHeader(header)) {
        return {};
    }
    const auto endComments = header.indexOf("%%EndComments");
    const auto bounds = dscBounds(endComments < 0 ? header : header.first(endComments));
    if (!bounds.isEmpty() || length <= DscWindow) {
        return bounds.isEmpty() ? dscBounds(header) : bounds;
    }
    if (!file.seek(offset + length - DscWindow)) {
        return {};
    }
    return dscBounds(file.read(DscWindow));
}

int endOfInput(void *, char *, int)
{
    return 0;
}

int discardOutput(void *, const char *, int length)
{
    return length;
}

bool rasterize(QLibrary &library, const QByteArray &input, const QByteArray &output, QSize target)
{
    const auto create = reinterpret_cast<decltype(&gsapi_new_instance)>(library.resolve("gsapi_new_instance"));
    const auto setStdio = reinterpret_cast<decltype(&gsapi_set_stdio)>(library.resolve("gsapi_set_stdio"));
    const auto initialize = reinterpret_cast<decltype(&gsapi_init_with_args)>(library.resolve("gsapi_init_with_args"));
    const auto finish = reinterpret_cast<decltype(&gsapi_exit)>(library.resolve("gsapi_exit"));
    const auto destroy = reinterpret_cast<decltype(&gsapi_delete_instance)>(library.resolve("gsapi_delete_instance"));
    if (!create || !setStdio || !initialize || !finish || !destroy) {
        return false;
    }
    void *instance = nullptr;
    if (create(&instance, nullptr) < 0) {
        return false;
    }
    const std::unique_ptr<void, decltype(destroy)> interpreter(instance, destroy);
    if (setStdio(instance, endOfInput, discardOutput, discardOutput) < 0) {
        return false;
    }
    QList<QByteArray> arguments{
        "gs", "-q", "-dSAFER", "-dBATCH", "-dNOPAUSE", "-dEPSFitPage", "-dFIXEDMEDIA",
        "-dFirstPage=1", "-dLastPage=1", "-sDEVICE=ppmraw", "-r72",
        "-g" + QByteArray::number(target.width()) + "x" + QByteArray::number(target.height()),
        "--permit-file-read=" + input, "--permit-file-write=" + output, "-sOutputFile=" + output, "-f", input,
    };
    QList<char *> argv;
    for (auto &argument : arguments) {
        argv.append(argument.data());
    }
    argv.append(nullptr);
    const int status = initialize(instance, static_cast<int>(arguments.size()), argv.data());
    if (status == gs_error_Info) {
        return false;
    }
    const int exitStatus = finish(instance);
    return (status == 0 || status == gs_error_Quit) && exitStatus == 0;
}
#endif

class EpsBackend final : public Backend {
public:
    QJsonObject open(const Input &input) override
    {
#if WINIXPREVIEW_WITH_GHOSTSCRIPT
        if (!m_library.load()) {
            return {{"error", GhostscriptUnavailable}};
        }
        m_bounds = epsBounds(input);
        if (m_bounds.isEmpty()) {
            return {{"error", "EPS preview requires a valid DSC bounding box."}};
        }
        m_path = QFile::encodeName(input.path);
        return pageMetadata(1, m_bounds, QStringLiteral("eps"));
#else
        Q_UNUSED(input)
        return {{"error", GhostscriptUnavailable}};
#endif
    }
    Message handle(const QJsonObject &request) override
    {
#if WINIXPREVIEW_WITH_GHOSTSCRIPT
        if (request.value("op") != "render" || request.value("page").toInt(-1) != 0) {
            return errorMessage(QStringLiteral("Invalid EPS page."));
        }
        const auto target = boundedRenderSize(m_bounds, request);
        const QTemporaryDir directory;
        if (target.isEmpty() || !directory.isValid()) {
            return errorMessage(QStringLiteral("Could not prepare bounded EPS output."));
        }
        const auto path = directory.filePath(QStringLiteral("page.ppm"));
        if (!rasterize(m_library, m_path, QFile::encodeName(path), target)
            || QFileInfo(path).size() > static_cast<qint64>(target.width()) * target.height() * 3 + 1024) {
            return errorMessage(QStringLiteral("Ghostscript could not render this EPS within the preview limits."));
        }
        QImageReader reader(path, "ppm");
        if (reader.size() != target) {
            return errorMessage(QStringLiteral("Ghostscript returned unexpected EPS dimensions."));
        }
        return imageMessage(reader.read(), 0);
#else
        Q_UNUSED(request)
        return errorMessage(QString::fromLatin1(GhostscriptUnavailable));
#endif
    }
private:
#if WINIXPREVIEW_WITH_GHOSTSCRIPT
    QLibrary m_library{QStringLiteral("gs"), 10};
    QSizeF m_bounds;
    QByteArray m_path;
#endif
};
}

BackendDescriptor epsBackend()
{
    return {"eps", {"image/x-eps"}, [](const Input &input) {
        return epsHeader(input.prefix) || binaryEpsHeader(input.prefix);
    }, [] { return std::make_unique<EpsBackend>(); }};
}

bool epsRenderingAvailable()
{
#if WINIXPREVIEW_WITH_GHOSTSCRIPT
    QLibrary library(QStringLiteral("gs"), 10);
    const bool available = library.load();
    if (available) {
        library.unload();
    }
    return available;
#else
    return false;
#endif
}
}
