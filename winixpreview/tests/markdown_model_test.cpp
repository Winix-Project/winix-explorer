// SPDX-License-Identifier: GPL-3.0-or-later
#include "../src/markdownmodel.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

namespace {
QJsonObject block(const QString &text = QStringLiteral("Readable text"))
{
    return {{"type", "block"}, {"runs", QJsonArray{QJsonArray{text, 0}}}, {"heading", 0}, {"quote", 0},
        {"align", 0}, {"list", 0}, {"style", 0}, {"indent", 0}, {"start", 1}, {"marker", 0}, {"code", false}, {"rule", false}};
}
QByteArray encode(const QJsonArray &elements, int version = 1)
{
    return QJsonDocument(QJsonObject{{"version", version}, {"elements", elements}}).toJson(QJsonDocument::Compact);
}
}
class MarkdownModelTest : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void acceptsTextAndWhitelistedFormatting()
    {
        const QString literal = QStringLiteral("<img src='file:///etc/passwd'> & ** literal text — مرحبا");
        auto paragraph = block(literal);
        paragraph.insert("runs", QJsonArray{QJsonArray{literal, WinixPreview::Markdown::AllRunFlags}});
        paragraph.insert("heading", 2);
        paragraph.insert("list", 1);
        paragraph.insert("style", -4);
        paragraph.insert("indent", 1);
        const auto model = WinixPreview::Markdown::decode(encode({paragraph}));
        QVERIFY(model);
        const auto content = std::get<WinixPreview::Markdown::Block>(model->elements.first());
        QCOMPARE(content.runs.first().text, literal);
        QCOMPARE(content.heading, 2);
        QCOMPARE(content.style, -4);
    }
    void rejectsInvalidModels_data()
    {
        QTest::addColumn<QByteArray>("payload");
        const auto badBlock = [](const char *field, const QJsonValue &value) {
            auto valueBlock = block(); valueBlock.insert(QLatin1String(field), value); return encode({valueBlock});
        };
        QTest::newRow("malformed-json") << QByteArray("{broken");
        QTest::newRow("array-root") << QByteArray("[]");
        QTest::newRow("unknown-version") << encode({block()}, 2);
        QTest::newRow("html-element") << encode({QJsonObject{{"type", "html"}, {"html", "<img src='file:///etc/passwd'>"}}});
        QTest::newRow("resource-field") << badBlock("resource", QStringLiteral("file:///etc/passwd"));
        QTest::newRow("font-field") << badBlock("fontFamily", QStringLiteral("arbitrary"));
        QTest::newRow("invalid-heading") << badBlock("heading", 7);
        QTest::newRow("fractional-heading") << badBlock("heading", 1.5);
        QTest::newRow("boolean-heading") << badBlock("heading", true);
        QTest::newRow("string-code") << badBlock("code", "true");
        QTest::newRow("deep-quote") << badBlock("quote", WinixPreview::Markdown::MaxIndent + 1);
        QTest::newRow("unlisted-style") << badBlock("style", -1);
        QTest::newRow("negative-flags") << badBlock("runs", QJsonArray{QJsonArray{"text", -1}});
        QTest::newRow("unknown-flags") << badBlock("runs", QJsonArray{QJsonArray{"text", 64}});
        QTest::newRow("resource-in-run") << badBlock("runs", QJsonArray{QJsonArray{"text", 0, "file:///etc/passwd"}});
        QTest::newRow("long-block") << encode({block(QString(WinixPreview::Markdown::MaxBlockCharacters + 1, u'x'))});
        QTest::newRow("embedded-newline") << encode({block(QStringLiteral("one\ntwo"))});
        QTest::newRow("embedded-object") << encode({block(QString(QChar::ObjectReplacementCharacter))});
        QTest::newRow("embedded-null") << encode({block(QString(QChar::Null))});
        const QJsonObject table{{"type", "table"}, {"columns", 1}, {"rows", QJsonArray{QJsonArray{QJsonArray{block()}}}}};
        auto wrong = table;
        wrong.insert("columns", 2);
        QTest::newRow("short-table-row") << encode({wrong});
        wrong.insert("columns", WinixPreview::Markdown::MaxColumns + 1);
        QTest::newRow("too-many-columns") << encode({wrong});
        wrong = table;
        wrong.insert("rows", QJsonArray{QJsonArray{QJsonArray{table}}});
        QTest::newRow("nested-table") << encode({wrong});
        wrong.insert("rows", QJsonArray{QJsonArray{QJsonArray{}}});
        QTest::newRow("empty-table-cell") << encode({wrong});
        auto first = block(), second = block();
        for (auto object : {&first, &second}) { object->insert("list", 1); object->insert("style", -1); object->insert("indent", 1); }
        second.insert("style", -4);
        QTest::newRow("inconsistent-list") << encode({first, second});
        second = first;
        second.insert("style", -8);
        QTest::newRow("unsupported-list-style") << encode({second});
        wrong = table;
        wrong.insert("rows", QJsonArray{QJsonArray{QJsonArray{first}}});
        QTest::newRow("list-crosses-frame") << encode({first, wrong});
        QTest::newRow("too-many-line-breaks") << encode({block(QString(WinixPreview::Markdown::MaxBlocks, QChar::LineSeparator))});
    }
    void rejectsInvalidModels()
    {
        QFETCH(QByteArray, payload);
        QVERIFY(!WinixPreview::Markdown::decode(payload));
    }
    void enforcesAggregateBudgets()
    {
        using namespace WinixPreview::Markdown;
        QVERIFY(!decode(QByteArray(MaxModelBytes + 1, ' ')));
        QJsonArray elements;
        for (int i = 0; i < MaxBlocks + 1; ++i) { elements.append(block(QString())); }
        QVERIFY(!decode(encode(elements)));
        elements = {};
        int bytes = 0;
        while (bytes <= MaxTextBytes) {
            elements.append(block(QString(MaxBlockCharacters, u'x')));
            bytes += MaxBlockCharacters;
        }
        QVERIFY(!decode(encode(elements)));
        auto value = block();
        QJsonArray runs;
        for (int i = 0; i < MaxRuns + 1; ++i) { runs.append(QJsonArray{"", 0}); }
        value.insert("runs", runs);
        QVERIFY(!decode(encode({value})));
        QJsonArray rows;
        for (int i = 0; i < MaxCells; ++i) { rows.append(QJsonArray{QJsonArray{block(QString())}}); }
        const QJsonObject table{{"type", "table"}, {"columns", 1}, {"rows", rows}};
        const QJsonObject extra{{"type", "table"}, {"columns", 1}, {"rows", QJsonArray{QJsonArray{QJsonArray{block()}}}}};
        QVERIFY(decode(encode({table})));
        QVERIFY(!decode(encode({table, extra})));
    }
};
QTEST_GUILESS_MAIN(MarkdownModelTest)
#include "markdown_model_test.moc"
