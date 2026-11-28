// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include <QFile>

namespace WinixPreview {
namespace {
class HexBackend final : public Backend {
public:
    QJsonObject open(const Input &input) override
    {
        m_file.setFileName(input.path);
        if (!m_file.open(QIODevice::ReadOnly)) {
            return {{"error", "Cannot read this binary file."}};
        }
        return {{"kind", "text"}, {"backend", "hex"}, {"size", m_file.size()},
            {"chunks", qMax<qint64>(1, (m_file.size() + 4095) / 4096)}};
    }
    Message handle(const QJsonObject &request) override
    {
        const qint64 chunk = request.value("chunk").toInteger();
        if (request.value("op") != "text" || chunk < 0 || chunk > m_file.size() / 4096) {
            return errorMessage(QStringLiteral("Invalid binary position."));
        }
        m_file.seek(chunk * 4096);
        const auto bytes = m_file.read(4096);
        QString result;
        for (qsizetype index = 0; index < bytes.size(); index += 16) {
            const auto line = bytes.mid(index, 16);
            QString ascii;
            for (const unsigned char byte : line) {
                ascii += byte >= 32 && byte < 127 ? QChar(byte) : QChar('.');
            }
            result += QStringLiteral("%1  %2  %3\n")
                .arg(chunk * 4096 + index, 10, 16, QChar('0'))
                .arg(QString::fromLatin1(line.toHex(' ')), -47).arg(ascii);
        }
        return {{{"chunk", chunk}}, result.toUtf8()};
    }
private:
    QFile m_file;
};
}
BackendDescriptor hexBackend()
{
    return {"hex", {"application/octet-stream"}, [](const Input &) { return true; }, [] { return std::make_unique<HexBackend>(); }};
}
}
