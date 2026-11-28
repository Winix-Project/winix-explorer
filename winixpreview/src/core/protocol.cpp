// SPDX-License-Identifier: GPL-3.0-or-later
#include <winixpreview/protocol.h>
#include <QJsonDocument>
#include <QtEndian>

namespace WinixPreview {
QByteArray encodeMessage(const Message &message)
{
    const QByteArray header = QJsonDocument(message.header).toJson(QJsonDocument::Compact);
    if (header.size() > MaxHeaderBytes || message.payload.size() > MaxPayloadBytes) {
        return {};
    }
    QByteArray result(8, '\0');
    qToBigEndian<quint32>(static_cast<quint32>(header.size()), result.data());
    qToBigEndian<quint32>(static_cast<quint32>(message.payload.size()), result.data() + 4);
    result += header;
    result += message.payload;
    return result;
}

bool MessageReader::append(const QByteArray &bytes, QList<Message> &messages, QString &error)
{
    qsizetype consumed = 0;
    while (consumed < bytes.size() || m_buffer.size() >= 8) {
        // Limit the incomplete frame, independently of how the pipe groups
        // consecutive frames in a single read. Never buffer a whole stream.
        if (m_buffer.size() < 8) {
            const auto count = qMin(8 - m_buffer.size(), bytes.size() - consumed);
            m_buffer.append(bytes.constData() + consumed, count);
            consumed += count;
            if (m_buffer.size() < 8) {
                break;
            }
        }
        const auto headerSize = qFromBigEndian<quint32>(m_buffer.constData());
        const auto payloadSize = qFromBigEndian<quint32>(m_buffer.constData() + 4);
        if (headerSize == 0 || headerSize > MaxHeaderBytes || payloadSize > MaxPayloadBytes) {
            error = QStringLiteral("Invalid IPC frame size");
            return false;
        }
        const qsizetype size = 8 + static_cast<qsizetype>(headerSize) + payloadSize;
        const auto count = qMin(size - m_buffer.size(), bytes.size() - consumed);
        m_buffer.append(bytes.constData() + consumed, count);
        consumed += count;
        if (m_buffer.size() < size) {
            break;
        }
        QJsonParseError parseError;
        const auto document = QJsonDocument::fromJson(m_buffer.mid(8, headerSize), &parseError);
        if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
            error = QStringLiteral("Invalid IPC JSON header");
            return false;
        }
        messages.append({document.object(), m_buffer.mid(8 + headerSize, payloadSize)});
        m_buffer.clear();
    }
    return true;
}

void MessageReader::clear()
{
    m_buffer.clear();
}
}
