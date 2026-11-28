// SPDX-License-Identifier: GPL-2.0-or-later
#include "settings/thispc/thispcsettingspage.h"
#include "settings/winixexplorersettingsdialog.h"
#include "views/thispclocation.h"
#include "winixexplorer_generalsettings.h"
#include "winixexplorerplacesmodelsingleton.h"
#include "winixexplorerurlnavigator.h"
#include "winixexplorerurlnavigatorscontroller.h"
#include "winixexplorermainwindow.h"
#include "winixexplorerviewcontainer.h"

#include <KActionCollection>
#include <KLocalizedString>
#include <KPageWidgetModel>
#include <KUrlNavigator>

#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QLayout>
#include <QProcess>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTabBar>
#include <QTabWidget>

class ThisPcBreadcrumbSettingsTest : public QObject
{
    Q_OBJECT

    static QList<QAbstractButton *> segments(WinixExplorerUrlNavigator &navigator)
    {
        QList<QAbstractButton *> result;
        auto *layout = navigator.fileNavigator()->layout();
        for (int i = 0; i < layout->count(); ++i) {
            auto *button = qobject_cast<QAbstractButton *>(layout->itemAt(i)->widget());
            if (button && button->inherits("KDEPrivate::KUrlNavigatorButton")) {
                result.append(button);
            }
        }
        return result;
    }

    static QCheckBox *thisPcOption(QWidget &page) { return page.findChild<QCheckBox *>(QStringLiteral("showThisPcInBreadcrumb")); }
    static QCheckBox *rootOption(QWidget &page) { return page.findChild<QCheckBox *>(QStringLiteral("showRootInBreadcrumb")); }

    static void apply(bool thisPc, bool root)
    {
        ThisPcSettingsPage page;
        thisPcOption(page)->setChecked(thisPc);
        rootOption(page)->setChecked(root);
        page.applySettings();
        WinixExplorerUrlNavigatorsController::slotReadSettings();
    }

    static void capture(QWidget &widget, const QString &name)
    {
        const QString folder = qEnvironmentVariable("WINIX_BREADCRUMB_SHOTS");
        if (!folder.isEmpty()) {
            QTest::qWait(60);
            QVERIFY(QDir().mkpath(folder));
            QVERIFY(widget.grab().save(folder + QLatin1Char('/') + name + QStringLiteral(".png")));
        }
    }

private Q_SLOTS:
    void init()
    {
        GeneralSettings::self()->setDefaults();
        GeneralSettings::setEditableUrl(false);
        GeneralSettings::setModifiedStartupSettings(false);
        GeneralSettings::self()->save();
    }

    void independentOptions_data()
    {
        QTest::addColumn<bool>("thisPc");
        QTest::addColumn<bool>("root");
        QTest::addColumn<bool>("rtl");
        for (bool rtl : {false, true}) {
            for (bool pc : {false, true}) {
                for (bool root : {false, true}) {
                    QTest::newRow(qPrintable(QStringLiteral("pc-%1-root-%2-%3").arg(pc).arg(root).arg(rtl ? "rtl" : "ltr"))) << pc << root << rtl;
                }
            }
        }
    }

    void independentOptions()
    {
        QFETCH(bool, thisPc);
        QFETCH(bool, root);
        QFETCH(bool, rtl);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QUrl folder = QUrl::fromLocalFile(directory.path());
        WinixExplorerUrlNavigator navigator;
        navigator.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        navigator.setLocationUrl(folder);
        navigator.resize(1000, 42);
        navigator.show();
        QVERIFY(QTest::qWaitForWindowExposed(&navigator));
        auto *pc = navigator.findChild<QPushButton *>(QStringLiteral("thisPcLocationButton"));
        QVERIFY(pc);
        QVERIFY(!segments(navigator).isEmpty());
        QVERIFY(segments(navigator).first()->isVisible());
        const int historySize = navigator.fileNavigator()->historySize();
        const int historyIndex = navigator.fileNavigator()->historyIndex();
        apply(thisPc, root);
        QTRY_COMPARE(pc->isVisible(), thisPc && bool(ThisPc::plugin()));
        QTRY_COMPARE(segments(navigator).first()->isVisible(), root);
        QVERIFY(segments(navigator).last()->isVisible());
        QCOMPARE(navigator.locationUrl(), folder);
        QCOMPARE(navigator.fileNavigator()->historySize(), historySize);
        QCOMPARE(navigator.fileNavigator()->historyIndex(), historyIndex);
        capture(navigator, QString::fromLatin1(QTest::currentDataTag()));

        navigator.resize(180, 42);
        QTRY_VERIFY(segments(navigator).last()->isVisible());
        if (!root) {
            QTRY_VERIFY(segments(navigator).first()->isHidden());
        }
        navigator.resize(1000, 42);
        QTRY_COMPARE(segments(navigator).first()->isVisible(), root);

        navigator.setUrlEditable(true);
        QTRY_VERIFY(pc->isHidden());
        QCOMPARE(QDir::cleanPath(QUrl::fromUserInput(navigator.lineEdit()->text()).toLocalFile()), directory.path());
        navigator.setUrlEditable(false);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCoreApplication::processEvents();
        QTRY_COMPARE(segments(navigator).first()->isVisible(), root);

        navigator.setLocationUrl(QUrl::fromLocalFile(QStringLiteral("/")));
        QTRY_COMPARE(segments(navigator).size(), 1);
        QTRY_VERIFY(segments(navigator).first()->isVisible());
        QCOMPARE(segments(navigator).first()->property("plainText").toString(), QStringLiteral("/"));
        capture(navigator, QString::fromLatin1(QTest::currentDataTag()) + QStringLiteral("-root"));

        if (ThisPc::plugin()) {
            navigator.setLocationUrl(ThisPc::url());
            QTRY_VERIFY(pc->isVisible());
            QVERIFY(navigator.fileNavigator()->isHidden());
            capture(navigator, QString::fromLatin1(QTest::currentDataTag()) + QStringLiteral("-thispc"));
            navigator.setUrlEditable(true);
            QVERIFY(pc->isHidden());
            QCOMPARE(navigator.lineEdit()->text(), ThisPc::url().toString());
            navigator.setUrlEditable(false);
            QTRY_VERIFY(pc->isVisible());
        }
        navigator.setLocationUrl(folder);
        QTRY_COMPARE(segments(navigator).first()->isVisible(), root);
        QTRY_COMPARE(pc->isVisible(), thisPc && bool(ThisPc::plugin()));

        apply(!thisPc, !root);
        QTRY_COMPARE(segments(navigator).first()->isVisible(), !root);
        QTRY_COMPARE(pc->isVisible(), !thisPc && bool(ThisPc::plugin()));
    }

    void preservesEditorAndInactiveNavigators()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        WinixExplorerUrlNavigator first;
        WinixExplorerUrlNavigator second;
        for (auto *navigator : {&first, &second}) {
            navigator->setLocationUrl(QUrl::fromLocalFile(directory.path()));
            navigator->resize(1000, 42);
            navigator->show();
            QVERIFY(QTest::qWaitForWindowExposed(navigator));
            navigator->setUrlEditable(true);
            navigator->lineEdit()->setText(QStringLiteral("/tmp/unsubmitted path/with spaces"));
            navigator->lineEdit()->setSelection(6, 8);
        }
        second.setActive(false);
        const auto firstState = first.visualState();
        const auto secondState = second.visualState();
        apply(false, false);
        for (auto *navigator : {&first, &second}) {
            const auto &before = navigator == &first ? firstState : secondState;
            const auto after = navigator->visualState();
            QVERIFY(after->isUrlEditable);
            QCOMPARE(after->text, before->text);
            QCOMPARE(after->cursorPosition, before->cursorPosition);
            QCOMPARE(after->selectionStart, before->selectionStart);
            QCOMPARE(after->selectionLength, before->selectionLength);
            navigator->setUrlEditable(false);
            QTRY_VERIFY(segments(*navigator).first()->isHidden());
        }
        // Applying display preferences must not activate an inactive split.
        second.setActive(false);
        apply(true, true);
        QVERIFY(!second.fileNavigator()->isActive());
        QTRY_VERIFY(segments(first).first()->isVisible());
        QTRY_VERIFY(segments(second).first()->isVisible());
    }

    void compactPlacesAndRemoteRoots()
    {
        WinixExplorerUrlNavigator navigator;
        navigator.resize(1200, 42);
        navigator.setLocationUrl(QUrl::fromLocalFile(QDir::homePath()));
        navigator.fileNavigator()->setShowFullPath(false);
        navigator.show();
        QVERIFY(QTest::qWaitForWindowExposed(&navigator));
        auto *places = WinixExplorerPlacesModelSingleton::instance().placesModel();
        QTRY_VERIFY(places->url(places->closestItem(navigator.locationUrl())).path() == QDir::homePath());
        apply(false, false);
        QTRY_COMPARE(segments(navigator).size(), 1);
        QVERIFY(segments(navigator).first()->isVisible());
        navigator.fileNavigator()->setShowFullPath(true);
        QTRY_VERIFY(segments(navigator).first()->isHidden());
        navigator.setLocationUrl(QUrl(QStringLiteral("smb://server/share/folder")));
        QTRY_VERIFY(!segments(navigator).isEmpty());
        QTRY_VERIFY(segments(navigator).first()->isVisible());
    }

    void settingsDialogAndPersistence()
    {
        WinixExplorerSettingsDialog dialog(QUrl::fromLocalFile(QDir::homePath()));
        auto *page = dialog.findChild<ThisPcSettingsPage *>();
        QVERIFY(page);
        auto *model = qobject_cast<KPageWidgetModel *>(dialog.findChild<KPageWidget *>()->model());
        QVERIFY(model);
        KPageWidgetItem *frame = nullptr;
        int count = 0;
        for (int i = 0; i < model->rowCount(); ++i) {
            auto *item = model->item(model->index(i, 0));
            if (item->name() == QStringLiteral("Winix")) {
                frame = item;
                ++count;
            }
        }
        QCOMPARE(count, 1);
        QVERIFY(frame);
        auto *tabs = frame->widget()->findChild<QTabWidget *>(QStringLiteral("winixSettingsTabs"));
        QVERIFY(tabs);
        QCOMPARE(tabs->tabPosition(), QTabWidget::North);
        QVERIFY(tabs->documentMode());
        QVERIFY(tabs->tabBar()->expanding());
        QCOMPARE(model->item(model->index(model->rowCount() - 1, 0)), frame);
        QCOMPARE(tabs->tabText(0), QStringLiteral("General"));
        const int thisPcIndex = tabs->indexOf(page);
        QVERIFY(thisPcIndex >= 1);
        QCOMPARE(tabs->tabText(thisPcIndex), QStringLiteral("This PC"));
        QVERIFY(tabs->tabIcon(thisPcIndex).isNull());
        QCOMPARE(tabs->tabText(tabs->count() - 1), QStringLiteral("Winix Copy"));
        for (int i = 0; i < model->rowCount(); ++i) {
            const auto name = model->item(model->index(i, 0))->name();
            QVERIFY(!QStringList({QStringLiteral("This PC"), QStringLiteral("Winix Preview"),
                                  QStringLiteral("Experience"), QStringLiteral("Winix Copy")}).contains(name));
        }
        QVERIFY(!frame->icon().isNull());
        QCOMPARE(page->findChildren<QCheckBox *>().size(), 2);
        QVERIFY(thisPcOption(*page)->isChecked());
        QVERIFY(rootOption(*page)->isChecked());
        QVERIFY(thisPcOption(*page)->isEnabled() && rootOption(*page)->isEnabled());
        dialog.setCurrentPage(frame);
        dialog.resize(850, 560);
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        capture(dialog, QStringLiteral("settings-defaults"));
        for (int i = 0; i < tabs->count(); ++i) {
            QTest::mouseClick(tabs->tabBar(), Qt::LeftButton, Qt::NoModifier, tabs->tabBar()->tabRect(i).center());
            QCOMPARE(tabs->currentIndex(), i);
            QVERIFY(tabs->currentWidget()->isVisible());
            capture(dialog, QStringLiteral("settings-tab-%1").arg(i));
        }
        tabs->setCurrentWidget(page);
        thisPcOption(*page)->setChecked(false);
        rootOption(*page)->setChecked(false);
        QVERIFY(dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Apply)->isEnabled());
        QVERIFY(GeneralSettings::showThisPcInBreadcrumb());
        QVERIFY(GeneralSettings::showRootInBreadcrumb());
        dialog.reject();
        ThisPcSettingsPage reopened;
        QVERIFY(thisPcOption(reopened)->isChecked());
        QVERIFY(rootOption(reopened)->isChecked());
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        QTest::mouseClick(dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Apply), Qt::LeftButton);
        QVERIFY(!GeneralSettings::showThisPcInBreadcrumb());
        QVERIFY(!GeneralSettings::showRootInBreadcrumb());
        QVERIFY(!dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Apply)->isEnabled());

        QProcess reader;
        reader.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--check-persisted")});
        QVERIFY(reader.waitForFinished(30000));
        QCOMPARE(reader.exitStatus(), QProcess::NormalExit);
        QCOMPARE(reader.exitCode(), 0);

        if (dialog.trashSettings) {
            dialog.setCurrentPage(dialog.trashSettings);
            QTRY_VERIFY(dialog.trashSettings->widget()->isVisible());
            QTest::qWait(100);
        }
        QTest::mouseClick(dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::RestoreDefaults), Qt::LeftButton);
        QVERIFY(thisPcOption(*page)->isChecked());
        QVERIFY(rootOption(*page)->isChecked());
        QVERIFY(!GeneralSettings::showThisPcInBreadcrumb());
        QVERIFY(!GeneralSettings::showRootInBreadcrumb());
        QVERIFY(dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Apply)->isEnabled());
        QTest::mouseClick(dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok), Qt::LeftButton);
        QVERIFY(GeneralSettings::showThisPcInBreadcrumb());
        QVERIFY(GeneralSettings::showRootInBreadcrumb());
    }

    void windowSettingsApply()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        WinixExplorerMainWindow window;
        window.openDirectories({QUrl::fromLocalFile(directory.path())}, false);
        window.resize(1100, 750);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *navigator = window.activeViewContainer()->urlNavigator();
        navigator->setUrlEditable(false);
        auto *preferences = window.actionCollection()->action(QStringLiteral("options_configure"));
        QVERIFY(preferences);
        preferences->trigger();
        auto *dialog = window.findChild<WinixExplorerSettingsDialog *>();
        QVERIFY(dialog);
        auto *page = dialog->findChild<ThisPcSettingsPage *>();
        QVERIFY(page);
        thisPcOption(*page)->setChecked(false);
        rootOption(*page)->setChecked(false);
        dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Apply)->click();
        QTRY_VERIFY(segments(*navigator).first()->isHidden());
        QTRY_VERIFY(navigator->findChild<QPushButton *>(QStringLiteral("thisPcLocationButton"))->isHidden());
        QCOMPARE(window.activeViewContainer()->url(), QUrl::fromLocalFile(directory.path()));
        dialog->hide();
        capture(window, QStringLiteral("window-both-hidden"));
        if (ThisPc::plugin()) {
            window.activeViewContainer()->setUrl(ThisPc::url());
            QTRY_COMPARE(window.activeViewContainer()->url(), ThisPc::url());
            QTRY_VERIFY(navigator->findChild<QPushButton *>(QStringLiteral("thisPcLocationButton"))->isVisible());
            capture(window, QStringLiteral("window-current-thispc"));
        }
        dialog->reject();
    }
};

int main(int argc, char **argv)
{
    QTemporaryDir profile(QStringLiteral("/tmp/winix-breadcrumb-test-XXXXXX"));
    if (qEnvironmentVariable("WINIX_BREADCRUMB_TEST_PROFILE") != QLatin1String("1")) {
        if (!profile.isValid()) {
            qFatal("Cannot create an isolated test profile.");
        }
        for (const auto &name : {QByteArray("CONFIG"), QByteArray("DATA"), QByteArray("CACHE"), QByteArray("STATE")}) {
            const QByteArray path = QFile::encodeName(profile.path()) + '/' + name.toLower();
            QDir().mkpath(QFile::decodeName(path));
            const QByteArray variable = "XDG_" + name + "_HOME";
            qputenv(variable.constData(), path);
        }
        qputenv("WINIX_BREADCRUMB_TEST_PROFILE", "1");
        qputenv("WINIXCOPY_PREFIX", QFile::encodeName(profile.path() + QStringLiteral("/missing-copy")));
        qputenv("WINIXEXPLORER_DESKTOP_CONFIG_HOME", qgetenv("XDG_CONFIG_HOME"));
        qputenv("WINIXEXPLORER_DESKTOP_DATA_HOME", qgetenv("XDG_DATA_HOME"));
    }
    QDir().mkpath(QString::fromLocal8Bit(qgetenv("XDG_DATA_HOME")) + QStringLiteral("/Trash/files"));
    QDir().mkpath(QString::fromLocal8Bit(qgetenv("XDG_DATA_HOME")) + QStringLiteral("/Trash/info"));
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("winixexplorer"));
    KLocalizedString::setApplicationDomain("winixexplorer");
    if (app.arguments().contains(QStringLiteral("--check-persisted"))) {
        return GeneralSettings::showThisPcInBreadcrumb() || GeneralSettings::showRootInBreadcrumb() ? 1 : 0;
    }
    ThisPcBreadcrumbSettingsTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "thispcbreadcrumbsettingstest.moc"
