// SPDX-License-Identifier: GPL-3.0-or-later
#include "winixexplorermainwindow.h"
#include "kitemviews/kfileitemmodel.h"
#include "kitemviews/kfileitemmodelrolesupdater.h"
#include <winixpreview/previewwidget.h>
#include <winixpreview/session.h>
#include <winixpreview/settings.h>
#include <KActionCollection>
#include <KAboutData>
#include <QAction>
#include <QFile>
#include <QFileInfo>
#include <QPlainTextEdit>
#include <QAbstractScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QToolButton>
#include <QDockWidget>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QPainter>
#include <QWheelEvent>
#include <QTemporaryDir>
#include <QTabBar>
#include <QTableView>
#include <QtTest>
#include <algorithm>

class WinixExplorerSmoke : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void sortChangeOutsidePreviewRange()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        constexpr int itemCount = 1200;
        for (int i = 0; i < itemCount; ++i) {
            QFile file(directory.filePath(QStringLiteral("item-%1.txt").arg(i, 4, 10, QLatin1Char('0'))));
            QVERIFY(file.open(QIODevice::WriteOnly));
        }

        KFileItemModel model;
        KFileItemModelRolesUpdater updater(&model);
        model.setSortRole("size");
        updater.setIconSize(QSize(64, 64));
        updater.setMaximumVisibleItems(10);
        updater.setPreviewsShown(true);
        model.loadDirectory(QUrl::fromLocalFile(directory.path()));
        QTRY_COMPARE(model.count(), itemCount);
        updater.setVisibleIndexRange(0, 10);
        QTRY_VERIFY(model.data(0).contains("iconPixmap"));

        const int changedIndex = model.index(QUrl::fromLocalFile(directory.filePath(QStringLiteral("item-0800.txt"))));
        QVERIFY(changedIndex >= 500);
        QVERIFY(!model.data(changedIndex).contains("iconPixmap"));
        QSignalSpy sortProgress(&model, &KFileItemModel::directorySortingProgress);
        QVERIFY(model.setData(changedIndex, {{"modificationtime", 1}}));
        QTRY_VERIFY(!sortProgress.isEmpty());
        QTest::qWait(250);
        QCOMPARE(sortProgress.size(), 1);
        QVERIFY(!model.data(changedIndex).contains("iconPixmap"));

        updater.setVisibleIndexRange(changedIndex, 10);
        QTRY_VERIFY(model.data(changedIndex).contains("iconPixmap"));
    }

    void imagePreviewAtDisplayResolution()
    {
        QCoreApplication::setApplicationName(QStringLiteral("winixexplorer"));
        KAboutData::setApplicationData(KAboutData(QStringLiteral("winixexplorer"), QStringLiteral("Winix Explorer test"), QStringLiteral("25.04.3")));
        QTemporaryDir directory;
        auto path = qEnvironmentVariable("WINIXPREVIEW_WINIXEXPLORER_IMAGE");
        if (!path.isEmpty()) {
            const auto copy = directory.filePath(QStringLiteral("reported-image.") + QFileInfo(path).suffix());
            QVERIFY(QFile::copy(path, copy));
            path = copy;
        } else {
            path = directory.filePath(QStringLiteral("detail.png"));
            QImage image(1800, 1200, QImage::Format_RGB32);
            image.fill(Qt::white);
            QPainter painter(&image);
            painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
            painter.setPen(Qt::black);
            painter.setFont(QFont(QStringLiteral("sans-serif"), 20));
            painter.drawText(QRect(50, 50, 1600, 250), Qt::TextWordWrap,
                QStringLiteral("High resolution — fine text and smooth curves\nمرحبا بالعالم"));
            for (int x = 50; x < 1700; x += 8) {
                painter.drawLine(x, 350, x, 1000);
            }
            painter.end();
            QVERIFY(image.save(path));
        }
        WinixExplorerMainWindow window;
        window.resize(1200, 800);
        window.show();
        auto action = window.actionCollection()->action(QStringLiteral("show_winixpreview_panel"));
        QVERIFY(action);
        if (action->isChecked()) { action->trigger(); }
        auto preview = window.findChild<WinixPreview::PreviewWidget *>();
        QVERIFY(preview);
        auto session = preview->findChild<WinixPreview::Session *>();
        QVERIFY(session);
        QSignalSpy ready(session, &WinixPreview::Session::ready);
        QSignalSpy replies(session, &WinixPreview::Session::reply);
        window.openFiles(QList<QUrl>{QUrl::fromLocalFile(path)}, false);
        action->trigger();
        auto dock = window.findChild<QDockWidget *>(QStringLiteral("winixPreviewDock"));
        QVERIFY(dock);
        window.resizeDocks({dock}, {480}, Qt::Horizontal);
        auto pages = preview->findChild<QAbstractScrollArea *>(QStringLiteral("pageView"));
        QVERIFY(pages);
        QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 15000);
        const auto metadata = ready.last().first().toJsonObject();
        const auto expectedPolicy = qEnvironmentVariable("WINIXPREVIEW_WINIXEXPLORER_EXPECT_POLICY");
        if (!expectedPolicy.isEmpty()) {
            QCOMPARE(metadata.value("thumbnailPolicy").toObject().value("provider").toString(), expectedPolicy);
            qInfo() << "Thumbnail policy:" << expectedPolicy << "selected seconds:" << metadata.value("sampleTimeSeconds").toDouble();
        }
        QTest::qWait(100);
        const QSize viewport = pages->maximumViewportSize();
        const double dpr = pages->devicePixelRatioF();
        double width = viewport.width() - pages->verticalScrollBar()->sizeHint().width() - 36;
        const auto backend = metadata.value("backend").toString();
        if ((backend == "image" || backend == "imagemagick") && metadata.value("pageCount").toInt() == 1) {
            width = qMin(width, (viewport.height() - 36) * metadata.value("pageWidth").toDouble()
                / metadata.value("pageHeight").toDouble());
            QCOMPARE(pages->verticalScrollBar()->maximum(), 0);
        }
        if (metadata.value("nativePixels").toBool()) {
            width = qMin(width, metadata.value("pageWidth").toDouble() / dpr);
        }
        const int required = qCeil(qMax(1, qRound(width)) * dpr);
        QTRY_VERIFY_WITH_TIMEOUT(!replies.isEmpty()
            && replies.last().first().toJsonObject().value("requestWidth").toInt() >= required, 15000);
        QCOMPARE(ready.last().first().toJsonObject().value("name").toString(), QFileInfo(path).fileName());
        QTest::qWait(100);
        const auto snapshot = qEnvironmentVariable("WINIXPREVIEW_WINIXEXPLORER_IMAGE_SNAPSHOT");
        if (!snapshot.isEmpty()) { QVERIFY(window.grab().save(snapshot)); }
        const auto header = replies.last().first().toJsonObject();
        QCOMPARE(header.value("op").toString(), QStringLiteral("render"));
        qInfo() << "Preview raster:" << header.value("width").toInt() << 'x' << header.value("height").toInt()
                << "DPR:" << pages->devicePixelRatioF() << "Required physical width:" << required;
        QVERIFY(header.value("requestWidth").toInt() >= required);
        if (pages->verticalScrollBar()->maximum() > 0) {
            const int previous = pages->verticalScrollBar()->value();
            const QPointF position(80, 80);
            QWheelEvent event(position, pages->viewport()->mapToGlobal(position.toPoint()), {}, QPoint(0, -120),
                Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(pages->viewport(), &event);
            const int distance = pages->verticalScrollBar()->value() - previous;
            qInfo() << "Native wheel movement:" << distance << "logical pixels";
            QVERIFY(distance >= pages->fontMetrics().lineSpacing());
        }
        const auto count = replies.size();
        if (backend == "image" || backend == "imagemagick" || backend == "pdf" || backend == "comic") {
            auto viewport = pages->viewport();
            const QPointF position = viewport->rect().center();
            QWheelEvent event(position, viewport->mapToGlobal(position.toPoint()), {}, QPoint(0, 120),
                Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(viewport, &event);
            QVERIFY(event.isAccepted());
        } else {
            auto zoomIn = preview->findChild<QAction *>(QStringLiteral("zoomIn"));
            QVERIFY(zoomIn);
            zoomIn->trigger();
        }
        QTRY_VERIFY_WITH_TIMEOUT(replies.size() > count
            && replies.last().first().toJsonObject().value("requestWidth").toInt() > header.value("requestWidth").toInt(), 15000);
        QTest::qWait(100);
        if (!snapshot.isEmpty()) { QVERIFY(window.grab().save(snapshot + QStringLiteral(".zoom.png"))); }
    }
    void independentPanelAndSelection()
    {
        QCoreApplication::setApplicationName(QStringLiteral("winixexplorer"));
        KAboutData::setApplicationData(KAboutData(QStringLiteral("winixexplorer"), QStringLiteral("Winix Explorer test"), QStringLiteral("25.04.3")));
        QTemporaryDir directory;
        const auto firstPath = directory.filePath(QStringLiteral("component.jsx"));
        QFile first(firstPath);
        QVERIFY(first.open(QIODevice::WriteOnly));
        first.write("import React from 'react';\n\nexport function Welcome() {\n  return <h1>مرحبا بالعالم</h1>;\n}\n");
        first.close();
        const auto secondPath = directory.filePath(QStringLiteral("settings.json"));
        QFile second(secondPath);
        QVERIFY(second.open(QIODevice::WriteOnly));
        second.write("{\"selection\": \"second-file\"}\n");
        second.close();

        WinixExplorerMainWindow window;
        window.resize(1200, 800);
        window.show();
        auto action = window.actionCollection()->action(QStringLiteral("show_winixpreview_panel"));
        auto info = window.actionCollection()->action(QStringLiteral("show_information_panel"));
        QVERIFY(action);
        QVERIFY(info);
        QCOMPARE(action->shortcut(), QKeySequence(Qt::Key_F8));
        QCOMPARE(info->shortcut(), QKeySequence(Qt::Key_F11));
        if (info->isChecked()) {
            info->trigger();
        }
        if (action->isChecked()) {
            action->trigger();
        }
        window.openFiles(QList<QUrl>{QUrl::fromLocalFile(firstPath)}, false);
        action->trigger();
        auto preview = window.findChild<WinixPreview::PreviewWidget *>();
        QVERIFY(preview);
        auto text = preview->findChild<QPlainTextEdit *>(QStringLiteral("previewText"));
        QVERIFY(text);
        QTRY_VERIFY_WITH_TIMEOUT(preview->isVisible(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(text->toPlainText().contains(QStringLiteral("Welcome")), 15000);
        const auto snapshot = qEnvironmentVariable("WINIXPREVIEW_WINIXEXPLORER_SNAPSHOT");
        if (!snapshot.isEmpty()) {
            QVERIFY(window.grab().save(snapshot));
        }
        window.openFiles(QList<QUrl>{QUrl::fromLocalFile(secondPath)}, false);
        QTRY_VERIFY_WITH_TIMEOUT(text->toPlainText().contains(QStringLiteral("second-file")), 15000);
        info->trigger();
        QVERIFY(info->isChecked());
        QVERIFY(preview->isVisible());
        action->trigger();
        QTRY_VERIFY(!preview->isVisible());
        QVERIFY(info->isChecked());
        action->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(text->toPlainText().contains(QStringLiteral("second-file")), 15000);

        const auto workbook = qEnvironmentVariable("WINIXPREVIEW_WINIXEXPLORER_EXCEL");
        if (!workbook.isEmpty()) {
            const auto path = directory.filePath(QStringLiteral("worksheets.xlsx"));
            QVERIFY(QFile::copy(workbook, path));
            window.openFiles({QUrl::fromLocalFile(path)}, false);
            const auto table = preview->findChild<QTableView *>(QStringLiteral("previewSpreadsheet"));
            const auto tabs = preview->findChild<QTabBar *>(QStringLiteral("previewWorksheets"));
            QVERIFY(table && tabs);
            QTRY_COMPARE_WITH_TIMEOUT(table->model()->index(0, 0).data().toString(),
                QStringLiteral("فاتورة ABC-123"), 15000);
            QCOMPARE(table->layoutDirection(), Qt::RightToLeft);
            table->scrollTo(table->model()->index(69, 0));
            QTRY_COMPARE(table->model()->index(69, 0).data().toString(), QStringLiteral("بعد التمرير"));
            tabs->setCurrentIndex(1);
            QTRY_COMPARE(table->model()->index(0, 0).data().toString(), QStringLiteral("Second sheet"));
            window.openFiles({QUrl::fromLocalFile(secondPath)}, false);
            QTRY_VERIFY_WITH_TIMEOUT(text->toPlainText().contains(QStringLiteral("second-file")), 15000);
        }
    }
    void networkSelection()
    {
        const auto base = qEnvironmentVariable("WINIXPREVIEW_TEST_NETWORK_URL");
        if (base.isEmpty()) {
            QSKIP("Set WINIXPREVIEW_TEST_NETWORK_URL to an SMB share containing the network fixtures.");
        }
        QCoreApplication::setApplicationName(QStringLiteral("winixexplorer"));
        KAboutData::setApplicationData(KAboutData(QStringLiteral("winixexplorer"), QStringLiteral("Winix Explorer test"), QStringLiteral("25.04.3")));
        auto options = WinixPreview::Settings::instance()->options();
        options.videoPreviewMode = WinixPreview::VideoPreviewMode::SingleFrame;
        QVERIFY(WinixPreview::Settings::instance()->setOptions(options));
        WinixExplorerMainWindow window;
        window.resize(1200, 800);
        window.show();
        auto action = window.actionCollection()->action(QStringLiteral("show_winixpreview_panel"));
        auto preview = window.findChild<WinixPreview::PreviewWidget *>();
        QVERIFY(action && preview);
        if (!action->isChecked()) {
            action->trigger();
        }
        auto session = preview->findChild<WinixPreview::Session *>();
        auto text = preview->findChild<QPlainTextEdit *>(QStringLiteral("previewText"));
        QVERIFY(session && text);
        QSignalSpy ready(preview, &WinixPreview::PreviewWidget::previewReady);
        QSignalSpy failed(preview, &WinixPreview::PreviewWidget::previewFailed);
        QSignalSpy replies(session, &WinixPreview::Session::reply);
        const auto select = [&](const QString &name) {
            const auto separator = base.endsWith(QLatin1Char('/')) ? QString() : QStringLiteral("/");
            window.openFiles(QList<QUrl>{QUrl(base + separator + name)}, false);
        };
        select(QStringLiteral("sample.txt"));
        QTRY_COMPARE_WITH_TIMEOUT(text->toPlainText(), QStringLiteral("Winix Preview SMB fixture\n"), 12000);
        ready.clear();
        replies.clear();
        select(QStringLiteral("large.mp4"));
        QTRY_VERIFY_WITH_TIMEOUT(!replies.isEmpty() || !failed.isEmpty(), 20000);
        QVERIFY2(failed.isEmpty(), qPrintable(failed.value(0).value(0).toString()));
        QVERIFY(!ready.isEmpty());
        QCOMPARE(ready.last().first().toJsonObject().value("fileSize").toInteger(), 1024LL * 1024 * 1024);
        QCOMPARE(replies.last().first().toJsonObject().value("op").toString(), QStringLiteral("render"));
        QVERIFY(!replies.last().at(1).toByteArray().isEmpty());
        ready.clear();
        select(QStringLiteral("oversized.mp4"));
        QTRY_VERIFY_WITH_TIMEOUT(!failed.isEmpty(), 12000);
        QCOMPARE(failed.last().first().toString(), QStringLiteral("File exceeds the 1 GiB input limit."));
        QVERIFY(ready.isEmpty());
        QVERIFY(WinixPreview::Settings::instance()->setOptions({}));
    }
    void videoPreviewSettings()
    {
        const auto ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
        if (ffmpeg.isEmpty()) { QSKIP("FFmpeg fixture generator is unavailable"); }
        QTemporaryDir directory;
        const auto path = directory.filePath(QStringLiteral("video.mp4"));
        QProcess generator;
        generator.start(ffmpeg, {"-v", "error", "-nostdin", "-f", "lavfi", "-i",
            "testsrc2=s=320x180:d=6", "-c:v", "mpeg4", path});
        QVERIFY(generator.waitForFinished(15000));
        QCOMPARE(generator.exitCode(), 0);
        QVERIFY(WinixPreview::Settings::instance()->setOptions({WinixPreview::VideoPreviewMode::FrameSequence}));
        WinixExplorerMainWindow window;
        window.resize(1200, 800);
        window.show();
        auto action = window.actionCollection()->action(QStringLiteral("show_winixpreview_panel"));
        QVERIFY(action);
        if (action->isChecked()) { action->trigger(); }
        auto preview = window.findChild<WinixPreview::PreviewWidget *>();
        QVERIFY(preview);
        auto session = preview->findChild<WinixPreview::Session *>();
        QSignalSpy ready(preview, &WinixPreview::PreviewWidget::previewReady);
        QSignalSpy replies(session, &WinixPreview::Session::reply);
        window.openFiles({QUrl::fromLocalFile(path)}, false);
        action->trigger();
        auto dock = window.findChild<QDockWidget *>(QStringLiteral("winixPreviewDock"));
        QVERIFY(dock);
        window.resizeDocks({dock}, {480}, Qt::Horizontal);
        QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty() && !replies.isEmpty(), 15000);
        QCOMPARE(ready.last().first().toJsonObject().value("pageCount").toInt(), 6);
        auto settingsAction = preview->findChild<QAction *>(QStringLiteral("previewSettings"));
        QVERIFY(settingsAction && settingsAction->isEnabled());
        settingsAction->trigger();
        auto dialog = preview->findChild<QDialog *>(QStringLiteral("previewSettingsDialog"));
        QVERIFY(dialog && dialog->isVisible());
        auto video = dialog->findChild<QComboBox *>(QStringLiteral("videoPreviewMode"));
        QVERIFY(video);
        video->setCurrentIndex(video->findData(static_cast<int>(WinixPreview::VideoPreviewMode::SingleFrame)));
        const auto snapshot = qEnvironmentVariable("WINIXPREVIEW_WINIXEXPLORER_SETTINGS_SNAPSHOT");
        if (!snapshot.isEmpty()) {
            QVERIFY(window.grab().save(snapshot + QStringLiteral(".sequence.png")));
            QVERIFY(dialog->grab().save(snapshot + QStringLiteral(".dialog.png")));
        }
        replies.clear();
        dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY_WITH_TIMEOUT(ready.size() > 1 && !replies.isEmpty(), 15000);
        QCOMPARE(ready.last().first().toJsonObject().value("pageCount").toInt(), 1);
        QCOMPARE(ready.last().first().toJsonObject().value("videoPreviewMode").toString(), QStringLiteral("single-frame"));
        if (!snapshot.isEmpty()) {
            QTest::qWait(100);
            QVERIFY(window.grab().save(snapshot + QStringLiteral(".single.png")));
        }
        settingsAction->trigger();
        dialog = preview->findChild<QDialog *>(QStringLiteral("previewSettingsDialog"));
        QVERIFY(dialog);
        video = dialog->findChild<QComboBox *>(QStringLiteral("videoPreviewMode"));
        QVERIFY(video);
        video->setCurrentIndex(video->findData(static_cast<int>(WinixPreview::VideoPreviewMode::Playback)));
        dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        QTRY_COMPARE_WITH_TIMEOUT(ready.last().first().toJsonObject().value("kind").toString(), QStringLiteral("playback"), 15000);
        auto toggle = preview->findChild<QToolButton *>(QStringLiteral("mediaPlayPause"));
        QVERIFY(toggle && toggle->isVisible());
    }
    void mediaPlayback()
    {
        QTemporaryDir directory;
        auto path = qEnvironmentVariable("WINIXPREVIEW_WINIXEXPLORER_MEDIA");
        if (path.isEmpty()) {
            const auto ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
            if (ffmpeg.isEmpty()) { QSKIP("FFmpeg fixture generator is unavailable"); }
            path = directory.filePath(QStringLiteral("playback.mp4"));
            QProcess generator;
            generator.start(ffmpeg, {"-v", "error", "-nostdin", "-f", "lavfi", "-i",
                "testsrc2=s=320x180:d=6", "-c:v", "mpeg4", path});
            QVERIFY(generator.waitForFinished(15000));
            QCOMPARE(generator.exitCode(), 0);
        }
        QVERIFY(WinixPreview::Settings::instance()->setOptions({}));
        WinixExplorerMainWindow window;
        window.resize(1200, 800);
        window.show();
        auto action = window.actionCollection()->action(QStringLiteral("show_winixpreview_panel"));
        QVERIFY(action);
        if (action->isChecked()) { action->trigger(); }
        auto preview = window.findChild<WinixPreview::PreviewWidget *>();
        QVERIFY(preview);
        QSignalSpy ready(preview, &WinixPreview::PreviewWidget::previewReady);
        QSignalSpy failed(preview, &WinixPreview::PreviewWidget::previewFailed);
        auto session = preview->findChild<WinixPreview::Session *>();
        QVERIFY(session);
        bool decodedAudio = false;
        int videoFrames = 0;
        connect(session, &WinixPreview::Session::reply, &window, [&](const QJsonObject &reply, const QByteArray &bytes) {
            if (reply.value("stream") == "audio" && !decodedAudio) {
                decodedAudio = std::any_of(bytes.begin(), bytes.end(), [](char byte) { return byte != 0; });
            }
            if (reply.value("stream") == "video") { ++videoFrames; }
        });
        window.openFiles({QUrl::fromLocalFile(path)}, false);
        action->trigger();
        auto toggle = preview->findChild<QToolButton *>(QStringLiteral("mediaPlayPause"));
        auto slider = preview->findChild<QSlider *>(QStringLiteral("mediaSeek"));
        QVERIFY(toggle && slider);
        QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty() && toggle->isVisible(), 15000);
        const auto info = ready.last().first().toJsonObject();
        QCOMPARE(toggle->accessibleName(), QStringLiteral("Play"));
        QVERIFY(slider->maximum() > 1500);
        toggle->click();
        QTRY_VERIFY_WITH_TIMEOUT(slider->value() > 300 || !failed.isEmpty(), 5000);
        QVERIFY2(failed.isEmpty(), failed.isEmpty() ? "" : qPrintable(failed.last().first().toString()));
        if (info.value("hasVideo").toBool()) { QVERIFY(videoFrames > 2); }
        if (info.value("hasAudio").toBool()) { QVERIFY(decodedAudio); }
        const auto snapshot = qEnvironmentVariable("WINIXPREVIEW_WINIXEXPLORER_MEDIA_SNAPSHOT");
        if (!snapshot.isEmpty()) { QVERIFY(window.grab().save(snapshot)); }
        toggle->click();
        const auto paused = slider->value();
        QTest::qWait(200);
        QCOMPARE(slider->value(), paused);
        QTest::mouseClick(slider, Qt::LeftButton, Qt::NoModifier,
            QPoint(slider->width() * 2 / 3, slider->height() / 2));
        const int target = slider->value();
        QVERIFY(qAbs(target - slider->maximum() * 2 / 3) < slider->maximum() / 20);
        toggle->click();
        QTRY_VERIFY_WITH_TIMEOUT(slider->value() > target + 250 || !failed.isEmpty(), 5000);
        QVERIFY2(failed.isEmpty(), failed.isEmpty() ? "" : qPrintable(failed.last().first().toString()));
        if (slider->maximum() < 15000) {
            slider->setValue(slider->maximum() - 500);
            QTRY_COMPARE_WITH_TIMEOUT(toggle->accessibleName(), QStringLiteral("Play"), 5000);
            QCOMPARE(slider->value(), slider->maximum());
            toggle->click();
            QTRY_VERIFY_WITH_TIMEOUT(slider->value() > 100 && slider->value() < 1500, 5000);
        }
        action->trigger();
        QTRY_VERIFY(!preview->isVisible());
        QCOMPARE(slider->value(), 0);
        action->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(ready.size() >= 2 && toggle->isVisible(), 15000);
        QCOMPARE(toggle->accessibleName(), QStringLiteral("Play"));
        QVERIFY(failed.isEmpty());
    }
};
QTEST_MAIN(WinixExplorerSmoke)
#include "smoke.moc"
