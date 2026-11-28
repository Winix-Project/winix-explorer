// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include "powerpointgraphics.h"
#include "rendering.h"
#include <QDeadlineTimer>
#include <QFile>
#include <QStringDecoder>
#include <archive.h>
#include <archive_entry.h>
#include <quickjs.h>
#include <array>
#include <cerrno>
#include <cmath>
#include <iconv.h>

namespace WinixPreview {
namespace {
constexpr qint64 MiB = 1024 * 1024;
constexpr qint64 MaxPresentationBytes = 256 * MiB;
constexpr qint64 MaxLegacyBytes = 64 * MiB;
constexpr qint64 MaxTextBytes = 16 * MiB;
constexpr qint64 MaxAssetBytes = 24 * MiB;
constexpr int MaxSlideEdge = 2560;
constexpr auto CompoundSignature = "\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1";
constexpr auto LegacyMime = "application/vnd.ms-powerpoint";
constexpr auto PresentationMime = "application/vnd.openxmlformats-officedocument.presentationml.presentation";

class JsValue {
public:
    JsValue(JSContext *context, JSValue value) : m_context(context), m_value(value) {}
    ~JsValue() { JS_FreeValue(m_context, m_value); }
    JsValue(const JsValue &) = delete;
    JsValue &operator=(const JsValue &) = delete;
    JSValue get() const { return m_value; }
private:
    JSContext *m_context;
    JSValue m_value;
};

QByteArray jsString(JSContext *context, JSValueConst value, qsizetype limit)
{
    size_t size = 0;
    const char *utf8 = JS_ToCStringLen(context, &size, value);
    if (!utf8) {
        return {};
    }
    const QByteArray result = size <= static_cast<size_t>(limit) ? QByteArray(utf8, static_cast<qsizetype>(size)) : QByteArray();
    JS_FreeCString(context, utf8);
    return result;
}

QByteArrayView jsBytes(JSContext *context, JSValueConst value, qint64 limit)
{
    size_t size = 0;
    const auto *data = JS_GetUint8Array(context, &size, value);
    if (!data || size > static_cast<size_t>(limit)) {
        return {};
    }
    return {reinterpret_cast<const char *>(data), static_cast<qsizetype>(size)};
}

JSValue jsUtf8(JSContext *context, QByteArrayView bytes)
{
    return JS_NewStringLen(context, bytes.isEmpty() ? "" : bytes.data(), static_cast<size_t>(bytes.size()));
}

JSValue decodeLegacyText(JSContext *context, QByteArrayView input, const QByteArray &encoding, bool fatal)
{
    static const QRegularExpression allowed(QStringLiteral(
        R"(^(windows-125[0-8]|windows-874|shift_jis|gbk|gb18030|big5|euc-kr|ibm866|macintosh|koi8-[ru]|iso-8859-[1-9][0-9]?)$)"));
    if (!allowed.match(QString::fromLatin1(encoding)).hasMatch()) {
        return JS_ThrowRangeError(context, "Unsupported PowerPoint text encoding");
    }
    iconv_t converter = iconv_open("UTF-8", encoding.constData());
    if (converter == reinterpret_cast<iconv_t>(-1)) {
        return JS_ThrowRangeError(context, "Unavailable PowerPoint text encoding");
    }
    auto *next = const_cast<char *>(input.data());
    auto remaining = static_cast<size_t>(input.size());
    std::array<char, 4096> buffer;
    QByteArray decoded;
    bool valid = true;
    while (remaining && decoded.size() <= MaxTextBytes) {
        auto *out = buffer.data();
        size_t available = buffer.size();
        const auto result = iconv(converter, &next, &remaining, &out, &available);
        decoded.append(buffer.data(), out - buffer.data());
        if (result != static_cast<size_t>(-1) || errno == E2BIG) {
            continue;
        }
        if (fatal || (errno != EILSEQ && errno != EINVAL)) {
            valid = false;
            break;
        }
        decoded.append("\xEF\xBF\xBD");
        ++next;
        --remaining;
    }
    iconv_close(converter);
    return valid && decoded.size() <= MaxTextBytes ? jsUtf8(context, decoded)
        : JS_ThrowTypeError(context, "Invalid or oversized PowerPoint text");
}

JSValue decodeText(JSContext *context, JSValueConst, int argc, JSValueConst *argv)
{
    if (argc != 3) {
        return JS_ThrowTypeError(context, "Invalid PowerPoint text request");
    }
    auto input = jsBytes(context, argv[0], MaxTextBytes);
    if (input.isNull()) {
        return JS_ThrowRangeError(context, "PowerPoint text exceeds its byte limit");
    }
    auto name = jsString(context, argv[1], 40);
    const bool fatal = JS_ToBool(context, argv[2]);
    if (name == "utf-8" || name == "utf8") {
        if (input.startsWith("\xEF\xBB\xBF")) {
            input = input.sliced(3);
        }
        if (fatal && !input.isValidUtf8()) {
            return JS_ThrowTypeError(context, "Invalid UTF-8");
        }
        return jsUtf8(context, input);
    }
    if (name == "utf-16le" || name == "utf-16be" || name == "utf-16") {
        QStringDecoder decoder(name == "utf-16be" ? QStringDecoder::Utf16BE : QStringDecoder::Utf16LE,
            QStringDecoder::Flag::Stateless);
        const QString text = decoder(input);
        return !fatal || !decoder.hasError() ? jsUtf8(context, text.toUtf8())
            : JS_ThrowTypeError(context, "Invalid UTF-16");
    }
    if (name == "latin1" || name == "ascii" || name == "us-ascii" || name == "iso-8859-1") {
        name = "windows-1252";
    }
    return decodeLegacyText(context, input, name, fatal);
}

JSValue encodeText(JSContext *context, JSValueConst, int argc, JSValueConst *argv)
{
    if (argc != 1) {
        return JS_ThrowTypeError(context, "Invalid PowerPoint text request");
    }
    const auto data = jsString(context, argv[0], MaxTextBytes);
    if (data.isNull()) {
        return JS_ThrowRangeError(context, "PowerPoint text exceeds its byte limit");
    }
    return JS_NewUint8ArrayCopy(context, reinterpret_cast<const uint8_t *>(data.constData()),
        static_cast<size_t>(data.size()));
}

JSValue scaleImage(JSContext *context, JSValueConst, int argc, JSValueConst *argv)
{
    if (argc != 2) {
        return JS_ThrowTypeError(context, "Invalid PowerPoint image request");
    }
    const auto input = jsBytes(context, argv[0], MaxAssetBytes);
    if (input.isEmpty()) {
        return JS_NULL;
    }
    const auto uri = powerPointImageUri(input, jsString(context, argv[1], 40));
    return uri.isEmpty() ? JS_NULL : jsUtf8(context, uri);
}

bool isPowerPoint(const Input &input)
{
    const auto name = input.name.toLower();
    if (input.prefix.startsWith(CompoundSignature)) {
        return input.mime == LegacyMime || input.mime == PresentationMime
            || name.endsWith(".ppt") || name.endsWith(".pptx") || name.endsWith(".pps");
    }
    if (!input.prefix.startsWith("PK\x03\x04")
        || (input.mime != PresentationMime && !name.endsWith(".pptx") && !name.endsWith(".ppsx"))) {
        return false;
    }
    std::unique_ptr<archive, decltype(&archive_read_free)> archive(archive_read_new(), archive_read_free);
    if (!archive) {
        return false;
    }
    archive_read_support_format_zip_seekable(archive.get());
    if (archive_read_open_filename(archive.get(), QFile::encodeName(input.path).constData(), 65536) != ARCHIVE_OK) {
        return false;
    }
    archive_entry *entry = nullptr;
    for (int index = 0; index < 16000 && archive_read_next_header(archive.get(), &entry) == ARCHIVE_OK; ++index) {
        if (QByteArrayView(archive_entry_pathname(entry)) == "ppt/presentation.xml") {
            return true;
        }
    }
    return false;
}

class PowerPointBackend final : public Backend {
public:
    QJsonObject open(const Input &input) override
    {
        const bool legacy = input.prefix.startsWith(CompoundSignature);
        m_file.setFileName(input.path);
        if (!m_file.open(QIODevice::ReadOnly)) {
            return {{"error", "The PowerPoint presentation could not be opened."}};
        }
        const auto bytes = m_file.size();
        if (bytes <= 0 || bytes > (legacy ? MaxLegacyBytes : MaxPresentationBytes)) {
            return {{"error", "The PowerPoint presentation exceeds its preview size limit."}};
        }
        auto *mapping = m_file.map(0, bytes, QFileDevice::MapPrivateOption);
        if (!mapping || !initialize()) {
            return {{"error", "Could not initialize the PowerPoint renderer."}};
        }
        const JsValue buffer(m_context.get(), JS_NewArrayBuffer(m_context.get(), mapping,
            static_cast<size_t>(bytes), 0, nullptr, nullptr, false));
        if (JS_IsException(buffer.get())) {
            clearException();
            return {{"error", "Could not read the PowerPoint presentation."}};
        }
        JSValueConst args[] = {buffer.get(), JS_NewBool(m_context.get(), legacy)};
        const auto result = call("openPowerPoint", 2, args);
        if (JS_IsException(result.get())) {
            return {{"error", "The PowerPoint presentation is damaged, unsupported, encrypted or exceeds preview limits."}};
        }
        auto *context = m_context.get();
        const JsValue count(context, JS_GetPropertyStr(context, result.get(), "count"));
        const JsValue width(context, JS_GetPropertyStr(context, result.get(), "width"));
        const JsValue height(context, JS_GetPropertyStr(context, result.get(), "height"));
        double w = 0, h = 0;
        if (JS_ToInt32(context, &m_slides, count.get()) || JS_ToFloat64(context, &w, width.get())
            || JS_ToFloat64(context, &h, height.get()) || m_slides < 1 || m_slides > 10000
            || !std::isfinite(w) || !std::isfinite(h) || w <= 0 || h <= 0) {
            m_slides = 0;
            clearException();
            return {{"error", "The PowerPoint presentation has no readable slides or exceeds preview limits."}};
        }
        m_size = QSizeF(w, h);
        return pageMetadata(m_slides, m_size, QStringLiteral("powerpoint"));
    }

    Message handle(const QJsonObject &request) override
    {
        const int page = request.value("page").toInt(-1);
        if (request.value("op") != "render" || page < 0 || page >= m_slides) {
            return errorMessage(QStringLiteral("Invalid PowerPoint slide."));
        }
        const auto target = boundedRenderSize(m_size, request, true, MaxSlideEdge);
        const auto image = renderPowerPointSvg(renderSvg(page), target);
        if (!image.isNull()) {
            return imageMessage(image, page);
        }
        return {{{"page", page}, {"pageError", "This PowerPoint slide could not be rendered within the preview limits."}}, {}};
    }

private:
    bool initialize()
    {
        m_runtime.reset(JS_NewRuntime());
        if (!m_runtime) {
            return false;
        }
        JS_SetMemoryLimit(m_runtime.get(), 176 * MiB);
        JS_SetMaxStackSize(m_runtime.get(), 512 * 1024);
        JS_SetInterruptHandler(m_runtime.get(), [](JSContext *, void *opaque) {
            return static_cast<QDeadlineTimer *>(opaque)->hasExpired() ? 1 : 0;
        }, &m_deadline);
        m_deadline.setRemainingTime(5000);
        m_context.reset(JS_NewContext(m_runtime.get()));
        if (!m_context) {
            return false;
        }
        auto *context = m_context.get();
        const JsValue global(context, JS_GetGlobalObject(context));
        if (JS_SetPropertyStr(context, global.get(), "decodePowerPointText", JS_NewCFunction(context, decodeText, "decodePowerPointText", 3)) < 0
            || JS_SetPropertyStr(context, global.get(), "encodePowerPointText", JS_NewCFunction(context, encodeText, "encodePowerPointText", 1)) < 0
            || JS_SetPropertyStr(context, global.get(), "preparePowerPointImage", JS_NewCFunction(context, scaleImage, "preparePowerPointImage", 2)) < 0) {
            clearException();
            return false;
        }
        QFile script(QStringLiteral(":/winixpreview/powerpoint.js"));
        if (!script.open(QIODevice::ReadOnly)) {
            return false;
        }
        const auto source = script.readAll();
        const JsValue result(context, JS_Eval(context, source.constData(), static_cast<size_t>(source.size()),
            "winixpreview-powerpoint.js", JS_EVAL_TYPE_GLOBAL));
        if (JS_IsException(result.get())) {
            clearException();
            return false;
        }
        return true;
    }

    JsValue call(const char *name, int count, JSValueConst *args)
    {
        m_deadline.setRemainingTime(5000);
        auto *context = m_context.get();
        const JsValue global(context, JS_GetGlobalObject(context));
        const JsValue function(context, JS_GetPropertyStr(context, global.get(), name));
        const JsValue promise(context, JS_Call(context, function.get(), JS_UNDEFINED, count, args));
        if (!JS_IsException(promise.get())) {
            auto state = JS_PromiseState(context, promise.get());
            while (state == JS_PROMISE_PENDING && !m_deadline.hasExpired()) {
                JSContext *job = nullptr;
                const int pending = JS_ExecutePendingJob(m_runtime.get(), &job);
                if (pending <= 0) {
                    break;
                }
                state = JS_PromiseState(context, promise.get());
            }
            if (state == JS_PROMISE_FULFILLED) {
                return {context, JS_PromiseResult(context, promise.get())};
            }
        }
        clearException();
        return {context, JS_EXCEPTION};
    }

    QByteArray renderSvg(int page)
    {
        const auto render = [&] {
            auto *context = m_context.get();
            JSValueConst index[] = {JS_NewInt32(context, page)};
            const auto result = call("renderPowerPoint", 1, index);
            if (JS_IsException(result.get())) {
                return QByteArray();
            }
            const auto svg = jsString(context, result.get(), MaxPowerPointSvgBytes);
            if (svg.isNull()) {
                clearException();
            }
            return svg;
        };
        const auto svg = render();
        JS_RunGC(m_runtime.get());
        return svg;
    }

    void clearException()
    {
        const JsValue exception(m_context.get(), JS_GetException(m_context.get()));
    }

    // Keep the private mapping alive until after QuickJS releases the buffer.
    QFile m_file;
    QDeadlineTimer m_deadline;
    std::unique_ptr<JSRuntime, decltype(&JS_FreeRuntime)> m_runtime{nullptr, JS_FreeRuntime};
    std::unique_ptr<JSContext, decltype(&JS_FreeContext)> m_context{nullptr, JS_FreeContext};
    int m_slides = 0;
    QSizeF m_size;
};
}

BackendDescriptor powerpointBackend()
{
    return {"powerpoint", {LegacyMime, PresentationMime,
        "application/vnd.openxmlformats-officedocument.presentationml.slideshow"},
        isPowerPoint, [] { return std::make_unique<PowerPointBackend>(); }};
}
}
