// SPDX-License-Identifier: GPL-3.0-or-later
#include <winixpreview/previewwidget.h>
#include <winixpreview/session.h>
#include <winixpreview/settings.h>
#include <winixpreview/settingswidget.h>
#include "../src/inputlimits.h"
#include "../src/widgets/pageview.h"
#include "../src/widgets/markdownview.h"
#include <QClipboard>
#include <QMimeData>
#include <QTextTable>
#include <QTextBlock>
#include <KContextualHelpButton>
#include <QAction>
#include <QCheckBox>
#include <QColorDialog>
#include <QImageReader>
#include <QJsonArray>
#include <QDir>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QPointer>
#include <QSettings>
#include <QFile>
#include <QFontDatabase>
#include <QHelpEvent>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPdfWriter>
#include <QElapsedTimer>
#include <QStandardPaths>
#include <QSignalSpy>
#include <QScrollBar>
#include <QSlider>
#include <QTimer>
#include <QToolTip>
#include <QToolButton>
#include <QPainter>
#include <QTemporaryDir>
#include <QTabBar>
#include <QTableView>
#include <QToolBar>
#include <QWheelEvent>
#include <QtTest>
#include <algorithm>
#include <limits>

class WidgetTest : public QObject {
    Q_OBJECT
    QTemporaryDir m_settingsDirectory;
    static void controlWheel(QWidget *viewport, const QPoint &position, int angleDelta, int pixelDelta = 0)
    {
        QWheelEvent event(position, viewport->mapToGlobal(position), QPoint(0, pixelDelta), QPoint(0, angleDelta),
            Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(viewport, &event);
    }
private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_settingsDirectory.isValid());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDirectory.path());
    }
    void init()
    {
        QVERIFY(WinixPreview::Settings::instance()->setOptions({}, WinixPreview::DefaultPreviewSizeLimit));
    }
    void toolbarFollowsSelection()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QFile file(directory.filePath(QStringLiteral("example.txt")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write("Preview\n"), 8);
        file.close();

        WinixPreview::PreviewWidget widget;
        widget.show();
        auto toolbar = widget.findChild<QToolBar *>();
        auto status = widget.findChild<QLabel *>(QStringLiteral("previewStatus"));
        QVERIFY(toolbar && status);
        QVERIFY(!toolbar->isVisible());
        QVERIFY(status->isVisible());
        QCOMPARE(status->text(), QStringLiteral("Select a file to preview."));

        const auto url = QUrl::fromLocalFile(file.fileName());
        QSignalSpy ready(&widget, &WinixPreview::PreviewWidget::previewReady);
        for (int selection = 1; selection <= 2; ++selection) {
            widget.setUrl(url);
            QVERIFY(toolbar->isVisible());
            QTRY_COMPARE_WITH_TIMEOUT(ready.size(), selection, 10000);
            QVERIFY(toolbar->isVisible());

            widget.clear();
            QVERIFY(!toolbar->isVisible());
            QVERIFY(status->isVisible());
            QCOMPARE(status->text(), QStringLiteral("Select a file to preview."));
        }
    }
    void embeddedPaneSwitch()
    {
        WinixPreview::PreviewWidget widget;
        widget.resize(240, 300);
        widget.show();
        auto *button = widget.findChild<QToolButton *>(QStringLiteral("paneSwitchButton"));
        QVERIFY(button);
        QVERIFY(!button->isVisible());
        auto *action = new QAction(QStringLiteral("Switch to Details pane"), &widget);
        action->setIcon(widget.style()->standardIcon(QStyle::SP_ArrowRight));
        QSignalSpy triggered(action, &QAction::triggered);
        widget.setPaneSwitchAction(action);
        QTRY_VERIFY(button->isVisible());
        QCOMPARE(button->toolButtonStyle(), Qt::ToolButtonIconOnly);
        QCOMPARE(button->accessibleName(), action->text());
        QCOMPARE(button->size(), QSize(26, 26));
        QCOMPARE(button->pos(), QPoint(widget.width() - 34, 8));
        action->setVisible(false);
        QTRY_VERIFY(button->isHidden());
        action->setVisible(true);
        QTRY_VERIFY(button->isVisible());
        QTest::mouseClick(button, Qt::LeftButton);
        QCOMPARE(triggered.count(), 1);
        widget.clear();
        QVERIFY(button->isVisible() && button->isEnabled());
        widget.setLayoutDirection(Qt::RightToLeft);
        QCOMPARE(button->pos(), QPoint(widget.width() - 34, 8));
        widget.resize(300, 360);
        QTRY_COMPARE(button->pos(), QPoint(widget.width() - 34, 8));

        QSignalSpy failed(&widget, &WinixPreview::PreviewWidget::previewFailed);
        widget.setUrl(QUrl::fromLocalFile(QStringLiteral("/nonexistent/pane-switch-file.txt")));
        QTRY_VERIFY_WITH_TIMEOUT(!failed.isEmpty(), 10000);
        QVERIFY(button->isVisible() && button->isEnabled());
        QTest::mouseClick(button, Qt::LeftButton);
        QCOMPARE(triggered.count(), 2);
        widget.setPaneSwitchAction(nullptr);
        QVERIFY(!button->isVisible());
        widget.clear();
        widget.setPaneSwitchAction(action);
        QVERIFY(button->isVisible());
        delete action;
        QVERIFY(!button->isVisible());
        QVERIFY(!widget.findChild<QToolBar *>()->parentWidget()->isVisible());
    }
    void settingsColorPickerParentDestroyed()
    {
        QPointer<WinixPreview::SettingsWidget> page = new WinixPreview::SettingsWidget;
        page->show();
        page->findChild<QCheckBox *>(QStringLiteral("imageBackgroundEnabled"))->setChecked(true);
        page->findChild<QComboBox *>(QStringLiteral("imageBackgroundColor"))->setCurrentIndex(2);
        auto *button = page->findChild<QPushButton *>(QStringLiteral("chooseImageBackgroundColor"));
        QVERIFY(button && button->isVisible());
        QPointer<QColorDialog> picker;
        bool opened = false;
        QTimer::singleShot(0, &*page, [&] {
            picker = page->findChild<QColorDialog *>(QStringLiteral("imageBackgroundColorDialog"));
            opened = picker && picker->isVisible();
            delete page.data();
        });
        button->click();
        QVERIFY(opened);
        QVERIFY(page.isNull());
        QVERIFY(picker.isNull());
        QCOMPARE(WinixPreview::Settings::instance()->options(), WinixPreview::PreviewOptions{});
    }
    void embeddedSettingsDraft()
    {
        auto settings = WinixPreview::Settings::instance();
        {
            WinixPreview::SettingsWidget draft;
            QVERIFY(!draft.findChild<QDialogButtonBox *>());
            auto autoplay = draft.findChild<QCheckBox *>(QStringLiteral("mediaAutoPlay"));
            auto limit = draft.findChild<QSlider *>(QStringLiteral("previewSizeLimit"));
            QVERIFY(autoplay && limit);
            autoplay->setChecked(true);
            limit->setValue(0);
            QVERIFY(draft.isModified());
            QVERIFY(!settings->options().mediaAutoPlay);
            QCOMPARE(settings->previewSizeLimit(), WinixPreview::DefaultPreviewSizeLimit);
        }
        QVERIFY(!settings->options().mediaAutoPlay);
        QCOMPARE(settings->previewSizeLimit(), WinixPreview::DefaultPreviewSizeLimit);

        WinixPreview::SettingsWidget page;
        auto autoplay = page.findChild<QCheckBox *>(QStringLiteral("mediaAutoPlay"));
        auto limit = page.findChild<QSlider *>(QStringLiteral("previewSizeLimit"));
        QVERIFY(autoplay && limit);
        autoplay->setChecked(true);
        limit->setValue(0);
        QVERIFY(page.applySettings());
        QVERIFY(settings->options().mediaAutoPlay);
        QCOMPARE(settings->previewSizeLimit(), WinixPreview::PreviewSizeLimits.front());
        QVERIFY(!page.isModified());
        page.restoreDefaults();
        QVERIFY(page.isModified());
        QVERIFY(settings->options().mediaAutoPlay);
        QCOMPARE(settings->previewSizeLimit(), WinixPreview::PreviewSizeLimits.front());
        QVERIFY(page.applySettings());
        QCOMPARE(settings->options(), WinixPreview::PreviewOptions{});
        QCOMPARE(settings->previewSizeLimit(), WinixPreview::DefaultPreviewSizeLimit);
    }
    void embeddedSettingsRetainDraftDuringExternalChanges()
    {
        WinixPreview::SettingsWidget clean, draft;
        auto autoplay = draft.findChild<QCheckBox *>(QStringLiteral("mediaAutoPlay"));
        auto video = draft.findChild<QComboBox *>(QStringLiteral("videoPreviewMode"));
        QVERIFY(autoplay && video);
        autoplay->setChecked(true);
        auto options = WinixPreview::Settings::instance()->options();
        options.videoPreviewMode = WinixPreview::VideoPreviewMode::SingleFrame;
        QVERIFY(WinixPreview::Settings::instance()->setOptions(options));
        QCOMPARE(clean.findChild<QComboBox *>(QStringLiteral("videoPreviewMode"))->currentData().toInt(),
            static_cast<int>(WinixPreview::VideoPreviewMode::SingleFrame));
        QVERIFY(autoplay->isChecked());
        QCOMPARE(video->currentData().toInt(), static_cast<int>(WinixPreview::VideoPreviewMode::Playback));
        QVERIFY(draft.isModified());
        QVERIFY(draft.applySettings());
        QVERIFY(clean.findChild<QCheckBox *>(QStringLiteral("mediaAutoPlay"))->isChecked());
        QCOMPARE(clean.findChild<QComboBox *>(QStringLiteral("videoPreviewMode"))->currentData().toInt(),
            static_cast<int>(WinixPreview::VideoPreviewMode::Playback));
    }
    void hostSettingsHandler()
    {
        WinixPreview::PreviewWidget widget;
        auto action = widget.findChild<QAction *>(QStringLiteral("previewSettings"));
        QVERIFY(action);
        int opened = 0;
        widget.setSettingsHandler([&opened] { ++opened; });
        action->trigger();
        QCOMPARE(opened, 1);
        QVERIFY(!widget.findChild<QDialog *>(QStringLiteral("previewSettingsDialog")));
        widget.setSettingsHandler({});
        action->trigger();
        QPointer<QDialog> dialog = widget.findChild<QDialog *>(QStringLiteral("previewSettingsDialog"));
        QVERIFY(dialog && dialog->isVisible());
        widget.setSettingsHandler([&opened] { ++opened; });
        QTRY_VERIFY(dialog.isNull());
        action->trigger();
        QCOMPARE(opened, 2);
        QVERIFY(!widget.findChild<QDialog *>(QStringLiteral("previewSettingsDialog")));
    }
    void loadingMessageFollowsFirstContent()
    {
        WinixPreview::PreviewWidget widget;
        widget.resize(480, 600);
        widget.show();
        auto session = widget.findChild<WinixPreview::Session *>();
        auto status = widget.findChild<QLabel *>(QStringLiteral("previewStatus"));
        auto text = widget.findChild<QPlainTextEdit *>(QStringLiteral("previewText"));
        auto pages = widget.findChild<WinixPreview::PageView *>();
        QVERIFY(session && status && text && pages);
        const auto select = [&](const QString &name) {
            widget.setUrl(QUrl::fromLocalFile(m_settingsDirectory.filePath(name)));
            // Keep the widget's load active while delivering worker signals at controlled times.
            session->cancel();
        };

        select(QStringLiteral("first.txt"));
        QVERIFY(status->text().isEmpty());
        QTest::qWait(450);
        QElapsedTimer elapsed;
        elapsed.start();
        select(QStringLiteral("second.txt"));
        Q_EMIT session->ready({{"kind", "text"}, {"chunks", 1}});
        QVERIFY(status->isVisible());
        QCOMPARE(widget.childAt(status->mapTo(&widget, status->rect().center())), static_cast<QWidget *>(status));
        QTest::qWait(450);
        QVERIFY(status->text().isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(status->text(), QStringLiteral("Loading preview…"), 450);
        QVERIFY(elapsed.elapsed() >= 750);
        QVERIFY(elapsed.elapsed() < 1000);
        Q_EMIT session->reply({{"op", "text"}, {"chunk", 0}}, QByteArray("Second preview"));
        QVERIFY(status->isHidden());
        QVERIFY(text->isVisible());
        QCOMPARE(text->toPlainText(), QStringLiteral("Second preview"));

        select(QStringLiteral("image.png"));
        QSignalSpy requests(pages, &WinixPreview::PageView::renderRequested);
        Q_EMIT session->ready({{"kind", "pages"}, {"backend", "image"}, {"pageCount", 1},
            {"pageWidth", 1}, {"pageHeight", 1}});
        QTRY_VERIFY_WITH_TIMEOUT(!requests.isEmpty(), 500);
        QVERIFY(status->isVisible());
        QVERIFY(status->text().isEmpty());
        const int width = requests.first().at(1).toInt();
        Q_EMIT session->reply({{"op", "render"}, {"page", 0}, {"requestWidth", width},
            {"width", 1}, {"height", 1}, {"format", "rgba8888"}}, QByteArray(4, '\xff'));
        QVERIFY(status->isHidden());
        QVERIFY(pages->isVisible());
        QTest::qWait(800);
        QVERIFY(status->isHidden());
        QVERIFY(status->text().isEmpty());
    }
    void workerErrorsUsePlainText()
    {
        WinixPreview::PreviewWidget widget;
        auto session = widget.findChild<WinixPreview::Session *>();
        auto status = widget.findChild<QLabel *>(QStringLiteral("previewStatus"));
        QVERIFY(session && status);

        const auto message = QStringLiteral("<b>Preview error</b>");
        Q_EMIT session->failed(message);
        QCOMPARE(status->textFormat(), Qt::PlainText);
        QCOMPARE(status->text(), message);
    }
    void hybridNetworkPreview()
    {
        const auto base = qEnvironmentVariable("WINIXPREVIEW_TEST_NETWORK_URL");
        if (base.isEmpty()) {
            QSKIP("Set WINIXPREVIEW_TEST_NETWORK_URL to an SMB share containing the network fixtures.");
        }
        const auto remote = [&base](const QString &name) {
            return QUrl(base.endsWith(QLatin1Char('/')) ? base + name : base + QLatin1Char('/') + name);
        };
        auto options = WinixPreview::Settings::instance()->options();
        options.videoPreviewMode = WinixPreview::VideoPreviewMode::SingleFrame;
        QVERIFY(WinixPreview::Settings::instance()->setOptions(options));
        WinixPreview::PreviewWidget widget;
        widget.resize(480, 600);
        auto session = widget.findChild<WinixPreview::Session *>();
        auto download = widget.findChild<QAction *>(QStringLiteral("downloadNetworkPreview"));
        auto text = widget.findChild<QPlainTextEdit *>(QStringLiteral("previewText"));
        QVERIFY(session && download && text);
        QSignalSpy ready(&widget, &WinixPreview::PreviewWidget::previewReady);
        QSignalSpy failed(&widget, &WinixPreview::PreviewWidget::previewFailed);
        QSignalSpy replies(session, &WinixPreview::Session::reply);
        widget.show();

        widget.setUrl(remote(QStringLiteral("sample.txt")));
        QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty() || !failed.isEmpty(), 12000);
        QVERIFY2(failed.isEmpty(), qPrintable(failed.value(0).value(0).toString()));
        QTRY_COMPARE(text->toPlainText(), QStringLiteral("Winix Preview SMB fixture\n"));

        const auto checkRender = [&](const QString &name, const QString &backend, qint64 minimumSize) {
            ready.clear();
            replies.clear();
            QElapsedTimer timer;
            timer.start();
            widget.setUrl(remote(name));
            QTRY_VERIFY_WITH_TIMEOUT(!replies.isEmpty() || !failed.isEmpty(), 20000);
            QVERIFY2(failed.isEmpty(), qPrintable(failed.value(0).value(0).toString()));
            QVERIFY(!ready.isEmpty());
            const auto metadata = ready.first().first().toJsonObject();
            QCOMPARE(metadata.value("name").toString(), name);
            QCOMPARE(metadata.value("backend").toString(), backend);
            QVERIFY(metadata.value("fileSize").toInteger() >= minimumSize);
            QCOMPARE(replies.first().first().toJsonObject().value("op").toString(), QStringLiteral("render"));
            QVERIFY(!replies.first().at(1).toByteArray().isEmpty());
            qInfo() << name << "first rendered page or frame after" << timer.elapsed() << "ms";
        };
        checkRender(QStringLiteral("large.pdf"), QStringLiteral("pdf"), 40LL * 1024 * 1024);
        checkRender(QStringLiteral("large.mp4"), QStringLiteral("media-video"), 1024LL * 1024 * 1024);

        ready.clear();
        for (const auto &name : {QStringLiteral("oversized.pdf"), QStringLiteral("oversized.mp4"),
                                QStringLiteral("oversized.txt")}) {
            widget.setUrl(remote(name));
            QTRY_VERIFY_WITH_TIMEOUT(!failed.isEmpty(), 12000);
            QCOMPARE(failed.takeFirst().first().toString(), QStringLiteral("File exceeds the 1 GiB input limit."));
            QVERIFY(ready.isEmpty());
            QVERIFY(!download->isVisible());
        }

        widget.setUrl(remote(QStringLiteral("manual.txt")));
        QTRY_VERIFY_WITH_TIMEOUT(download->isVisible(), 12000);
        failed.clear();
        download->trigger();
        auto status = widget.findChild<QLabel *>(QStringLiteral("previewStatus"));
        QVERIFY(status);
        QTRY_VERIFY(status->text().startsWith(QStringLiteral("Downloading network preview")));
        widget.hide();
        widget.setUrl(remote(QStringLiteral("sample.txt")));
        widget.show();
        QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 12000);
        QTRY_COMPARE(text->toPlainText(), QStringLiteral("Winix Preview SMB fixture\n"));
        QCOMPARE(ready.size(), 1);
        QVERIFY(failed.isEmpty());
        QVERIFY(!download->isVisible());

        widget.setUrl(remote(QStringLiteral("oversized.mp4")));
        QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 1, 12000);
        failed.clear();
        ready.clear();
        replies.clear();
        auto settings = WinixPreview::Settings::instance();
        QVERIFY(settings->setOptions(options, 2048 * WinixPreview::MiB));
        QTRY_VERIFY_WITH_TIMEOUT(!replies.isEmpty() || !failed.isEmpty(), 20000);
        QVERIFY2(failed.isEmpty(), qPrintable(failed.value(0).value(0).toString()));
        QVERIFY(!ready.isEmpty());
        QCOMPARE(ready.first().first().toJsonObject().value("fileSize").toInteger(), WinixPreview::DefaultPreviewSizeLimit + 1);
        QVERIFY(!replies.first().at(1).toByteArray().isEmpty());

        QVERIFY(settings->setOptions(options, WinixPreview::PreviewSizeLimits.back()));
        checkRender(QStringLiteral("maximum.mp4"), QStringLiteral("media-video"), WinixPreview::PreviewSizeLimits.back());
        QVERIFY(settings->setOptions(options, WinixPreview::PreviewSizeLimits.front()));
        QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 1, 12000);
        QCOMPARE(failed.first().first().toString(), QStringLiteral("File exceeds the 64 MiB input limit."));
        QVERIFY(!download->isVisible());
    }
    void rejectsOversizedRenderDimensions()
    {
        WinixPreview::PreviewWidget widget;
        auto session = widget.findChild<WinixPreview::Session *>();
        QVERIFY(session);
        QSignalSpy failed(&widget, &WinixPreview::PreviewWidget::previewFailed);

        const int oversized = std::numeric_limits<int>::max();
        Q_EMIT session->reply({{"op", "render"}, {"width", oversized}, {"height", oversized}, {"format", "rgba8888"}}, {});
        QCOMPARE(failed.size(), 1);
    }
    void settingsContextualHelp()
    {
        WinixPreview::PreviewWidget widget;
        widget.show();
        widget.showSettings();
        auto dialog = widget.findChild<QDialog *>(QStringLiteral("previewSettingsDialog"));
        QVERIFY(dialog && dialog->isVisible());
        QVERIFY(QTest::qWaitForWindowExposed(dialog));
        const auto output = qEnvironmentVariable("WINIXPREVIEW_HELP_SNAPSHOT_DIR");
        const auto snapshot = [&](const QString &name, QWidget *surface) {
            return output.isEmpty() || (QDir().mkpath(output)
                && surface->grab().save(QDir(output).filePath(name + QStringLiteral(".png"))));
        };
        QVERIFY(snapshot(QStringLiteral("settings"), dialog));
        for (const auto &name : {QStringLiteral("videoPreviewModeHelp"), QStringLiteral("imageBackgroundEnabledHelp")}) {
            auto help = dialog->findChild<KContextualHelpButton *>(name);
            QVERIFY(help && help->isVisible() && help->isEnabled());
            QVERIFY(help->focusPolicy() & Qt::TabFocus);
            QVERIFY(!help->accessibleName().isEmpty());
            QVERIFY(!help->accessibleDescription().isEmpty());
            const auto explanation = help->contextualHelpText();
            QVERIFY(!explanation.isEmpty());
            for (auto label : dialog->findChildren<QLabel *>()) {
                QVERIFY(label->text() != explanation || !label->isVisible());
            }
            // Hover help uses Qt's normal tooltip event, with the same explanation.
            QHelpEvent hover(QEvent::ToolTip, help->rect().center(), help->mapToGlobal(help->rect().center()));
            QApplication::sendEvent(help, &hover);
            QTRY_VERIFY(QToolTip::isVisible());
            QCOMPARE(QToolTip::text(), explanation);
            for (auto surface : QApplication::topLevelWidgets()) {
                if (surface->windowType() == Qt::ToolTip && surface->isVisible()) {
                    QVERIFY(snapshot(name + QStringLiteral("-hover"), surface));
                }
            }
            QToolTip::hideText();
            QTRY_VERIFY(!QToolTip::isVisible());
            for (const bool keyboard : {true, false}) {
                bool opened = false;
                bool correctText = false;
                bool saved = false;
                // The native help button opens a menu with its own event loop.
                QTimer::singleShot(50, dialog, [&] {
                    auto popup = QApplication::activePopupWidget();
                    if (!popup) { return; }
                    opened = popup->isVisible();
                    for (auto label : popup->findChildren<QLabel *>()) {
                        correctText |= label->isVisible() && label->text() == explanation;
                    }
                    saved = snapshot(name + (keyboard ? QStringLiteral("-keyboard") : QStringLiteral("-click")), popup);
                    popup->close();
                });
                if (keyboard) {
                    help->setFocus(Qt::TabFocusReason);
                    QTest::keyClick(help, Qt::Key_Space);
                } else {
                    QTest::mouseClick(help, Qt::LeftButton);
                }
                QTRY_VERIFY2(opened, qPrintable(name + (keyboard ? QStringLiteral(" keyboard popup") : QStringLiteral(" mouse popup"))));
                QVERIFY(correctText);
                QVERIFY(saved);
                // Let the window system finish dismissing this popup before opening another.
                QTest::qWait(100);
            }
        }
        // Help stays available while the image background controls are disabled.
        auto color = dialog->findChild<QComboBox *>(QStringLiteral("imageBackgroundColor"));
        QVERIFY(color && !color->isEnabled());
        dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Cancel)->click();
        QVERIFY(WinixPreview::Settings::instance()->options() == WinixPreview::PreviewOptions{});
    }
    void previewSizeSliderAppliesOnSave()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QFile fixture(directory.filePath(QStringLiteral("preview-size.txt")));
        QVERIFY(fixture.open(QIODevice::WriteOnly));
        QVERIFY(fixture.write(QByteArray("Preview size fixture\n").repeated(4096)) > 0);
        QVERIFY(fixture.resize(WinixPreview::PreviewSizeLimits.front() + 1));
        fixture.close();

        WinixPreview::PreviewWidget widget;
        QSignalSpy ready(&widget, &WinixPreview::PreviewWidget::previewReady);
        QSignalSpy failed(&widget, &WinixPreview::PreviewWidget::previewFailed);
        widget.show();
        widget.setUrl(QUrl::fromLocalFile(fixture.fileName()));
        QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 1, 12000);
        QVERIFY(failed.isEmpty());

        auto settings = WinixPreview::Settings::instance();
        widget.showSettings();
        QPointer<QDialog> dialog = widget.findChild<QDialog *>(QStringLiteral("previewSettingsDialog"));
        QVERIFY(dialog);
        auto slider = dialog->findChild<QSlider *>(QStringLiteral("previewSizeLimit"));
        auto value = dialog->findChild<QLabel *>(QStringLiteral("previewSizeLimitValue"));
        auto buttons = dialog->findChild<QDialogButtonBox *>();
        QVERIFY(slider && value && buttons);
        QCOMPARE(slider->minimum(), 0);
        QCOMPARE(slider->maximum(), 7);
        QCOMPARE(slider->value(), 4);
        QCOMPARE(value->text(), QStringLiteral("1 GiB"));
        slider->setValue(slider->minimum());
        QCOMPARE(value->text(), QStringLiteral("64 MiB"));
        QCOMPARE(settings->previewSizeLimit(), WinixPreview::DefaultPreviewSizeLimit);
        buttons->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(dialog.isNull());
        QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 1, 12000);
        QCOMPARE(failed.first().first().toString(), QStringLiteral("File exceeds the 64 MiB input limit."));
        QCOMPARE(settings->previewSizeLimit(), WinixPreview::PreviewSizeLimits.front());

        widget.showSettings();
        dialog = widget.findChild<QDialog *>(QStringLiteral("previewSettingsDialog"));
        QVERIFY(dialog);
        slider = dialog->findChild<QSlider *>(QStringLiteral("previewSizeLimit"));
        value = dialog->findChild<QLabel *>(QStringLiteral("previewSizeLimitValue"));
        buttons = dialog->findChild<QDialogButtonBox *>();
        QVERIFY(slider && value && buttons);
        QCOMPARE(slider->value(), 0);
        slider->setValue(slider->maximum());
        QCOMPARE(value->text(), QStringLiteral("8 GiB"));
        buttons->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(dialog.isNull());
        QCOMPARE(settings->previewSizeLimit(), WinixPreview::PreviewSizeLimits.front());
    }
    void spreadsheetScrollAndSwitchWorksheets()
    {
        WinixPreview::Session capabilitySession;
        QSignalSpy capabilities(&capabilitySession, &WinixPreview::Session::capabilities);
        capabilitySession.queryCapabilities();
        QVERIFY(capabilities.wait(8000));
        const auto backends = capabilities.first().first().toJsonObject().value("backends").toArray();
        const bool enabled = std::any_of(backends.begin(), backends.end(), [](const QJsonValue &value) {
            return value.toObject().value("id") == "calamine";
        });
        if (!enabled) { QSKIP("Calamine is disabled"); }

        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath(QStringLiteral("worksheets.xlsx"));
        const auto generator = QFINDTESTDATA("spreadsheet_fixture.py");
        QVERIFY(!generator.isEmpty());
        QProcess process;
        process.start(QStringLiteral("python3"), {generator, path});
        QVERIFY(process.waitForFinished(5000));
        QCOMPARE(process.exitCode(), 0);

        WinixPreview::PreviewWidget widget;
        widget.resize(620, 420);
        const QColor darkSheet(QStringLiteral("#20252b"));
        auto dark = widget.palette();
        dark.setColor(QPalette::Base, darkSheet);
        dark.setColor(QPalette::Text, QColor(QStringLiteral("#eeeeee")));
        widget.setPalette(dark);
        widget.show();
        QSignalSpy ready(&widget, &WinixPreview::PreviewWidget::previewReady);
        widget.setUrl(QUrl::fromLocalFile(path));
        const auto table = widget.findChild<QTableView *>(QStringLiteral("previewSpreadsheet"));
        const auto tabs = widget.findChild<QTabBar *>(QStringLiteral("previewWorksheets"));
        QVERIFY(table && tabs);
        QTRY_COMPARE(table->model()->index(0, 0).data().toString(), QStringLiteral("فاتورة ABC-123"));
        QCOMPARE(tabs->count(), 2);
        QCOMPARE(tabs->tabText(0), QStringLiteral("الحسابات"));
        QCOMPARE(table->layoutDirection(), Qt::RightToLeft);

        const auto model = table->model();
        const auto color = [model](int row, int column, int role = Qt::ForegroundRole) {
            return model->index(row, column).data(role).value<QColor>();
        };
        const auto sheetPixel = [table, model](int row, int column) {
            const auto point = table->visualRect(model->index(row, column)).topLeft() + QPoint(4, 4);
            const auto shot = table->viewport()->grab().toImage();
            return shot.pixelColor((QPointF(point) * shot.devicePixelRatio()).toPoint());
        };
        const QColor yellowFill(QStringLiteral("#ffde80"));
        const QColor sourceFill(QStringLiteral("#ccddf0"));
        QCOMPARE(color(0, 0), QColor(QStringLiteral("#505050")));
        QCOMPARE(color(0, 2), QColor(Qt::black));
        QCOMPARE(color(1, 0), QColor(Qt::black));
        QCOMPARE(color(1, 1), QColor(QStringLiteral("#e00000")));
        QCOMPARE(color(1, 2), QColor(QStringLiteral("#ffe000")));
        QCOMPARE(color(1, 3), QColor(QStringLiteral("#1f497d")));
        QCOMPARE(color(0, 1, Qt::BackgroundRole), yellowFill);
        QCOMPARE(sheetPixel(3, 0), QColor(Qt::white));
        QCOMPARE(sheetPixel(0, 1), yellowFill);
        QCOMPARE(sheetPixel(2, 1), sourceFill);

        for (const bool white : {false, true}) {
            widget.showSettings();
            QPointer dialog = widget.findChild<QDialog *>(QStringLiteral("previewSettingsDialog"));
            QVERIFY(dialog);
            const auto checkbox = dialog->findChild<QCheckBox *>(QStringLiteral("excelWhiteBackground"));
            QVERIFY(checkbox);
            QCOMPARE(checkbox->isChecked(), !white);
            checkbox->setChecked(white);
            dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
            QTRY_VERIFY(dialog.isNull());
            QCOMPARE(ready.size(), 1);
            QCOMPARE(sheetPixel(3, 0), white ? QColor(Qt::white) : darkSheet);
            QCOMPARE(sheetPixel(0, 1), yellowFill);
            QCOMPARE(sheetPixel(2, 1), white ? sourceFill : darkSheet);
            QCOMPARE(color(1, 0), white ? QColor(Qt::black) : QColor());
            QCOMPARE(color(1, 2), QColor(QStringLiteral("#ffe000")));
        }

        table->scrollTo(table->model()->index(69, 19), QAbstractItemView::PositionAtCenter);
        QTRY_COMPARE(table->model()->index(69, 19).data().toString(), QStringLiteral("far column"));
        table->scrollTo(table->model()->index(69, 0), QAbstractItemView::PositionAtCenter);
        QTRY_COMPARE(table->model()->index(69, 0).data().toString(), QStringLiteral("بعد التمرير"));

        tabs->setCurrentIndex(1);
        QTRY_COMPARE(table->model()->index(0, 0).data().toString(), QStringLiteral("Second sheet"));
        QCOMPARE(table->layoutDirection(), Qt::LeftToRight);
        tabs->setCurrentIndex(0);
        QTRY_COMPARE(table->model()->index(0, 0).data().toString(), QStringLiteral("فاتورة ABC-123"));
        widget.clear();
        QVERIFY(!table->isVisible());
        QCOMPARE(table->model()->rowCount(), 0);
    }
    void settingsControlVideoInAllWidgets()
    {
        QVERIFY(WinixPreview::Settings::instance()->setOptions({WinixPreview::VideoPreviewMode::FrameSequence}));
        const auto ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
        if (ffmpeg.isEmpty()) { QSKIP("FFmpeg fixture generator is unavailable"); }
        QTemporaryDir directory;
        const auto path = directory.filePath(QStringLiteral("video.mp4"));
        QProcess generator;
        generator.start(ffmpeg, {"-v", "error", "-nostdin", "-f", "lavfi", "-i",
            "testsrc2=s=320x180:d=6", "-c:v", "mpeg4", path});
        QVERIFY(generator.waitForFinished(15000));
        QCOMPARE(generator.exitCode(), 0);
        WinixPreview::PreviewWidget first, second;
        first.resize(420, 800);
        second.resize(420, 800);
        first.show();
        second.show();
        auto action = first.findChild<QAction *>(QStringLiteral("previewSettings"));
        QVERIFY(action);
        QVERIFY(action->isEnabled());
        QSignalSpy readyFirst(&first, &WinixPreview::PreviewWidget::previewReady);
        QSignalSpy readySecond(&second, &WinixPreview::PreviewWidget::previewReady);
        auto session = first.findChild<WinixPreview::Session *>();
        QSignalSpy replies(session, &WinixPreview::Session::reply);
        first.setUrl(QUrl::fromLocalFile(path));
        second.setUrl(QUrl::fromLocalFile(path));
        QTRY_VERIFY_WITH_TIMEOUT(!readyFirst.isEmpty() && !readySecond.isEmpty(), 15000);
        QCOMPARE(readyFirst.last().first().toJsonObject().value("pageCount").toInt(), 6);
        action->trigger();
        QPointer<QDialog> dialog = first.findChild<QDialog *>(QStringLiteral("previewSettingsDialog"));
        QVERIFY(dialog && dialog->isVisible());
        auto video = dialog->findChild<QComboBox *>(QStringLiteral("videoPreviewMode"));
        QVERIFY(video);
        video->setCurrentIndex(video->findData(static_cast<int>(WinixPreview::VideoPreviewMode::SingleFrame)));
        auto buttons = dialog->findChild<QDialogButtonBox *>();
        QVERIFY(buttons);
        const auto output = qEnvironmentVariable("WINIXPREVIEW_SETTINGS_SNAPSHOT_DIR");
        if (!output.isEmpty()) {
            QVERIFY(QDir().mkpath(output));
            QVERIFY(dialog->grab().save(QDir(output).filePath(QStringLiteral("settings-dialog.png"))));
        }
        buttons->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(!dialog);
        QCOMPARE(WinixPreview::Settings::instance()->options().videoPreviewMode, WinixPreview::VideoPreviewMode::FrameSequence);
        QCOMPARE(readyFirst.size(), 1);
        first.showSettings();
        dialog = first.findChild<QDialog *>(QStringLiteral("previewSettingsDialog"));
        QVERIFY(dialog);
        video = dialog->findChild<QComboBox *>(QStringLiteral("videoPreviewMode"));
        video->setCurrentIndex(video->findData(static_cast<int>(WinixPreview::VideoPreviewMode::SingleFrame)));
        replies.clear();
        dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY_WITH_TIMEOUT(readyFirst.size() > 1 && readySecond.size() > 1, 15000);
        QCOMPARE(readyFirst.last().first().toJsonObject().value("pageCount").toInt(), 1);
        QCOMPARE(readySecond.last().first().toJsonObject().value("pageCount").toInt(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(!replies.isEmpty(), 15000);
        if (!output.isEmpty()) {
            QTest::qWait(100);
            QVERIFY(first.grab().save(QDir(output).filePath(QStringLiteral("video-single.png"))));
        }
        const auto beforeFirst = readyFirst.size();
        const auto beforeSecond = readySecond.size();
        auto imageOptions = WinixPreview::Settings::instance()->options();
        imageOptions.imageBackgroundEnabled = true;
        imageOptions.imageBackgroundColor = Qt::black;
        QVERIFY(WinixPreview::Settings::instance()->setOptions(imageOptions));
        QTest::qWait(150);
        QCOMPARE(readyFirst.size(), beforeFirst);
        QCOMPARE(readySecond.size(), beforeSecond);
        // Changing during startup must not leave the old mode on screen.
        readyFirst.clear();
        first.setUrl(QUrl::fromLocalFile(path));
        QVERIFY(WinixPreview::Settings::instance()->setOptions({WinixPreview::VideoPreviewMode::FrameSequence}));
        QTRY_VERIFY_WITH_TIMEOUT(!readyFirst.isEmpty(), 15000);
        QCOMPARE(readyFirst.last().first().toJsonObject().value("pageCount").toInt(), 6);
        QTRY_COMPARE_WITH_TIMEOUT(readySecond.last().first().toJsonObject().value("pageCount").toInt(), 6, 15000);
        if (!output.isEmpty()) {
            QTest::qWait(250);
            QVERIFY(first.grab().save(QDir(output).filePath(QStringLiteral("video-sequence.png"))));
        }
        QSignalSpy failed(&first, &WinixPreview::PreviewWidget::previewFailed);
        first.setUrl(QUrl(QStringLiteral("https://example.org/unavailable")));
        QTRY_VERIFY(!failed.isEmpty());
        QVERIFY(action->isEnabled());
    }
    void mediaPlayback()
    {
        const auto ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
        if (ffmpeg.isEmpty()) { QSKIP("FFmpeg fixture generator is unavailable"); }
        QTemporaryDir directory;
        const auto path = directory.filePath(QStringLiteral("playback.mp4"));
        QProcess generator;
        generator.start(ffmpeg, {"-v", "error", "-nostdin", "-f", "lavfi", "-i",
            "testsrc2=s=320x180:d=4", "-c:v", "mpeg4", path});
        QVERIFY(generator.waitForFinished(15000));
        QCOMPARE(generator.exitCode(), 0);

        WinixPreview::PreviewWidget widget;
        widget.resize(420, 420);
        QSignalSpy ready(&widget, &WinixPreview::PreviewWidget::previewReady);
        QSignalSpy failed(&widget, &WinixPreview::PreviewWidget::previewFailed);
        auto session = widget.findChild<WinixPreview::Session *>();
        int frames = 0;
        qint64 lastFrame = -1;
        qint64 lastSeek = -1;
        connect(session, &WinixPreview::Session::reply, &widget, [&](const QJsonObject &reply, const QByteArray &) {
            if (reply.value("stream") == "video") {
                ++frames;
                lastFrame = reply.value("positionUs").toInteger(-1);
            } else if (reply.value("op") == "playback-seek") {
                lastSeek = reply.value("positionUs").toInteger(-1);
            }
        });
        widget.show();
        widget.setUrl(QUrl::fromLocalFile(path));
        auto toggle = widget.findChild<QToolButton *>("mediaPlayPause");
        auto slider = widget.findChild<QSlider *>("mediaSeek");
        auto surface = widget.findChild<QWidget *>("mediaSurface");
        QVERIFY(toggle && slider && surface);
        QTRY_VERIFY_WITH_TIMEOUT(toggle->isVisible(), 15000);
        QCOMPARE(ready.last().first().toJsonObject().value("kind").toString(), QStringLiteral("playback"));
        QCOMPARE(toggle->accessibleName(), QStringLiteral("Play"));
        QCOMPARE(slider->maximum(), 4000);
        QCOMPARE(frames, 0);
        toggle->click();
        QTRY_VERIFY_WITH_TIMEOUT(slider->value() > 200 && frames > 5, 5000);
        QTRY_COMPARE(surface->height(), qRound(surface->width() * 9.0 / 16));
        const auto controlsGap = toggle->geometry().top() - surface->geometry().bottom() - 1;
        QVERIFY(controlsGap >= 0 && controlsGap <= 12);
        const auto group = surface->geometry().united(toggle->geometry()).united(slider->geometry());
        QVERIFY(qAbs(group.center().y() - surface->parentWidget()->rect().center().y()) <= 2);
        toggle->click();
        const auto paused = slider->value();
        QTest::qWait(200);
        QCOMPARE(slider->value(), paused);

        const auto pointAt = [slider](int percentage) {
            return QPoint(slider->width() * percentage / 100, slider->height() / 2);
        };
        QTest::mouseClick(slider, Qt::LeftButton, Qt::NoModifier, pointAt(75));
        QVERIFY(qAbs(slider->value() - 3000) < 120);
        QTRY_COMPARE(lastSeek, qint64(slider->value()) * 1000);
        QTest::mouseClick(slider, Qt::LeftButton, Qt::NoModifier, pointAt(25));
        const auto clickedBack = slider->value();
        QVERIFY(qAbs(clickedBack - 1000) < 120);
        QTRY_COMPARE(lastSeek, qint64(clickedBack) * 1000);

        QTest::mousePress(slider, Qt::LeftButton, Qt::NoModifier, pointAt(25));
        QVERIFY(slider->isSliderDown());
        QTest::mouseMove(slider, pointAt(60));
        QCOMPARE(slider->value(), clickedBack);
        QTest::mouseRelease(slider, Qt::LeftButton, Qt::NoModifier, pointAt(60));
        QVERIFY(qAbs(slider->value() - 2400) < 120);
        QTRY_COMPARE(lastSeek, qint64(slider->value()) * 1000);

        slider->setValue(2200);
        slider->setValue(2500);
        QTRY_VERIFY_WITH_TIMEOUT(lastFrame >= 2500000, 5000);
        QCOMPARE(slider->value(), 2500);
        toggle->click();
        QTRY_VERIFY_WITH_TIMEOUT(slider->value() > 2700, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(toggle->accessibleName(), QStringLiteral("Play"), 5000);
        QCOMPARE(slider->value(), 4000);
        toggle->click();
        QTRY_VERIFY_WITH_TIMEOUT(slider->value() > 150 && slider->value() < 1000, 5000);
        widget.hide();
        widget.show();
        QTRY_VERIFY_WITH_TIMEOUT(ready.size() == 2, 15000);
        QCOMPARE(toggle->accessibleName(), QStringLiteral("Play"));
        QCOMPARE(slider->value(), 0);
        auto autoplay = WinixPreview::Settings::instance()->options();
        autoplay.mediaAutoPlay = true;
        QVERIFY(WinixPreview::Settings::instance()->setOptions(autoplay));
        widget.setUrl(QUrl::fromLocalFile(path));
        QTRY_VERIFY_WITH_TIMEOUT(ready.size() == 3 && slider->value() > 150, 15000);
        QCOMPARE(toggle->accessibleName(), QStringLiteral("Pause"));
        widget.clear();
        QCOMPARE(slider->value(), 0);
        QVERIFY(failed.isEmpty());
    }
    void playbackTracksDoNotShareReadPosition()
    {
        const auto ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
        if (ffmpeg.isEmpty()) { QSKIP("FFmpeg fixture generator is unavailable"); }
        QTemporaryDir directory;
        const auto path = directory.filePath(QStringLiteral("fragmented.mp4"));
        QProcess generator;
        generator.start(ffmpeg, {"-v", "error", "-nostdin", "-f", "lavfi", "-i", "testsrc2=s=320x180:r=30:d=2",
            "-f", "lavfi", "-i", "sine=duration=1.1", "-c:v", "mpeg4", "-g", "30", "-c:a", "aac",
            "-movflags", "frag_keyframe+empty_moov", path});
        QVERIFY(generator.waitForFinished(15000));
        QCOMPARE(generator.exitCode(), 0);

        WinixPreview::Session session;
        QSignalSpy ready(&session, &WinixPreview::Session::ready);
        QSignalSpy replies(&session, &WinixPreview::Session::reply);
        QSignalSpy failed(&session, &WinixPreview::Session::failed);
        session.open(QUrl::fromLocalFile(path));
        QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 15000);
        QVERIFY(ready.first().first().toJsonObject().value("playbackIndependentStreams").toBool());

        session.request({{"op", "playback-seek"}, {"positionUs", 0}, {"independentStreams", true}});
        QTRY_COMPARE(replies.size(), 1);
        for (int block = 0; block < 16; ++block) {
            replies.clear();
            session.request({{"op", "playback-read"}, {"track", "audio"}});
            QTRY_COMPARE(replies.size(), 1);
            QCOMPARE(replies.first().first().toJsonObject().value("stream").toString(), QStringLiteral("audio"));
        }
        QVERIFY(replies.first().first().toJsonObject().value("positionUs").toInteger() > 250000);
        replies.clear();
        session.request({{"op", "playback-read"}, {"track", "video"}, {"width", 320}});
        QTRY_COMPARE(replies.size(), 1);
        const auto video = replies.first().first().toJsonObject();
        QCOMPARE(video.value("stream").toString(), QStringLiteral("video"));
        QVERIFY(video.value("positionUs").toInteger(-1) >= 0);
        QVERIFY(video.value("positionUs").toInteger() < 40000);

        replies.clear();
        session.request({{"op", "playback-seek"}, {"positionUs", 1500000}, {"independentStreams", true}});
        QTRY_VERIFY(!replies.isEmpty() || !failed.isEmpty());
        QVERIFY2(failed.isEmpty(), failed.isEmpty() ? "" : qPrintable(failed.first().first().toString()));
        replies.clear();
        session.request({{"op", "playback-read"}, {"track", "audio"}});
        QTRY_COMPARE(replies.size(), 1);
        QCOMPARE(replies.first().first().toJsonObject().value("stream").toString(), QStringLiteral("end"));
        replies.clear();
        session.request({{"op", "playback-read"}, {"track", "video"}, {"width", 320}});
        QTRY_COMPARE(replies.size(), 1);
        const auto remaining = replies.first().first().toJsonObject();
        QCOMPARE(remaining.value("stream").toString(), QStringLiteral("video"));
        QVERIFY(remaining.value("positionUs").toInteger(-1) >= 1500000);
    }
    void imageBackgroundSettings_data()
    {
        QTest::addColumn<QString>("format");
        QTest::newRow("png") << QStringLiteral("png");
        QTest::newRow("svg") << QStringLiteral("svg");
        QTest::newRow("imagemagick") << QStringLiteral("miff");
    }
    void imageBackgroundSettings()
    {
        QFETCH(QString, format);
        QTemporaryDir directory;
        const auto png = directory.filePath(QStringLiteral("transparent.png"));
        const auto path = directory.filePath(QStringLiteral("transparent.") + format);
        QImage source(160, 120, QImage::Format_RGBA8888);
        source.fill(Qt::transparent);
        {
            QPainter painter(&source);
            painter.fillRect(0, 0, 40, 120, QColor(255, 0, 0, 128));
            painter.fillRect(120, 0, 40, 120, Qt::red);
        }
        QVERIFY(source.save(png));
        if (format == QStringLiteral("svg")) {
            if (!QImageReader::supportedImageFormats().contains("svg")) { QSKIP("Qt SVG reader is unavailable"); }
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"160\" height=\"120\">"
                "<rect width=\"40\" height=\"120\" fill=\"red\" fill-opacity=\"0.5\"/>"
                "<rect x=\"120\" width=\"40\" height=\"120\" fill=\"red\"/></svg>");
        } else if (format == QStringLiteral("miff")) {
            auto convert = QStandardPaths::findExecutable(QStringLiteral("magick"));
            if (convert.isEmpty()) { convert = QStandardPaths::findExecutable(QStringLiteral("convert")); }
            if (convert.isEmpty()) { QSKIP("ImageMagick fixture generator is unavailable"); }
            WinixPreview::Session capabilities;
            QSignalSpy reported(&capabilities, &WinixPreview::Session::capabilities);
            capabilities.queryCapabilities();
            QVERIFY(reported.wait(10000));
            if (reported.first().first().toJsonObject().value("additionalImageFormats").toArray().isEmpty()) {
                QSKIP("Optional ImageMagick backend is disabled");
            }
            capabilities.cancel();
            QProcess generator;
            generator.start(convert, {png, path});
            QVERIFY(generator.waitForFinished(15000));
            QCOMPARE(generator.exitCode(), 0);
        }
        WinixPreview::PreviewWidget first, second;
        const QColor theme(29, 37, 45);
        for (auto widget : {&first, &second}) {
            widget->resize(520, 650);
            auto palette = widget->palette();
            palette.setColor(QPalette::Window, theme);
            palette.setColor(QPalette::WindowText, Qt::white);
            widget->setPalette(palette);
            widget->show();
        }
        auto session = first.findChild<WinixPreview::Session *>();
        auto secondSession = second.findChild<WinixPreview::Session *>();
        QSignalSpy ready(session, &WinixPreview::Session::ready);
        QSignalSpy secondReady(secondSession, &WinixPreview::Session::ready);
        QSignalSpy replies(session, &WinixPreview::Session::reply);
        QSignalSpy secondReplies(secondSession, &WinixPreview::Session::reply);
        first.setUrl(QUrl::fromLocalFile(path));
        second.setUrl(QUrl::fromLocalFile(path));
        QTRY_VERIFY_WITH_TIMEOUT(!replies.isEmpty() && !secondReplies.isEmpty(), 15000);
        QCOMPARE(ready.last().first().toJsonObject().value("backend").toString(),
            format == QStringLiteral("miff") ? QStringLiteral("imagemagick") : QStringLiteral("image"));
        const auto header = replies.last().first().toJsonObject();
        const auto payload = replies.last().at(1).toByteArray();
        const QImage decoded(reinterpret_cast<const uchar *>(payload.constData()),
            header.value("width").toInt(), header.value("height").toInt(), QImage::Format_RGBA8888);
        QCOMPARE(decoded.pixelColor(decoded.rect().center()).alpha(), 0);
        auto pages = first.findChild<WinixPreview::PageView *>();
        auto secondPages = second.findChild<WinixPreview::PageView *>();
        const auto centerColor = [](WinixPreview::PageView *view) {
            const auto shot = view->viewport()->grab().toImage();
            return shot.pixelColor(shot.rect().center());
        };
        QTRY_COMPARE(centerColor(pages), theme);
        QTRY_COMPARE(centerColor(secondPages), theme);
        const auto output = qEnvironmentVariable("WINIXPREVIEW_IMAGE_BACKGROUND_SNAPSHOT_DIR");
        const auto snapshot = [&](const QString &name, QWidget *widget) {
            if (output.isEmpty()) { return true; }
            return QDir().mkpath(output) && widget->grab().save(QDir(output).filePath(format + '-' + name + ".png"));
        };
        QVERIFY(snapshot(QStringLiteral("disabled"), &first));
        first.showSettings();
        QPointer<QDialog> dialog = first.findChild<QDialog *>(QStringLiteral("previewSettingsDialog"));
        auto enabled = dialog->findChild<QCheckBox *>(QStringLiteral("imageBackgroundEnabled"));
        auto color = dialog->findChild<QComboBox *>(QStringLiteral("imageBackgroundColor"));
        QVERIFY(enabled && color);
        QVERIFY(!enabled->isChecked());
        QVERIFY(!color->isEnabled());
        QCOMPARE(color->currentIndex(), 0);
        QVERIFY(snapshot(QStringLiteral("settings-disabled"), dialog));
        enabled->setChecked(true);
        color->setCurrentIndex(1);
        dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Cancel)->click();
        QTRY_VERIFY(!dialog);
        QVERIFY(!WinixPreview::Settings::instance()->options().imageBackgroundEnabled);
        QCOMPARE(centerColor(pages), theme);
        for (const auto &expected : {QColor(Qt::white), QColor(Qt::black), QColor(QStringLiteral("#336699"))}) {
            first.showSettings();
            dialog = first.findChild<QDialog *>(QStringLiteral("previewSettingsDialog"));
            enabled = dialog->findChild<QCheckBox *>(QStringLiteral("imageBackgroundEnabled"));
            color = dialog->findChild<QComboBox *>(QStringLiteral("imageBackgroundColor"));
            enabled->setChecked(true);
            if (expected == QColor(Qt::white)) {
                color->setCurrentIndex(0);
            } else if (expected == QColor(Qt::black)) {
                color->setCurrentIndex(1);
            } else {
                color->setCurrentIndex(2);
                QTimer::singleShot(0, dialog, [dialog, expected] {
                    auto picker = dialog->findChild<QColorDialog *>(QStringLiteral("imageBackgroundColorDialog"));
                    QVERIFY(picker);
                    picker->setCurrentColor(expected);
                    picker->accept();
                });
                dialog->findChild<QPushButton *>(QStringLiteral("chooseImageBackgroundColor"))->click();
                QVERIFY(snapshot(QStringLiteral("settings-custom"), dialog));
            }
            dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
            QTRY_VERIFY(!dialog);
            QTRY_COMPARE(centerColor(pages), expected);
            QTRY_COMPARE(centerColor(secondPages), expected);
            // Opaque pixels remain unchanged; partial alpha blends with the chosen background.
            const auto shot = pages->viewport()->grab().toImage();
            const auto center = shot.rect().center();
            const int offset = 3 * header.value("width").toInt() / 8;
            QCOMPARE(shot.pixelColor(center + QPoint(offset, 0)), QColor(Qt::red));
            const auto mixed = shot.pixelColor(center - QPoint(offset, 0));
            QVERIFY(qAbs(mixed.red() - (255 + expected.red()) / 2) <= 1);
            QVERIFY(qAbs(mixed.green() - expected.green() / 2) <= 1);
            QVERIFY(qAbs(mixed.blue() - expected.blue() / 2) <= 1);
            QVERIFY(snapshot(expected.name().mid(1), &first));
        }
        first.showSettings();
        dialog = first.findChild<QDialog *>(QStringLiteral("previewSettingsDialog"));
        enabled = dialog->findChild<QCheckBox *>(QStringLiteral("imageBackgroundEnabled"));
        color = dialog->findChild<QComboBox *>(QStringLiteral("imageBackgroundColor"));
        QCOMPARE(color->currentIndex(), 2);
        QCOMPARE(WinixPreview::Settings::instance()->options().imageBackgroundColor, QColor(QStringLiteral("#336699")));
        // Cancelling a second custom selection keeps the previous color.
        QTimer::singleShot(0, dialog, [dialog] {
            auto picker = dialog->findChild<QColorDialog *>(QStringLiteral("imageBackgroundColorDialog"));
            QVERIFY(picker);
            picker->setCurrentColor(Qt::green);
            picker->reject();
        });
        dialog->findChild<QPushButton *>(QStringLiteral("chooseImageBackgroundColor"))->click();
        enabled->setChecked(false);
        QVERIFY(!color->isEnabled());
        dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        QTRY_VERIFY(!dialog);
        QTRY_COMPARE(centerColor(pages), theme);
        QTRY_COMPARE(centerColor(secondPages), theme);
        QCOMPARE(WinixPreview::Settings::instance()->options().imageBackgroundColor, QColor(QStringLiteral("#336699")));
        QCOMPARE(ready.size(), 1);
        QCOMPARE(secondReady.size(), 1);
        QCOMPARE(replies.size(), 1);
        QCOMPARE(secondReplies.size(), 1);
    }
    void contentCentersByDimensions_data()
    {
        QTest::addColumn<int>("count");
        QTest::addColumn<double>("ratio");
        QTest::addColumn<double>("nativeWidth");
        QTest::addColumn<bool>("fits");
        QTest::newRow("square-image") << 1 << 1.0 << 160.0 << true;
        QTest::newRow("landscape-image") << 1 << 0.25 << 160.0 << true;
        QTest::newRow("short-portrait-image") << 1 << 1.5 << 160.0 << true;
        QTest::newRow("three-wide-pages") << 3 << 0.125 << 0.0 << true;
        QTest::newRow("tall-page") << 1 << 4.0 << 0.0 << false;
        QTest::newRow("long-document") << 15 << 1.414 << 0.0 << false;
    }
    void contentCentersByDimensions()
    {
        QFETCH(int, count);
        QFETCH(double, ratio);
        QFETCH(double, nativeWidth);
        QFETCH(bool, fits);
        WinixPreview::PageView view;
        view.resize(420, 760);
        auto colors = view.palette();
        colors.setColor(QPalette::Window, QColor(20, 20, 20));
        colors.setColor(QPalette::WindowText, Qt::white);
        view.setPalette(colors);
        QSet<int> supplied;
        connect(&view, &WinixPreview::PageView::renderRequested, &view, [&](int page, int width) {
            QImage image(width, qMax(1, qRound(width * ratio)), QImage::Format_RGBA8888);
            image.fill(Qt::red);
            QTimer::singleShot(0, &view, [&, page, width, image] {
                view.supply(page, width, image);
                supplied.insert(page);
            });
        });
        view.show();
        view.setDocument(count, ratio, nativeWidth);
        QTRY_VERIFY(supplied.contains(0) && (!fits || supplied.size() == count));
        QTest::qWait(30);
        const auto shot = view.viewport()->grab().toImage().convertToFormat(QImage::Format_RGB32);
        int left = shot.width(), right = -1, top = shot.height(), bottom = -1, bands = 0;
        bool previousRow = false;
        for (int y = 0; y < shot.height(); ++y) {
            const auto row = reinterpret_cast<const QRgb *>(shot.constScanLine(y));
            bool redRow = false;
            for (int x = 0; x < shot.width(); ++x) {
                if (row[x] == qRgb(255, 0, 0)) {
                    left = qMin(left, x); right = qMax(right, x);
                    top = qMin(top, y); bottom = qMax(bottom, y);
                    redRow = true;
                }
            }
            if (redRow && !previousRow) { ++bands; }
            previousRow = redRow;
        }
        QVERIFY(right >= left && bottom >= top);
        const QRect content(QPoint(left, top), QPoint(right, bottom));
        const auto center = QRect(QPoint(), shot.size()).center();
        const int tolerance = qCeil(2 * view.devicePixelRatioF());
        QVERIFY(qAbs(content.center().x() - center.x()) <= tolerance);
        if (fits) {
            QVERIFY(qAbs(content.center().y() - center.y()) <= tolerance);
            QCOMPARE(view.verticalScrollBar()->maximum(), 0);
            QCOMPARE(bands, count);
        } else {
            QVERIFY(view.verticalScrollBar()->maximum() > 0);
            QVERIFY(qAbs(content.top() - qRound(18 * view.devicePixelRatioF())) <= tolerance);
        }
        const auto output = qEnvironmentVariable("WINIXPREVIEW_CENTER_SNAPSHOT_DIR");
        if (!output.isEmpty()) {
            QVERIFY(QDir().mkpath(output));
            QVERIFY(shot.save(QDir(output).filePath(QString::fromLatin1(QTest::currentDataTag()) + QStringLiteral(".png"))));
        }
    }
    void wheelScrollDistanceMatchesText()
    {
        WinixPreview::PageView pages;
        pages.resize(600, 500);
        pages.show();
        pages.setDocument(30, 1.414);
        QPlainTextEdit text;
        text.setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        text.resize(600, 500);
        text.setPlainText(QStringLiteral("a,b,c\n").repeated(1000));
        text.show();
        QTest::qWait(30);
        const auto wheel = [](QWidget *viewport) {
            const QPointF position(100, 100);
            QWheelEvent event(position, viewport->mapToGlobal(position.toPoint()), {}, QPoint(0, -120),
                Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(viewport, &event);
        };
        wheel(pages.viewport());
        wheel(text.viewport());
        const int pagePixels = pages.verticalScrollBar()->value();
        const int textPixels = text.verticalScrollBar()->value() * text.fontMetrics().lineSpacing();
        qInfo() << "One wheel notch, logical pixels: pages" << pagePixels << "text" << textPixels;
        QVERIFY(textPixels > 0);
        QVERIFY(pagePixels >= textPixels / 2);
        QVERIFY(pagePixels <= textPixels * 2);
    }
    void wheelZoomKeepsPointOnScrolledPage()
    {
        WinixPreview::PageView view;
        view.resize(580, 440);
        view.setWheelZoomEnabled(true);
        constexpr int markedPage = 3;
        QSignalSpy requests(&view, &WinixPreview::PageView::renderRequested);
        connect(&view, &WinixPreview::PageView::renderRequested, &view, [&](int page, int width) {
            QImage image(width, width, QImage::Format_RGBA8888);
            image.fill(Qt::white);
            if (page == markedPage) {
                QPainter painter(&image);
                painter.fillRect(qRound(width * 0.64) - 4, qRound(width * 0.47) - 4, 8, 8, Qt::red);
            }
            QTimer::singleShot(0, &view, [&, page, width, image] { view.supply(page, width, image); });
        });
        view.show();
        view.setDocument(8, 1);
        QTRY_VERIFY(!requests.isEmpty());
        const int pageWidth = qRound(requests.first().at(1).toInt() / view.devicePixelRatioF());
        view.verticalScrollBar()->setValue(markedPage * (pageWidth + 18) + 100);
        const auto markerPosition = [&] {
            const auto shot = view.viewport()->grab().toImage().convertToFormat(QImage::Format_RGB32);
            for (int y = 0; y < shot.height(); ++y) {
                const auto row = reinterpret_cast<const QRgb *>(shot.constScanLine(y));
                for (int x = 0; x < shot.width(); ++x) {
                    if (row[x] == qRgb(255, 0, 0)) {
                        return QPoint(qRound(x / shot.devicePixelRatio()), qRound(y / shot.devicePixelRatio()));
                    }
                }
            }
            return QPoint(-1, -1);
        };
        QTRY_VERIFY(markerPosition().x() >= 0);
        const auto anchor = markerPosition();
        controlWheel(view.viewport(), anchor, 120);
        QCOMPARE(view.zoom(), WinixPreview::PageView::ZoomStep);
        QVERIFY(view.horizontalScrollBar()->value() > 0);
        QTRY_VERIFY((markerPosition() - anchor).manhattanLength() <= 3);
        controlWheel(view.viewport(), anchor, 0, -120);
        QCOMPARE(view.zoom(), 1.0);
        QTRY_VERIFY((markerPosition() - anchor).manhattanLength() <= 3);
    }
    void dragPanAfterZoom_data()
    {
        QTest::addColumn<QByteArray>("backend");
        QTest::addColumn<QSize>("pageSize");
        QTest::addColumn<int>("pageCount");
        QTest::addColumn<double>("zoom");
        QTest::addColumn<QPoint>("movement");
        QTest::newRow("tall-image") << QByteArray("image") << QSize(400, 2400) << 1 << 3.0 << QPoint(0, 30);
        QTest::newRow("wide-image") << QByteArray("image") << QSize(2400, 400) << 1 << 3.0 << QPoint(30, 0);
        QTest::newRow("small-image") << QByteArray("image") << QSize(64, 64) << 1 << 3.0 << QPoint();
        QTest::newRow("imagemagick") << QByteArray("imagemagick") << QSize(1600, 1600) << 1 << 3.0 << QPoint(30, 30);
        QTest::newRow("eps") << QByteArray("eps") << QSize(1600, 1600) << 1 << 3.0 << QPoint(30, 30);
        QTest::newRow("pdf") << QByteArray("pdf") << QSize(600, 800) << 4 << 3.0 << QPoint(30, 30);
        QTest::newRow("pdf-stack-only") << QByteArray("pdf") << QSize(800, 200) << 20 << 1.02 << QPoint();
        QTest::newRow("comic") << QByteArray("comic") << QSize(700, 990) << 4 << 3.0 << QPoint(30, 30);
        QTest::newRow("word") << QByteArray("docboss") << QSize(600, 800) << 4 << 3.0 << QPoint(30, 30);
        QTest::newRow("powerpoint") << QByteArray("powerpoint") << QSize(1600, 900) << 4 << 3.0 << QPoint(30, 30);
        QTest::newRow("markdown") << QByteArray("markdown") << QSize(600, 800) << 4 << 3.0 << QPoint();
    }
    void dragPanAfterZoom()
    {
        QFETCH(QByteArray, backend);
        QFETCH(QSize, pageSize);
        QFETCH(int, pageCount);
        QFETCH(double, zoom);
        QFETCH(QPoint, movement);

        WinixPreview::PreviewWidget widget;
        widget.resize(620, 450);
        widget.show();
        auto *pages = widget.findChild<WinixPreview::PageView *>();
        auto *session = widget.findChild<WinixPreview::Session *>();
        auto *fit = widget.findChild<QAction *>(QStringLiteral("resetZoom"));
        QVERIFY(pages && session && fit);
        widget.setUrl(QUrl::fromLocalFile(m_settingsDirectory.filePath(QStringLiteral("pages"))));
        session->cancel();
        connect(pages, &WinixPreview::PageView::renderRequested, &widget, [&](int page, int width) {
            QTimer::singleShot(0, &widget, [session, page, width] {
                Q_EMIT session->reply({{"op", "render"}, {"page", page}, {"requestWidth", width},
                    {"width", 1}, {"height", 1}, {"format", "rgba8888"}}, QByteArray(4, '\xff'));
            });
        });
        Q_EMIT session->ready({{"kind", "pages"}, {"backend", QString::fromLatin1(backend)}, {"pageCount", pageCount},
            {"pageWidth", pageSize.width()}, {"pageHeight", pageSize.height()}, {"nativePixels", backend == "image"}});
        QTRY_VERIFY(pages->hasVisibleResult());

        auto *viewport = pages->viewport();
        auto *window = widget.windowHandle();
        QCOMPARE(viewport->cursor().shape(), Qt::ArrowCursor);
        pages->setZoom(zoom);
        const bool canPan = !movement.isNull();
        const auto idleCursor = canPan ? Qt::OpenHandCursor : Qt::ArrowCursor;
        QTRY_COMPARE(viewport->cursor().shape(), idleCursor);
        const QPoint start = viewport->mapTo(&widget, viewport->rect().center());
        const QPoint end = start - QPoint(30, 30);
        const auto scrollPosition = [&] {
            return QPoint(pages->horizontalScrollBar()->value(), pages->verticalScrollBar()->value());
        };
        const QPoint before = scrollPosition();

        QTest::mousePress(window, Qt::RightButton, Qt::NoModifier, start);
        QTest::mouseMove(window, end);
        QTest::mouseRelease(window, Qt::RightButton, Qt::NoModifier, end);
        QCOMPARE(viewport->cursor().shape(), idleCursor);
        QCOMPARE(scrollPosition(), before);

        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
        QCOMPARE(viewport->cursor().shape(), canPan ? Qt::ClosedHandCursor : Qt::ArrowCursor);
        QTest::mouseMove(window, end);
        QCOMPARE(scrollPosition(), before + movement);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, end);
        QCOMPARE(viewport->cursor().shape(), idleCursor);
        QTest::mouseMove(window, start);
        QCOMPARE(scrollPosition(), before + movement);

        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
        QEvent ungrab(QEvent::UngrabMouse);
        QCoreApplication::sendEvent(viewport, &ungrab);
        QCOMPARE(viewport->cursor().shape(), idleCursor);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, start);

        fit->trigger();
        QCOMPARE(pages->zoom(), 1.0);
        QCOMPARE(viewport->cursor().shape(), Qt::ArrowCursor);
    }
    void shortVisiblePagesDoNotRerenderInALoop_data()
    {
        QTest::addColumn<bool>("largeReplies");
        QTest::newRow("many-small-pages") << false;
        QTest::newRow("cache-budget-exhausted") << true;
    }
    void shortVisiblePagesDoNotRerenderInALoop()
    {
        QFETCH(bool, largeReplies);
        WinixPreview::PageView view;
        view.resize(500, 800);
        QMap<int, int> renders;
        int count = 0;
        QImage large(2048, 2048, QImage::Format_RGBA8888);
        large.fill(Qt::red);
        connect(&view, &WinixPreview::PageView::renderRequested, &view, [&](int page, int width) {
            ++renders[page];
            // Bound the old failure so a regression cannot hang the test.
            if (++count > 24) { return; }
            QImage image = largeReplies ? large : QImage(width, qMax(1, width / 5), QImage::Format_RGBA8888);
            image.fill(Qt::red);
            QTimer::singleShot(0, &view, [&, page, width, image] { view.supply(page, width, image); });
        });
        view.show();
        view.setDocument(40, 0.2);
        QTest::qWait(150);
        QVERIFY(renders.size() > 3);
        for (auto it = renders.cbegin(); it != renders.cend(); ++it) {
            QVERIFY2(it.value() <= 2, qPrintable(QStringLiteral("Page %1 rendered %2 times").arg(it.key()).arg(it.value())));
        }
        QVERIFY(count < 24);
    }
    void presentationPreviewsFourSlidesThenWaitsForScrolling()
    {
        WinixPreview::PageView view;
        view.resize(480, 360);
        QList<int> rendered;
        connect(&view, &WinixPreview::PageView::renderRequested, &view, [&](int page, int width) {
            rendered.append(page);
            QTimer::singleShot(0, &view, [&, page, width] {
                if (page == 2) {
                    view.unavailable(page, width);
                    return;
                }
                QImage image(width, width, QImage::Format_RGBA8888);
                image.fill(Qt::red);
                view.supply(page, width, image);
            });
        });
        view.show();
        view.setDocument(12, 1.0, 0, false, 4);
        QTRY_COMPARE(rendered, (QList<int>{0, 1, 2, 3}));
        QTest::qWait(140);
        QCOMPARE(rendered.size(), 4);
        view.verticalScrollBar()->setValue(view.verticalScrollBar()->maximum());
        QTRY_COMPARE(rendered.last(), 11);
        QVERIFY(!rendered.contains(4));
    }
    void heightResizeKeepsRenderedPage()
    {
        WinixPreview::PageView view;
        view.resize(500, 600);
        QSignalSpy requests(&view, &WinixPreview::PageView::renderRequested);
        view.show();
        view.setDocument(1, 2);
        QTRY_VERIFY(!requests.isEmpty());
        const int width = requests.last().at(1).toInt();
        QImage image(width, 2 * width, QImage::Format_RGBA8888);
        image.fill(Qt::red);
        view.supply(0, width, image);
        QTest::qWait(30);
        requests.clear();
        view.resize(500, 650);
        QTest::qWait(120);
        QCOMPARE(requests.size(), 0);
    }
    void renderedFilesScroll_data()
    {
        QTest::addColumn<QString>("format");
        for (const auto &format : {"pdf", "md", "mp4", "csv"}) {
            QTest::newRow(format) << QString::fromLatin1(format);
        }
    }
    void renderedFilesScroll()
    {
        QFETCH(QString, format);
        QTemporaryDir directory;
        QString path = directory.filePath(QStringLiteral("scroll.") + format);
        if (format == "pdf") {
            const auto supplied = qEnvironmentVariable("WINIXPREVIEW_TEST_SCROLL_PDF");
            if (!supplied.isEmpty()) {
                path = supplied;
            } else {
                QPdfWriter writer(path);
                writer.setResolution(72);
                QPainter painter(&writer);
                for (int page = 0; page < 5; ++page) {
                    if (page) { QVERIFY(writer.newPage()); }
                    painter.drawText(40, 60, QStringLiteral("Scroll page %1").arg(page + 1));
                }
            }
        } else if (format == "mp4") {
            QVERIFY(WinixPreview::Settings::instance()->setOptions({WinixPreview::VideoPreviewMode::FrameSequence}));
            const auto ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
            if (ffmpeg.isEmpty()) { QSKIP("FFmpeg fixture generator is unavailable"); }
            QProcess generator;
            generator.start(ffmpeg, {"-v", "error", "-nostdin", "-f", "lavfi", "-i",
                "color=c=red:s=320x180:d=12", "-c:v", "mpeg4", path});
            QVERIFY(generator.waitForFinished(15000));
            QCOMPARE(generator.exitCode(), 0);
        } else {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            const QByteArray line = format == "md" ? QByteArray("## Section\n\nScrolling preview text.\n\n") : QByteArray("one,two,three\n");
            file.write(line.repeated(1000));
        }
        WinixPreview::PreviewWidget widget;
        widget.resize(420, 800);
        auto session = widget.findChild<WinixPreview::Session *>();
        QVERIFY(session);
        QSignalSpy ready(session, &WinixPreview::Session::ready);
        QSignalSpy replies(session, &WinixPreview::Session::reply);
        QSignalSpy failed(session, &WinixPreview::Session::failed);
        widget.show();
        widget.setUrl(QUrl::fromLocalFile(path));
        QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 15000);
        const auto metadata = ready.last().first().toJsonObject();
        QTRY_VERIFY_WITH_TIMEOUT(!replies.isEmpty(), 15000);
        auto pages = widget.findChild<WinixPreview::PageView *>();
        auto text = widget.findChild<QPlainTextEdit *>(QStringLiteral("previewText"));
        QVERIFY(pages);
        QVERIFY(text);
        const bool isText = metadata.value("kind") == "text";
        const bool isMarkdown = metadata.value("formattedTextVersion").toInt() == WinixPreview::Markdown::ModelVersion;
        auto markdown = widget.findChild<WinixPreview::MarkdownView *>();
        QVERIFY(isText == (format == "csv"));
        QCOMPARE(isMarkdown, format == "md");
        auto viewport = isText ? text->viewport() : isMarkdown ? markdown->viewport() : pages->viewport();
        auto scroll = isText ? text->verticalScrollBar() : isMarkdown ? markdown->verticalScrollBar() : pages->verticalScrollBar();
        QTRY_VERIFY(scroll->maximum() > 0);
        const int previous = scroll->value();
        const QPointF position(100, 100);
        QWheelEvent event(position, viewport->mapToGlobal(position.toPoint()), {}, QPoint(0, -120),
            Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QElapsedTimer elapsed;
        elapsed.start();
        QApplication::sendEvent(viewport, &event);
        const int pixels = (scroll->value() - previous) * (isText ? text->fontMetrics().lineSpacing() : 1);
        qInfo() << format << "one wheel notch:" << pixels << "logical pixels; event ms:" << elapsed.elapsed();
        QVERIFY(pixels >= widget.fontMetrics().lineSpacing());
        controlWheel(viewport, position.toPoint(), 120);
        QCOMPARE(pages->zoom(), format == "pdf" ? WinixPreview::PageView::ZoomStep : 1.0);
        if (isMarkdown) {
            QCOMPARE(markdown->zoom(), WinixPreview::PageView::ZoomStep);
            scroll->setValue(scroll->maximum());
            QCOMPARE(scroll->value(), scroll->maximum());
            QCOMPARE(replies.size(), 1);
            QCOMPARE(replies.first().first().toJsonObject().value("op").toString(), QStringLiteral("markdown-document"));
        } else if (!isText) {
            scroll->setValue(scroll->maximum());
            const int lastPage = metadata.value("pageCount").toInt() - 1;
            const auto lastRendered = [&] {
                for (const auto &reply : replies) {
                    if (reply.first().toJsonObject().value("page").toInt(-1) == lastPage) { return true; }
                }
                return false;
            };
            QTRY_VERIFY_WITH_TIMEOUT(lastRendered(), 15000);
            // Let neighbor prefetch settle and reject a decode/repaint loop.
            QTest::qWait(250);
            const auto count = replies.size();
            QTest::qWait(150);
            QVERIFY(replies.size() <= count + 1);
        }
        QCOMPARE(failed.size(), 0);
    }
    void rotatedImageKeepsNativeResolution()
    {
        QTemporaryDir directory;
        const auto path = directory.filePath(QStringLiteral("rotated.jpg"));
        QImage source(80, 40, QImage::Format_RGB32);
        source.fill(Qt::red);
        QVERIFY(source.save(path));
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        auto jpeg = file.readAll();
        file.close();
        // EXIF orientation 6: rotate the 80 x 40 encoded pixels clockwise.
        jpeg.insert(2, QByteArray::fromHex("ffe1002245786966000049492a0008000000010012010300010000000600000000000000"));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(file.write(jpeg), jpeg.size());
        file.close();
        WinixPreview::Session session;
        QSignalSpy ready(&session, &WinixPreview::Session::ready);
        QSignalSpy replies(&session, &WinixPreview::Session::reply);
        session.open(QUrl::fromLocalFile(path));
        QVERIFY(ready.wait(10000));
        const auto metadata = ready.first().first().toJsonObject();
        QCOMPARE(metadata.value("pageWidth").toInt(), 40);
        QCOMPARE(metadata.value("pageHeight").toInt(), 80);
        session.request({{"op", "render"}, {"page", 0}, {"width", 500}});
        QVERIFY(replies.wait(10000));
        const auto rendered = replies.first().first().toJsonObject();
        QCOMPARE(rendered.value("width").toInt(), 40);
        QCOMPARE(rendered.value("height").toInt(), 80);
    }
    void rasterResolutionAndNativeSize()
    {
        WinixPreview::PageView view;
        view.resize(500, 700);
        QSignalSpy requests(&view, &WinixPreview::PageView::renderRequested);
        view.show();
        view.setDocument(1, 1);
        QTRY_VERIFY(!requests.isEmpty());
        const int initialWidth = requests.last().at(1).toInt();
        const qreal dpr = view.devicePixelRatioF();
        // The raster must cover the physical pixels, including fractional DPI.
        QVERIFY(initialWidth >= (view.maximumViewportSize().width() - view.verticalScrollBar()->sizeHint().width() - 36) * dpr);
        QImage pixels(initialWidth, initialWidth, QImage::Format_RGBA8888);
        pixels.fill(Qt::red);
        view.supply(0, initialWidth, pixels);
        requests.clear();
        view.setZoom(2);
        QTRY_VERIFY(!requests.isEmpty());
        QVERIFY(requests.last().at(1).toInt() > initialWidth * 1.9);

        requests.clear();
        view.setZoom(1);
        view.setDocument(1, 0.5, 80);
        QTRY_VERIFY(!requests.isEmpty());
        const int nativeWidth = requests.last().at(1).toInt();
        QVERIFY(qAbs(nativeWidth - 80) <= 2);
        QImage native(80, 40, QImage::Format_RGBA8888);
        native.fill(Qt::red);
        view.supply(0, nativeWidth, native);
        QTest::qWait(20);
        const auto shot = view.viewport()->grab().toImage();
        int redPixels = 0;
        const int row = shot.height() / 2;
        for (int x = 0; x < shot.width(); ++x) {
            if (shot.pixelColor(x, row) == QColor(Qt::red)) {
                ++redPixels;
            }
        }
        QVERIFY2(qAbs(redPixels - 80) <= 3, qPrintable(QString::number(redPixels)));
    }
    void singleImageFitsViewportAsItWidens()
    {
        QTemporaryDir directory;
        const auto path = directory.filePath(QStringLiteral("portrait.png"));
        QImage source(1200, 1800, QImage::Format_RGB32);
        source.fill(Qt::red);
        QVERIFY(source.save(path));

        WinixPreview::PreviewWidget widget;
        widget.resize(300, 520);
        widget.show();
        auto pages = widget.findChild<WinixPreview::PageView *>();
        QVERIFY(pages);
        const auto paintedHeight = [pages] {
            const auto shot = pages->viewport()->grab().toImage();
            int height = 0;
            for (int y = 0; y < shot.height(); ++y) {
                if (shot.pixelColor(shot.width() / 2, y) == QColor(Qt::red)) {
                    ++height;
                }
            }
            return height;
        };
        const auto fillsHeight = [pages, &paintedHeight] {
            const double dpr = pages->devicePixelRatioF();
            const int availableHeight = qRound((pages->viewport()->height() - 36) * dpr);
            return qAbs(paintedHeight() - availableHeight) <= qCeil(3 * dpr);
        };
        widget.setUrl(QUrl::fromLocalFile(path));
        QTRY_VERIFY_WITH_TIMEOUT(paintedHeight() > 0, 10000);
        QVERIFY(!fillsHeight());
        QCOMPARE(pages->verticalScrollBar()->maximum(), 0);

        widget.resize(700, 520);
        QTRY_VERIFY(fillsHeight());
        QCOMPARE(pages->verticalScrollBar()->maximum(), 0);
        const int fittedHeight = paintedHeight();

        widget.resize(950, 520);
        QCOMPARE(pages->verticalScrollBar()->maximum(), 0);
        QCOMPARE(pages->horizontalScrollBar()->maximum(), 0);
        QCOMPARE(paintedHeight(), fittedHeight);

        auto zoomIn = widget.findChild<QAction *>(QStringLiteral("zoomIn"));
        auto fit = widget.findChild<QAction *>(QStringLiteral("resetZoom"));
        QVERIFY(zoomIn && fit);
        controlWheel(pages->viewport(), pages->viewport()->rect().center(), 120);
        QTRY_VERIFY(pages->verticalScrollBar()->maximum() > 0);
        const int wheelRange = pages->verticalScrollBar()->maximum();
        zoomIn->trigger();
        QTRY_VERIFY(pages->verticalScrollBar()->maximum() > wheelRange);
        fit->trigger();
        QTRY_VERIFY(fillsHeight());
        QCOMPARE(pages->verticalScrollBar()->maximum(), 0);

        widget.resize(950, 380);
        QTRY_VERIFY(fillsHeight());
        QCOMPARE(pages->verticalScrollBar()->maximum(), 0);
        QVERIFY(paintedHeight() < fittedHeight);
    }
    void zoomNearScrollThresholdRemainsResponsive()
    {
        WinixPreview::PageView view;
        view.resize(480, 704);
        QSignalSpy requests(&view, &WinixPreview::PageView::renderRequested);
        connect(&view, &WinixPreview::PageView::renderRequested, &view, [&](int page, int width) {
            QImage image(width, qRound(width * 1402.0 / 1122), QImage::Format_RGBA8888);
            image.fill(Qt::red);
            QTimer::singleShot(0, &view, [&, page, width, image] { view.supply(page, width, image); });
        });
        view.show();
        view.setDocument(1, 1402.0 / 1122, 1122);
        QTRY_VERIFY(!requests.isEmpty());
        view.setZoom(1.2);
        bool responsive = false;
        QTimer::singleShot(100, &view, [&] { responsive = true; });
        QTRY_VERIFY_WITH_TIMEOUT(responsive, 2000);
        QVERIFY(requests.size() < 10);
    }
    void newSelectionStartsAtFit()
    {
        QTemporaryDir directory;
        const auto first = directory.filePath(QStringLiteral("first.png"));
        const auto second = directory.filePath(QStringLiteral("second.png"));
        const auto pdf = directory.filePath(QStringLiteral("document.pdf"));
        QImage image(800, 1200, QImage::Format_RGB32);
        image.fill(Qt::red);
        QVERIFY(image.save(first));
        image.fill(Qt::blue);
        QVERIFY(image.save(second));
        {
            QPdfWriter writer(pdf);
            writer.setResolution(72);
            QPainter painter(&writer);
            painter.drawText(40, 60, QStringLiteral("Default zoom"));
        }

        WinixPreview::PreviewWidget widget;
        widget.resize(620, 460);
        auto pages = widget.findChild<WinixPreview::PageView *>();
        QVERIFY(pages);
        QSignalSpy ready(&widget, &WinixPreview::PreviewWidget::previewReady);
        widget.show();
        // Returning to a previously selected file should also open it at Fit.
        for (const auto &path : {first, second, pdf, first}) {
            ready.clear();
            widget.setUrl(QUrl::fromLocalFile(path));
            QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
            QCOMPARE(ready.last().first().toJsonObject().value("name").toString(), QFileInfo(path).fileName());
            QCOMPARE(pages->zoom(), 1.0);
            QCOMPARE(pages->verticalScrollBar()->value(), 0);
            QCOMPARE(pages->horizontalScrollBar()->maximum(), 0);
            if (path != pdf) {
                QCOMPARE(pages->verticalScrollBar()->maximum(), 0);
            }
            controlWheel(pages->viewport(), pages->viewport()->rect().center(), 120);
            QCOMPARE(pages->zoom(), WinixPreview::PageView::ZoomStep);
        }
        // A refresh of the current file is still the same selection.
        ready.clear();
        widget.setUrl(QUrl::fromLocalFile(first));
        QTRY_VERIFY_WITH_TIMEOUT(!ready.isEmpty(), 10000);
        QCOMPARE(pages->zoom(), WinixPreview::PageView::ZoomStep);
    }
    void lastSelectionWins()
    {
        QTemporaryDir directory;
        for (const auto &name : {QStringLiteral("old.txt"), QStringLiteral("new.jsx")}) {
            QFile file(directory.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(name.toUtf8());
        }
        WinixPreview::Session session;
        QSignalSpy ready(&session, &WinixPreview::Session::ready);
        QSignalSpy failed(&session, &WinixPreview::Session::failed);
        session.open(QUrl::fromLocalFile(directory.filePath(QStringLiteral("old.txt"))));
        session.open(QUrl::fromLocalFile(directory.filePath(QStringLiteral("new.jsx"))));
        QVERIFY(ready.wait(10000));
        QCOMPARE(failed.count(), 0);
        QCOMPARE(ready.count(), 1);
        QCOMPARE(ready.first().first().toJsonObject().value("name").toString(), QStringLiteral("new.jsx"));
    }
    void textScrollingAndVisibility()
    {
        QTemporaryDir directory;
        QFile file(directory.filePath(QStringLiteral("example.jsx")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("export function Preview() { return <h1>مرحبا بالعالم</h1>; }\n");
        file.write(QByteArray(200000, 'x'));
        file.write("\nLAST-BLOCK");
        file.close();
        WinixPreview::PreviewWidget widget;
        widget.resize(700, 800);
        widget.show();
        QSignalSpy failed(&widget, &WinixPreview::PreviewWidget::previewFailed);
        widget.setUrl(QUrl::fromLocalFile(file.fileName()));
        auto text = widget.findChild<QPlainTextEdit *>(QStringLiteral("previewText"));
        QVERIFY(text);
        QTRY_VERIFY_WITH_TIMEOUT(text->toPlainText().contains(QStringLiteral("مرحبا بالعالم")), 10000);
        const auto originalSize = text->font().pointSizeF();
        auto zoomIn = widget.findChild<QAction *>(QStringLiteral("zoomIn"));
        auto zoomReset = widget.findChild<QAction *>(QStringLiteral("resetZoom"));
        QVERIFY(zoomIn);
        QVERIFY(zoomReset);
        zoomIn->trigger();
        QVERIFY(text->font().pointSizeF() > originalSize);
        zoomReset->trigger();
        QCOMPARE(text->font().pointSizeF(), originalSize);
        const auto snapshot = qEnvironmentVariable("WINIXPREVIEW_TEST_SNAPSHOT");
        if (!snapshot.isEmpty()) {
            QVERIFY(widget.grab().save(snapshot));
        }
        auto next = widget.findChild<QAction *>(QStringLiteral("nextChunk"));
        QVERIFY(next);
        next->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(text->toPlainText().contains(QStringLiteral("LAST-BLOCK")), 10000);
        widget.hide();
        widget.show();
        QTRY_VERIFY_WITH_TIMEOUT(text->toPlainText().contains(QStringLiteral("مرحبا بالعالم")), 10000);
        QCOMPARE(failed.count(), 0);
        zoomIn->trigger();
        QVERIFY(text->font().pointSizeF() > originalSize);
        const auto secondPath = directory.filePath(QStringLiteral("second.txt"));
        QVERIFY(QFile::copy(file.fileName(), secondPath));
        widget.setUrl(QUrl::fromLocalFile(secondPath));
        QTRY_VERIFY_WITH_TIMEOUT(text->toPlainText().contains(QStringLiteral("مرحبا بالعالم")), 10000);
        QCOMPARE(text->font().pointSizeF(), originalSize);
        widget.clear();
        QVERIFY(text->toPlainText().isEmpty());
    }
    void markdownFollowsPalette_data()
    {
        QTest::addColumn<QSize>("size");
        QTest::newRow("wide") << QSize(840, 960);
        QTest::newRow("pane") << QSize(380, 720);
    }
    void markdownFollowsPalette()
    {
        QFETCH(QSize, size);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QFile file(directory.filePath(QStringLiteral("theme.md")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QStringLiteral("# Winix Preview\n\n"
            "## Selectable Markdown\n\n"
            "Readable **bold text**, *emphasis*, ~~strike~~, `inline code` and a [preview link](https://example.com).\n\n"
            "مرحبا بالعالم — معاينة نصية واضحة في الثيم الداكن والفاتح.\n\n"
            "- First item\n- Second item with **emphasis**\n  - Nested item\n\n"
            "3. Third item\n4. Fourth item\n\n"
            "> A quotation keeps the document's formatting.\n\n"
            "```cpp\nint count = 42;\nreturn count;\n```\n\n"
            "| Feature | Status |\n| --- | --- |\n| Text | Selectable |\n| Background | Theme colors |\n\n"
            "---\n\n![Image description](file:///nonexistent/preview.png)\n\nEnd of the visual sample.\n").toUtf8());
        file.write(QByteArray("\nAdditional paragraph for scrolling.\n").repeated(40));
        file.close();
        WinixPreview::PreviewWidget widget;
        widget.resize(size);
        auto view = widget.findChild<WinixPreview::MarkdownView *>();
        auto pages = widget.findChild<WinixPreview::PageView *>();
        auto session = widget.findChild<WinixPreview::Session *>();
        QVERIFY(view && pages && session);
        QSignalSpy ready(&widget, &WinixPreview::PreviewWidget::previewReady);
        QSignalSpy failed(&widget, &WinixPreview::PreviewWidget::previewFailed);
        QSignalSpy replies(session, &WinixPreview::Session::reply);
        const auto palette = [&](bool dark) {
            auto colors = widget.palette();
            const QColor background(dark ? "#202328" : "#f2f3f5");
            const QColor text(dark ? "#eceff4" : "#202328");
            for (auto role : {QPalette::Window, QPalette::Base, QPalette::Button}) { colors.setColor(role, background); }
            for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) { colors.setColor(role, text); }
            colors.setColor(QPalette::Link, QColor(dark ? "#70baff" : "#005bb5"));
            return colors;
        };
        widget.setPalette(palette(true));
        widget.show();
        widget.setUrl(QUrl::fromLocalFile(file.fileName()));
        QTRY_VERIFY_WITH_TIMEOUT(view->hasDocument(), 10000);
        QVERIFY(view->isVisible());
        QVERIFY(!pages->isVisible());
        QVERIFY(view->isReadOnly());
        QVERIFY(view->textInteractionFlags().testFlag(Qt::TextSelectableByMouse));
        QVERIFY(view->textInteractionFlags().testFlag(Qt::TextSelectableByKeyboard));
        QVERIFY(!view->textInteractionFlags().testFlag(Qt::LinksAccessibleByMouse));
        const auto content = view->toPlainText();
        QVERIFY(content.contains(QStringLiteral("مرحبا بالعالم")));
        QVERIFY(content.contains(QStringLiteral("Image description")));
        QVERIFY(!content.contains(QStringLiteral("**bold text**")));
        QVERIFY(!content.contains(QStringLiteral("# Winix Preview")));
        QVERIFY(!content.contains(QStringLiteral("```")));
        QVERIFY(!content.contains(QStringLiteral("file:///")));
        QVERIFY(view->document()->find(QStringLiteral("bold text")).charFormat().fontWeight() >= QFont::Bold);
        QVERIFY(view->document()->find(QStringLiteral("emphasis")).charFormat().fontItalic());
        QVERIFY(view->document()->find(QStringLiteral("strike")).charFormat().fontStrikeOut());
        QVERIFY(view->document()->find(QStringLiteral("Winix Preview")).blockFormat().headingLevel() == 1);
        QVERIFY(view->document()->find(QStringLiteral("First item")).block().textList());
        for (const auto &format : view->document()->allFormats()) {
            QVERIFY(!format.isImageFormat());
            QVERIFY(!format.toCharFormat().isAnchor());
        }
        // Exercise native text selection and copy, rather than a raster overlay.
        struct ClipboardRestore {
            QClipboard *clipboard = QApplication::clipboard();
            std::unique_ptr<QMimeData> saved = std::make_unique<QMimeData>();
            ClipboardRestore()
            {
                if (const auto current = clipboard->mimeData()) {
                    for (const auto &format : current->formats()) { saved->setData(format, current->data(format)); }
                }
            }
            ~ClipboardRestore() { clipboard->setMimeData(saved.release()); }
        } clipboardRestore;
        auto cursor = view->document()->find(QStringLiteral("bold text"));
        cursor.setPosition(cursor.selectionStart());
        view->setTextCursor(cursor);
        view->setFocus();
        for (int i = 0; i < 9; ++i) { QTest::keyClick(view, Qt::Key_Right, Qt::ShiftModifier); }
        QCOMPARE(view->textCursor().selectedText(), QStringLiteral("bold text"));
        QTest::keyClick(view, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("bold text"));
        const auto output = qEnvironmentVariable("WINIXPREVIEW_MARKDOWN_TEXT_SNAPSHOT_DIR");
        for (const auto &theme : {QStringLiteral("dark"), QStringLiteral("light"), QStringLiteral("dark-again")}) {
            widget.setPalette(palette(theme != QStringLiteral("light")));
            QCOMPARE(view->toPlainText(), content);
            QCOMPARE(view->textCursor().selectedText(), QStringLiteral("bold text"));
            QCOMPARE(view->document()->find(QStringLiteral("Readable")).charFormat().foreground().color(), widget.palette().windowText().color());
            QCOMPARE(view->document()->find(QStringLiteral("preview link")).charFormat().foreground().color(), widget.palette().link().color());
            QTextTable *table = nullptr;
            for (auto frame : view->document()->rootFrame()->childFrames()) {
                if (auto candidate = qobject_cast<QTextTable *>(frame)) { table = candidate; break; }
            }
            QVERIFY(table);
            QCOMPARE(table->format().borderStyle(), QTextFrameFormat::BorderStyle_Solid);
            const auto header = table->cellAt(0, 0).format().toTableCellFormat();
            QVERIFY(header.topBorder() > 0);
            QVERIFY(header.background().style() != Qt::NoBrush);
            QVERIFY(header.background().color() != widget.palette().window().color());
            QVERIFY(header.background().color() != QColor(Qt::white));
            const auto backgroundAtRight = [&] {
                const auto shot = view->viewport()->grab().toImage();
                return shot.pixelColor(shot.width() - 3, shot.height() - 3);
            };
            QTRY_COMPARE(backgroundAtRight(), widget.palette().window().color());
            QTRY_COMPARE(view->horizontalScrollBar()->maximum(), 0);
            if (!output.isEmpty()) {
                QVERIFY(QDir().mkpath(output));
                QVERIFY(widget.grab().save(QDir(output).filePath(QString::fromLatin1(QTest::currentDataTag()) + '-' + theme + ".png")));
            }
        }
        view->changeZoom(1.2);
        QCOMPARE(view->zoom(), 1.2);
        QCOMPARE(view->textCursor().selectedText(), QStringLiteral("bold text"));
        view->verticalScrollBar()->setValue(80);
        const int scroll = view->verticalScrollBar()->value();
        widget.setPalette(palette(false));
        QCOMPARE(view->verticalScrollBar()->value(), scroll);
        view->resetZoom();
        QCOMPARE(view->zoom(), 1.0);
        int documents = 0, renders = 0;
        for (const auto &reply : replies) {
            const auto op = reply.first().toJsonObject().value("op").toString();
            documents += op == "markdown-document";
            renders += op == "render";
        }
        QCOMPARE(documents, 1);
        QCOMPARE(renders, 0);
        QCOMPARE(ready.size(), 1);
        QCOMPARE(failed.size(), 0);
    }
    void markdownRejectsInvalidModel()
    {
        WinixPreview::PreviewWidget widget;
        widget.show();
        auto session = widget.findChild<WinixPreview::Session *>();
        QSignalSpy failed(&widget, &WinixPreview::PreviewWidget::previewFailed);
        Q_EMIT session->ready({{"backend", "markdown"}, {"kind", "pages"}, {"formattedTextVersion", 1}, {"sourceAvailable", true}});
        Q_EMIT session->reply({{"op", "markdown-document"}, {"format", "markdown-model"}, {"modelVersion", 1}},
            R"({"version":1,"elements":[{"type":"html","html":"<img src='file:///etc/passwd'>"}]})");
        QCOMPARE(failed.size(), 1);
        QVERIFY(!widget.findChild<WinixPreview::MarkdownView *>()->hasDocument());
        Q_EMIT session->ready({{"backend", "markdown"}, {"kind", "pages"}, {"formattedTextVersion", 1}, {"sourceAvailable", true}});
        Q_EMIT session->reply({{"op", "markdown-document"}, {"format", "markdown-model"}, {"modelVersion", 1}},
            R"({"version":1,"elements":[{"type":"block","runs":[["<img src='file:///etc/passwd'><b>literal text</b>",0]],"heading":0,"quote":0,"align":0,"list":0,"style":0,"indent":0,"start":1,"marker":0,"code":false,"rule":false}]})");
        auto view = widget.findChild<WinixPreview::MarkdownView *>();
        QVERIFY(view->hasDocument());
        QCOMPARE(view->toPlainText(), QStringLiteral("<img src='file:///etc/passwd'><b>literal text</b>"));
        for (const auto &format : view->document()->allFormats()) { QVERIFY(!format.isImageFormat()); }
    }
    void markdownSourceKeepsItsChunk()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QFile file(directory.filePath(QStringLiteral("source.md")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.write(QByteArray("Paragraph in the first block.\n\n").repeated(5000)) > 128 * 1024);
        QVERIFY(file.write("LAST-SOURCE-BLOCK\n") > 0);
        file.close();

        WinixPreview::PreviewWidget widget;
        auto source = widget.findChild<QAction *>(QStringLiteral("previewSource"));
        auto next = widget.findChild<QAction *>(QStringLiteral("nextChunk"));
        auto text = widget.findChild<QPlainTextEdit *>(QStringLiteral("previewText"));
        auto session = widget.findChild<WinixPreview::Session *>();
        QVERIFY(source && next && text && session);
        QSignalSpy ready(&widget, &WinixPreview::PreviewWidget::previewReady);
        QSignalSpy failed(&widget, &WinixPreview::PreviewWidget::previewFailed);
        QSignalSpy replies(session, &WinixPreview::Session::reply);
        widget.show();
        widget.setUrl(QUrl::fromLocalFile(file.fileName()));
        QTRY_COMPARE_WITH_TIMEOUT(ready.size(), 1, 10000);

        source->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(next->isEnabled(), 10000);
        QVERIFY(!text->toPlainText().contains(QStringLiteral("LAST-SOURCE-BLOCK")));
        next->trigger();
        source->trigger();
        source->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(text->toPlainText().contains(QStringLiteral("LAST-SOURCE-BLOCK")), 10000);
        QVERIFY(text->isVisible());
        QVERIFY(!next->isEnabled());

        auto formatted = widget.findChild<WinixPreview::MarkdownView *>();
        QTRY_VERIFY_WITH_TIMEOUT(formatted->hasDocument(), 10000);
        const auto previousReplyCount = replies.size();
        source->trigger();
        QVERIFY(formatted->isVisible());
        QTest::qWait(100);
        QCOMPARE(replies.size(), previousReplyCount);
        source->trigger();
        QVERIFY(text->isVisible());
        QVERIFY(text->toPlainText().contains(QStringLiteral("LAST-SOURCE-BLOCK")));
        QCOMPARE(failed.size(), 0);
    }
};
QTEST_MAIN(WidgetTest)
#include "widget_test.moc"
