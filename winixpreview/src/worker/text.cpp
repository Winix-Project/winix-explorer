// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include <QFile>
#include <QStringConverter>

namespace WinixPreview {
namespace {
class TextBackend final : public Backend {
public:
    QJsonObject open(const Input &input) override
    {
        m_file.setFileName(input.path);
        if (!m_file.open(QIODevice::ReadOnly)) {
            return {{"error", "Cannot read this file."}};
        }
        m_encoding = QStringConverter::encodingForData(input.prefix).value_or(QStringConverter::Utf8);
        if (m_encoding == QStringConverter::Utf8) {
            QStringDecoder decoder(QStringConverter::Utf8);
            const QString probe = decoder.decode(input.prefix);
            Q_UNUSED(probe)
            if (decoder.hasError() && !input.prefix.endsWith('\0')) {
                m_encoding = QStringConverter::Latin1;
            }
        }
        return {{"kind", "text"}, {"backend", "text"}, {"size", m_file.size()},
            {"chunks", qMax<qint64>(1, (m_file.size() + TextChunkBytes - 1) / TextChunkBytes)},
            {"encoding", QString::fromLatin1(QStringConverter::nameForEncoding(m_encoding))}};
    }
    Message handle(const QJsonObject &request) override
    {
        if (request.value("op") != "text") {
            return errorMessage(QStringLiteral("Unsupported text operation."));
        }
        const qint64 chunk = request.value("chunk").toInteger();
        if (chunk < 0 || chunk > m_file.size() / TextChunkBytes) {
            return errorMessage(QStringLiteral("Invalid text position."));
        }
        const qint64 offset = chunk * TextChunkBytes;
        m_file.seek(offset);
        QByteArray bytes = m_file.read(TextChunkBytes + 4);
        const bool utf16 = m_encoding == QStringConverter::Utf16LE || m_encoding == QStringConverter::Utf16BE;
        if (m_encoding == QStringConverter::Utf8) {
            qsizetype start = 0;
            while (start < bytes.size() && (static_cast<unsigned char>(bytes[start]) & 0xc0) == 0x80) {
                ++start;
            }
            qsizetype end = qMin<qsizetype>(TextChunkBytes, bytes.size());
            while (end < bytes.size() && (static_cast<unsigned char>(bytes[end]) & 0xc0) == 0x80) {
                ++end;
            }
            bytes = bytes.mid(start, end - start);
        } else if (utf16) {
            auto codeUnit = [&](qsizetype index) {
                const auto first = static_cast<unsigned char>(bytes[index]);
                const auto second = static_cast<unsigned char>(bytes[index + 1]);
                return m_encoding == QStringConverter::Utf16LE ? first | (second << 8) : (first << 8) | second;
            };
            qsizetype start = 0;
            if (offset > 0 && bytes.size() >= 2 && codeUnit(0) >= 0xdc00 && codeUnit(0) <= 0xdfff) {
                start = 2;
            }
            qsizetype end = qMin<qsizetype>(TextChunkBytes, bytes.size()) & ~qsizetype(1);
            if (end >= 2 && bytes.size() >= end + 2 && codeUnit(end - 2) >= 0xd800 && codeUnit(end - 2) <= 0xdbff) {
                end += 2;
            }
            bytes = bytes.mid(start, end - start);
        } else {
            bytes.truncate(TextChunkBytes);
        }
        QStringDecoder decoder(m_encoding, QStringConverter::Flag::Stateless);
        const QString text = decoder.decode(bytes);
        return {{{"chunk", chunk}, {"offset", offset}, {"encoding", QString::fromLatin1(QStringConverter::nameForEncoding(m_encoding))}}, text.toUtf8()};
    }
private:
    QFile m_file;
    QStringConverter::Encoding m_encoding = QStringConverter::Utf8;
};
}
BackendDescriptor textBackend()
{
    return {"text", {"text/*", "application/json", "application/xml", "content-detected text"}, [](const Input &i) { return looksLikeText(i.prefix); }, [] { return std::make_unique<TextBackend>(); }};
}
}
