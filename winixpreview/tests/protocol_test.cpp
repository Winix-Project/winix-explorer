// SPDX-License-Identifier: GPL-3.0-or-later
#include <winixpreview/protocol.h>
#include <QtTest>
#include <QtEndian>

class ProtocolTest : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void fragmentedFrames()
    {
        const WinixPreview::Message input{{{"op", "render"}, {"page", 7}}, QByteArray("\0abc", 4)};
        const auto frame = WinixPreview::encodeMessage(input);
        WinixPreview::MessageReader reader;
        QList<WinixPreview::Message> messages;
        QString error;
        for (const auto byte : frame) {
            QVERIFY(reader.append(QByteArray(1, byte), messages, error));
        }
        QCOMPARE(messages.size(), 1);
        QCOMPARE(messages.first().header, input.header);
        QCOMPARE(messages.first().payload, input.payload);
    }
    void maliciousLength()
    {
        QByteArray frame(8, '\0');
        qToBigEndian<quint32>(100, frame.data());
        qToBigEndian<quint32>(0xffffffff, frame.data() + 4);
        WinixPreview::MessageReader reader;
        QList<WinixPreview::Message> messages;
        QString error;
        QVERIFY(!reader.append(frame, messages, error));
        QVERIFY(!error.isEmpty());
        QVERIFY(messages.isEmpty());
    }
    void multipleFrames()
    {
        const auto frame = WinixPreview::encodeMessage({{{"id", 1}}, {}});
        WinixPreview::MessageReader reader;
        QList<WinixPreview::Message> messages;
        QString error;
        QVERIFY(reader.append(frame + frame, messages, error));
        QCOMPARE(messages.size(), 2);
    }
    void coalescedMaximumFrames()
    {
        const WinixPreview::Message input{{{"op", "render"}}, QByteArray(WinixPreview::MaxPayloadBytes, 'x')};
        const auto frame = WinixPreview::encodeMessage(input);
        const auto following = WinixPreview::encodeMessage({{{"id", 2}}, {}});
        WinixPreview::MessageReader reader;
        QList<WinixPreview::Message> messages;
        QString error;
        // Stream boundaries do not necessarily coincide with frame boundaries.
        QVERIFY(reader.append(frame.first(frame.size() - 1), messages, error));
        QVERIFY(messages.isEmpty());
        QVERIFY2(reader.append(frame.last(1) + following, messages, error), qPrintable(error));
        QCOMPARE(messages.size(), 2);
        QCOMPARE(messages.first().payload, input.payload);
        QCOMPARE(messages.last().header.value("id").toInt(), 2);
        reader.clear();
        messages.clear();
        QVERIFY2(reader.append(frame + frame, messages, error), qPrintable(error));
        QCOMPARE(messages.size(), 2);
    }
    void invalidHeadersAndReset()
    {
        for (const QByteArray json : {QByteArray("[]"), QByteArray("{"), QByteArray()}) {
            QByteArray bytes(8, '\0');
            qToBigEndian<quint32>(quint32(json.size()), bytes.data());
            bytes += json;
            WinixPreview::MessageReader reader;
            QList<WinixPreview::Message> messages;
            QString error;
            QVERIFY(!reader.append(bytes, messages, error));
            QVERIFY(!error.isEmpty());
            reader.clear();
            error.clear();
            QVERIFY(reader.append(WinixPreview::encodeMessage({{{"id", 1}}, {}}), messages, error));
            QCOMPARE(messages.size(), 1);
        }
    }
};
QTEST_GUILESS_MAIN(ProtocolTest)
#include "protocol_test.moc"
