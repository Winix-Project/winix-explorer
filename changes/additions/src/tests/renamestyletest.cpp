// SPDX-License-Identifier: GPL-2.0-or-later
#include "kitemviews/kfileitemlistwidget.h"
#include "kitemviews/kitemlistcontainer.h"
#include "kitemviews/kitemlistcontroller.h"
#include "kitemviews/kitemlistselectionmanager.h"
#include "kitemviews/kitemlistview.h"
#include "kitemviews/private/kitemlistroleeditor.h"
#include "plugins/explorerexperiencehost.h"
#include "plugins/experiencecolors.h"
#include "views/winixexplorerview.h"
#include "views/zoomlevelinfo.h"

#include <QFile>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QPainter>
#include <QScrollBar>
#include <QSettings>
#include <QSignalSpy>
#include <QStyleFactory>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextLayout>

class RenameStyleTest : public QObject
{
    Q_OBJECT
    bool m_provider = false;

    void setMode(const QString &mode)
    {
        QSettings settings(qEnvironmentVariable("WINIX_COLOR_CONFIG"), QSettings::IniFormat);
        settings.setValue(QStringLiteral("Appearance/Mode"), mode);
        settings.sync();
        QCOMPARE(settings.status(), QSettings::NoError);
        QTRY_COMPARE(WinixExplorer::Colors::dark(), m_provider && mode == QLatin1String("Dark"));
    }

    static KItemListRoleEditor *editor(QWidget &view)
    {
        for (auto *candidate : view.findChildren<KItemListRoleEditor *>()) {
            if (candidate->isVisible()) return candidate;
        }
        return nullptr;
    }

    static int pixels(const QImage &image, const QColor &color)
    {
        int result = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                result += image.pixelColor(x, y) == color;
        return result;
    }

private Q_SLOTS:
    void initTestCase()
    {
        // Appearance tests must never write the real desktop configuration.
        QVERIFY(!qEnvironmentVariable("WINIX_COLOR_CONFIG").isEmpty());
        QApplication::setStyle(QStyleFactory::create(QStringLiteral("breeze")));
        m_provider = WinixExplorer::ExplorerExperience::plugin();
        QCOMPARE(m_provider, qEnvironmentVariableIsSet("WINIX_RENAME_PROVIDER"));
    }

    void rename_data()
    {
        QTest::addColumn<QString>("appearance");
        QTest::addColumn<int>("layout");
        QTest::addColumn<int>("iconSize");
        QTest::addColumn<bool>("rtl");
        QTest::addColumn<bool>("folder");
        for (const auto &mode : {QStringLiteral("Dark"), QStringLiteral("System")})
            for (int layout = WinixExplorerView::IconsView; layout <= WinixExplorerView::ContentView; ++layout)
                for (int size : (layout == WinixExplorerView::IconsView ? QList<int>{16, 48, 96, 256} : QList<int>{48}))
                    for (bool rtl : {false, true})
                        for (bool folder : {false, true})
                            QTest::newRow(qPrintable(QStringLiteral("%1-%2-%3-%4-%5").arg(mode).arg(layout).arg(size).arg(rtl).arg(folder)))
                                << mode << layout << size << rtl << folder;
    }

    void rename()
    {
        QFETCH(QString, appearance);
        QFETCH(int, layout);
        QFETCH(int, iconSize);
        QFETCH(bool, rtl);
        QFETCH(bool, folder);
        setMode(appearance);
        const bool dark = m_provider && appearance == QLatin1String("Dark");
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString basename = QStringLiteral("Long document name with several words ملف تجريبي");
        const QString name = basename + (folder ? QString() : QStringLiteral(".txt"));
        if (folder) {
            QVERIFY(QDir(directory.path()).mkdir(name));
        } else {
            QFile file(directory.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("rename fixture\n");
        }
        WinixExplorerView view(QUrl::fromLocalFile(directory.path()), nullptr);
        QSignalSpy loaded(&view, &WinixExplorerView::directoryLoadingCompleted);
        view.resize(1000, 650);
        view.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTRY_COMPARE(view.itemsCount(), 1);
        QTRY_VERIFY(!loaded.isEmpty());
        view.setViewMode(static_cast<WinixExplorerView::Mode>(layout));
        view.setZoomLevel(ZoomLevelInfo::zoomLevelForIconSize({iconSize, iconSize}));
        auto *container = view.findChild<KItemListContainer *>();
        QVERIFY(container);
        auto *graphics = container->findChild<QGraphicsView *>();
        QVERIFY(graphics);
        auto *itemView = container->controller()->view();
        const auto widget = [&]() -> KFileItemListWidget * {
            for (auto *candidate : graphics->scene()->items()) {
                auto *item = dynamic_cast<KFileItemListWidget *>(candidate);
                if (item && item->index() == 0) return item;
            }
            return nullptr;
        };
        QTRY_VERIFY(widget());
        QTRY_COMPARE(widget()->iconSize(), iconSize);
        QTRY_COMPARE(widget()->pos(), itemView->itemRect(0).topLeft());
        view.selectAll();
        QTRY_COMPARE(view.selectedItemsCount(), 1);
        widget()->setHovered(false);
        QTest::qWait(200);
        const QRectF selectionRect = widget()->selectionRect();
        view.renameSelectedItems();
        QTRY_VERIFY(editor(view));
        auto *edit = editor(view);
        QTRY_VERIFY(edit->hasFocus());
        QCOMPARE(edit->toPlainText(), name);
        QCOMPARE(edit->textCursor().selectedText(), basename);
        QCOMPARE(view.selectedItemsCount(), 1);
        QVERIFY(widget()->isSelected());
        QCOMPARE(widget()->selectionRect(), selectionRect);

        // Render the actual selection layer independently of the overlaid editor.
        // Native rename hides it; Dark must retain the item's existing geometry.
        const bool current = widget()->isCurrent();
        widget()->setCurrent(false);
        QImage background(widget()->size().toSize(), QImage::Format_ARGB32_Premultiplied);
        background.fill(Qt::transparent);
        {
            QPainter painter(&background);
            widget()->KItemListWidget::paint(&painter, nullptr, graphics->viewport());
        }
        widget()->setCurrent(current);
        const int painted = background.width() * background.height() - pixels(background, Qt::transparent);
        if (dark) {
            QVERIFY(painted > 40);
            // Check the border at logical resolution. A fractional compositor
            // scale legitimately blends its outermost physical pixels.
            QImage field(edit->size(), QImage::Format_ARGB32_Premultiplied);
            field.fill(Qt::transparent);
            {
                QPainter painter(&field);
                edit->render(&painter);
            }
            const auto text = edit->viewport()->grab().toImage();
            QVERIFY(pixels(text, QColor("#0078d7")) > 10);
            QVERIFY(pixels(text, Qt::white) > 5);
            QCOMPARE(field.pixelColor(field.width() / 2, 0), QColor(Qt::white));
            QCOMPARE(field.pixelColor(field.width() / 2, field.height() - 1), QColor(Qt::white));
            QCOMPARE(field.pixelColor(0, field.height() / 2), QColor(Qt::white));
            QCOMPARE(field.pixelColor(field.width() - 1, field.height() / 2), QColor(Qt::white));
        } else {
            QCOMPARE(painted, 0);
            QVERIFY(edit->styleSheet().isEmpty());
            KTextEdit native;
            native.ensurePolished();
            QCOMPARE(edit->frameWidth(), native.frameWidth());
            QCOMPARE(edit->palette().color(QPalette::Highlight), native.palette().color(QPalette::Highlight));
            QCOMPARE(edit->palette().color(QPalette::HighlightedText), native.palette().color(QPalette::HighlightedText));
        }
        const QString shots = qEnvironmentVariable("WINIX_RENAME_SHOTS");
        if (!shots.isEmpty()) {
            QDir().mkpath(shots);
            const auto prefix = shots + QLatin1Char('/') + QString::fromLatin1(QTest::currentDataTag());
            edit->setCursorWidth(0);
            QVERIFY(view.grab().save(prefix + QStringLiteral("-view.png")));
            QVERIFY(edit->grab().save(prefix + QStringLiteral("-editor.png")));
            QVERIFY(background.save(prefix + QStringLiteral("-selection.png")));
        }
        // Escape preserves the name and selection. Enter still uses the real rename job.
        QTest::keyClicks(edit, "Canceled name");
        QTest::keyClick(edit, Qt::Key_Escape);
        QTRY_VERIFY(!editor(view));
        QVERIFY(QFileInfo::exists(directory.filePath(name)));
        QCOMPARE(view.selectedItemsCount(), 1);
        view.renameSelectedItems();
        QTRY_VERIFY(editor(view));
        QTest::keyClicks(editor(view), "Renamed item");
        QTest::keyClick(editor(view), Qt::Key_Return);
        const auto renamed = QStringLiteral("Renamed item") + (folder ? QString() : QStringLiteral(".txt"));
        QTRY_VERIFY(QFileInfo::exists(directory.filePath(renamed)));
        QTRY_VERIFY(!QFileInfo::exists(directory.filePath(name)));
        QTRY_VERIFY(!editor(view));
    }

    void iconEditorGeometry_data()
    {
        QTest::addColumn<int>("iconSize");
        QTest::addColumn<bool>("rtl");
        QTest::addColumn<QString>("name");
        for (int size : {16, 48, 96, 256})
            for (bool rtl : {false, true})
                for (const auto &name : {QStringLiteral("im file with.txt"), QStringLiteral("im file with name and also.txt"),
                                         QStringLiteral("im file with name and also have maybe ffffffffffffffffffaaaaaaaaaaaaaaaaaaaffffffffour "
                                                        "ffffffffffffffffffff more lines to be honest check.txt")})
                    QTest::newRow(qPrintable(QStringLiteral("%1-%2-%3").arg(size).arg(rtl).arg(name.size()))) << size << rtl << name;
    }

    void iconEditorGeometry()
    {
        if (!m_provider) QSKIP("Experience is optional.");
        QFETCH(int, iconSize);
        QFETCH(bool, rtl);
        QFETCH(QString, name);
        setMode(QStringLiteral("Dark"));
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QFile file(directory.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        WinixExplorerView view(QUrl::fromLocalFile(directory.path()), nullptr);
        QSignalSpy loaded(&view, &WinixExplorerView::directoryLoadingCompleted);
        view.resize(1000, 650);
        view.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));
        QTRY_COMPARE(view.itemsCount(), 1);
        QTRY_VERIFY(!loaded.isEmpty());
        view.setViewMode(WinixExplorerView::IconsView);
        view.setZoomLevel(ZoomLevelInfo::zoomLevelForIconSize({iconSize, iconSize}));
        auto *container = view.findChild<KItemListContainer *>();
        QVERIFY(container);
        auto *graphics = container->findChild<QGraphicsView *>();
        QVERIFY(graphics);
        KFileItemListWidget *item = nullptr;
        const auto findItem = [&]() {
            for (auto *candidate : graphics->scene()->items()) {
                auto *widget = dynamic_cast<KFileItemListWidget *>(candidate);
                if (widget && widget->index() == 0) return widget;
            }
            return static_cast<KFileItemListWidget *>(nullptr);
        };
        QTRY_VERIFY((item = findItem()));
        QTRY_COMPARE(item->iconSize(), iconSize);
        QTRY_COMPARE(item->pos(), container->controller()->view()->itemRect(0).topLeft());
        view.selectAll();
        QTest::qWait(200);
        view.renameSelectedItems();
        QTRY_VERIFY(editor(view));
        auto *edit = editor(view);
        QTRY_VERIFY(edit->hasFocus());
        const int width = edit->width();
        const int left = edit->x();
        const auto checkGeometry = [&]() {
            QCOMPARE(edit->width(), width);
            QCOMPARE(edit->x(), left);
            QVERIFY(edit->width() <= item->size().width() + 2 * edit->frameWidth());
            const auto *layout = edit->document()->firstBlock().layout();
            QVERIFY(layout);
            QVERIFY(layout->lineCount() > 0);
            const auto last = layout->lineAt(layout->lineCount() - 1);
            const qreal bottom = layout->position().y() + last.y() + last.height();
            // No hidden text and no extra blank line under the actual last line.
            QVERIFY2(bottom <= edit->viewport()->height() + 1, qPrintable(QStringLiteral("Text bottom %1, viewport %2").arg(bottom).arg(edit->viewport()->height())));
            QVERIFY2(edit->viewport()->height() - bottom < 2, qPrintable(QStringLiteral("Blank space %1").arg(edit->viewport()->height() - bottom)));
            QCOMPARE(edit->horizontalScrollBar()->maximum(), 0);
            QCOMPARE(edit->verticalScrollBar()->maximum(), 0);
            for (int line = 0; line < layout->lineCount(); ++line)
                QVERIFY(layout->lineAt(line).naturalTextWidth() <= edit->viewport()->width() + 1);
        };
        checkGeometry();
        const QString shots = qEnvironmentVariable("WINIX_RENAME_SHOTS");
        if (!shots.isEmpty()) {
            QDir().mkpath(shots);
            QVERIFY(view.grab().save(shots + QStringLiteral("/geometry-%1-initial.png").arg(QString::fromLatin1(QTest::currentDataTag()))));
        }
        // Insert an unbroken word, type at its end, then shorten the name again.
        // Repeated edits must keep the same width and reflow in both directions.
        edit->selectAll();
        edit->insertPlainText(QString(130, QLatin1Char('f')) + QStringLiteral(".txt"));
        QTRY_COMPARE(edit->toPlainText().size(), 134);
        checkGeometry();
        QTest::keyClick(edit, Qt::Key_End);
        QTest::keyClicks(edit, " more words");
        checkGeometry();
        edit->selectAll();
        QTest::keyClicks(edit, "short.txt");
        checkGeometry();
        QCOMPARE(edit->document()->firstBlock().layout()->lineCount(), 1);
        const int shortHeight = edit->height();
        for (const auto &text : {QStringLiteral("im file with name and also.txt"),
                                 QStringLiteral("ملف تجريبي باسم طويل جدا لاختبار التفاف النص والكلمات الطويلةملتصقةمعا.txt"),
                                 QStringLiteral("im file with.txt")}) {
            edit->selectAll();
            edit->insertPlainText(text);
            checkGeometry();
        }
        QVERIFY(edit->height() >= shortHeight);
        QTest::keyClick(edit, Qt::Key_Escape);
        QTRY_VERIFY(!editor(view));
        QVERIFY(QFileInfo::exists(directory.filePath(name)));
    }

    void liveModeSwitch()
    {
        if (!m_provider) QSKIP("Experience is optional.");
        setMode(QStringLiteral("Dark"));
        KItemListRoleEditor edit(nullptr);
        edit.setRole("text");
        edit.resize(400, 100);
        edit.setPlainText(QStringLiteral("Keep this selection.txt"));
        edit.selectAll();
        edit.show();
        QVERIFY(QTest::qWaitForWindowExposed(&edit));
        const auto selected = edit.textCursor().selectedText();
        QVERIFY(pixels(edit.viewport()->grab().toImage(), QColor("#0078d7")) > 10);
        setMode(QStringLiteral("System"));
        QTRY_VERIFY(edit.styleSheet().isEmpty());
        QCOMPARE(edit.textCursor().selectedText(), selected);
        QCOMPARE(edit.palette().color(QPalette::Highlight), qApp->palette().color(QPalette::Highlight));
        setMode(QStringLiteral("Dark"));
        QTRY_VERIFY(!edit.styleSheet().isEmpty());
        QCOMPARE(edit.textCursor().selectedText(), selected);
        QVERIFY(pixels(edit.viewport()->grab().toImage(), QColor("#0078d7")) > 10);
    }
};

QTEST_MAIN(RenameStyleTest)
#include "renamestyletest.moc"
