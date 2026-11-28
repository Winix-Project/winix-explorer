// SPDX-License-Identifier: GPL-2.0-or-later
#include "settings/thispc/thispcsettingspage.h"
#include "settings/winixexplorersettingsdialog.h"
#include "views/thispclocation.h"
#include "winixexplorer_generalsettings.h"
#include "winixexplorermainwindow.h"
#include "winixexplorerplacesmodelsingleton.h"
#include "winixexplorerrecenttabsmenu.h"
#include "winixexplorertabwidget.h"
#include "winixexplorertabpage.h"
#include "winixexplorerurlnavigator.h"
#include "winixexplorerviewcontainer.h"

#include <KIconButton>
#include <KIconDialog>
#include <KDesktopFile>
#include <KLocalizedString>
#include <KPageWidgetModel>
#include <KUrlNavigator>
#include <QApplication>
#include <QDialogButtonBox>
#include <QFile>
#include <QImage>
#include <QLineEdit>
#include <QMenu>
#include <QProcess>
#include <QPushButton>
#include <QSignalSpy>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QTabBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

using namespace WinixExplorer::ThisPcAppearance;

class ThisPcAppearanceTest : public QObject
{
    Q_OBJECT

    static QLineEdit *nameField(ThisPcSettingsPage &page) { return page.findChild<QLineEdit *>(QStringLiteral("thisPcName")); }
    static KIconButton *iconButton(ThisPcSettingsPage &page) { return page.findChild<KIconButton *>(QStringLiteral("thisPcIcon")); }
    static void chooseIcon(ThisPcSettingsPage &page, const QString &source)
    {
        // The native chooser publishes its selected theme name/file through this signal.
        QVERIFY(QMetaObject::invokeMethod(iconButton(page), "iconChanged", Q_ARG(QString, source)));
    }
    static QImage pixels(const QIcon &icon) { return icon.pixmap(32, 32).toImage().convertToFormat(QImage::Format_ARGB32); }
    static void capture(QWidget &widget, const QString &file)
    {
        const auto output = qEnvironmentVariable("WINIX_THISPC_APPEARANCE_SHOTS");
        if (!output.isEmpty()) {
            QTest::qWait(80);
            QVERIFY(QDir().mkpath(output));
            QVERIFY(widget.grab().save(output + QLatin1Char('/') + file + QStringLiteral(".png")));
        }
    }

private Q_SLOTS:
    void init()
    {
        config().deleteEntry("Name", KConfig::Notify);
        config().deleteEntry("Icon", KConfig::Notify);
        QVERIFY(config().sync());
        ThisPc::Appearance::instance()->refresh();
        GeneralSettings::setEditableUrl(false);
        GeneralSettings::self()->save();
    }

    void draftsPersistenceAndDefaults()
    {
        const auto original = pixels(ThisPc::icon());
        {
            ThisPcSettingsPage cancelled;
            nameField(cancelled)->setText(QStringLiteral("Unsaved name"));
            chooseIcon(cancelled, QStringLiteral("folder"));
            QCOMPARE(ThisPc::name(), defaultName());
            QCOMPARE(pixels(ThisPc::icon()), original);
        }
        QTemporaryDir files;
        QVERIFY(files.isValid());
        const auto input = files.filePath(QStringLiteral("custom.png"));
        QImage image(48, 48, QImage::Format_ARGB32);
        image.fill(QColor(23, 146, 201));
        QVERIFY(image.save(input));
        ThisPcSettingsPage page;
        QSignalSpy dirty(&page, &SettingsPageBase::changed);
        nameField(page)->setText(QStringLiteral("  حاسوبي & <Personal>  "));
        chooseIcon(page, input);
        const auto saved = iconButton(page)->icon();
        QVERIFY(saved != input);
        QVERIFY(QFile::exists(saved));
        QVERIFY(QFile::remove(input));
        QVERIFY(dirty.count() >= 2);
        page.applySettings();
        QCOMPARE(ThisPc::name(), QStringLiteral("حاسوبي & <Personal>"));
        QCOMPARE(iconSource(), saved);
        QCOMPARE(pixels(ThisPc::icon()), pixels(QIcon(saved)));
        ThisPcSettingsPage reopened;
        QCOMPARE(nameField(reopened)->text(), ThisPc::name());
        QCOMPARE(iconButton(reopened)->icon(), saved);

        QProcess restart;
        restart.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--read-appearance"), ThisPc::name(), saved});
        QVERIFY(restart.waitForFinished(30000));
        QCOMPARE(restart.exitStatus(), QProcess::NormalExit);
        QCOMPARE(restart.exitCode(), 0);

        auto *reset = reopened.findChild<QPushButton *>(QStringLiteral("restoreThisPcAppearance"));
        QVERIFY(reset);
        reset->click();
        QCOMPARE(nameField(reopened)->text(), defaultName());
        QCOMPARE(iconButton(reopened)->icon(), defaultIconSource());
        QCOMPARE(ThisPc::name(), QStringLiteral("حاسوبي & <Personal>"));
        reopened.applySettings();
        QCOMPARE(ThisPc::name(), defaultName());
        QCOMPARE(pixels(ThisPc::icon()), original);
        QVERIFY(!config().hasKey("Name"));
        QVERIFY(!config().hasKey("Icon"));

        nameField(page)->setText(QStringLiteral("Another name"));
        chooseIcon(page, QStringLiteral("folder"));
        page.applySettings();
        ThisPcSettingsPage globalDefaults;
        globalDefaults.restoreDefaults();
        QCOMPARE(ThisPc::name(), QStringLiteral("Another name"));
        QCOMPARE(nameField(globalDefaults)->text(), defaultName());
        globalDefaults.applySettings();
        QCOMPARE(ThisPc::name(), defaultName());
        nameField(globalDefaults)->setText(QStringLiteral("   "));
        globalDefaults.applySettings();
        QCOMPARE(nameField(globalDefaults)->text(), defaultName());
    }

    void nativeChooserCancel()
    {
        ThisPcSettingsPage page;
        page.show();
        QVERIFY(QTest::qWaitForWindowExposed(&page));
        bool found = false;
        QTimer::singleShot(400, &page, [&] {
            auto *chooser = page.findChild<KIconDialog *>();
            if (chooser) {
                found = true;
                capture(*chooser, QStringLiteral("icon-chooser"));
                chooser->reject();
            }
        });
        iconButton(page)->click();
        QTRY_VERIFY(found);
        QCOMPARE(iconSource(), defaultIconSource());
        QCOMPARE(iconButton(page)->icon(), defaultIconSource());
    }

    void desktopShortcuts()
    {
        const QString directory = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
        const QString profile = QFileInfo(qEnvironmentVariable("XDG_CONFIG_HOME")).absolutePath();
        QVERIFY(directory.startsWith(profile + QLatin1Char('/')));
        QVERIFY(QDir().mkpath(directory));
        const auto cleanup = qScopeGuard([directory] { QDir(directory).removeRecursively(); });
        const auto write = [&directory](const QString &name, const QByteArray &content) {
            QFile file(directory + QLatin1Char('/') + name);
            if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size()) return false;
            return file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner | QFile::ReadGroup | QFile::ReadOther);
        };
        const auto read = [](const QString &path) {
            QFile file(path);
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        };
        const QByteArray fields("Name=Old name\nName[ar]=الاسم القديم\nName[de]=Alter Name\nIcon=computer\nIcon[ar]=old-icon\nComment=Keep this comment\n");
        const QByteArray actions("\n[Desktop Action Other]\nName=Other action\nIcon=folder\nExec=true\n");
        const QStringList targets{QStringLiteral("renamed-desktop-computer.desktop"), QStringLiteral("ordinary-link.desktop"),
                                  QStringLiteral("explicit-explorer.desktop"), QStringLiteral("launcher-wrapper.desktop")};
        QVERIFY(write(targets.at(0), "[Desktop Entry]\nType=Application\n" + fields
                      + "Exec=/usr/bin/python3 \"/a path/winix-desktop\" --open-this-pc\nTerminal=false\n" + actions));
        QVERIFY(write(targets.at(1), "[Desktop Entry]\nType=Link\nURL=thispc:/\n" + fields + actions));
        QVERIFY(write(targets.at(2), "[Desktop Entry]\nType=Application\nExec=winixexplorer --new-window thispc:/\n" + fields));
        QVERIFY(write(targets.at(3), "[Desktop Entry]\nType=Application\nExec=/bin/sh \"/a path/run-winixexplorer.sh\" thispc:/\n" + fields));
        const QByteArray unrelated("[Desktop Entry]\nType=Application\nName=This PC\nExec=winixexplorer %U\nIcon=unchanged\n");
        QVERIFY(write(QStringLiteral("app.desktop"), unrelated));
        const QByteArray collision("[Desktop Entry]\nType=Application\nName=This PC\nExec=systemsettings --open-this-pc\nIcon=unchanged\n");
        QVERIFY(write(QStringLiteral("org.winix.Desktop.ThisPC.desktop"), collision));
        QVERIFY(QFile::link(directory + QLatin1Char('/') + targets.at(1), directory + QStringLiteral("/symlink.desktop")));
        const auto names = QDir(directory).entryList(QDir::Files);
        const auto initial = read(directory + QLatin1Char('/') + targets.first());
        {
            ThisPcSettingsPage draft;
            nameField(draft)->setText(QStringLiteral("Draft desktop name"));
            chooseIcon(draft, QStringLiteral("folder"));
        }
        QCOMPARE(read(directory + QLatin1Char('/') + targets.first()), initial);

        QTemporaryDir images;
        const auto input = images.filePath(QStringLiteral("blue icon.png"));
        QImage image(64, 64, QImage::Format_ARGB32);
        image.fill(QColor(28, 91, 223));
        QVERIFY(image.save(input));
        ThisPcSettingsPage page;
        const QString name = QStringLiteral("حاسوبي & <Desktop> \\ custom");
        nameField(page)->setText(name);
        chooseIcon(page, input);
        page.applySettings();
        const auto savedIcon = iconSource();
        QVERIFY(QFile::remove(input));
        QCOMPARE(QDir(directory).entryList(QDir::Files), names);
        for (const auto &target : targets) {
            const auto path = directory + QLatin1Char('/') + target;
            KDesktopFile desktop(path);
            desktop.setLocale(QStringLiteral("ar"));
            desktop.reparseConfiguration();
            QCOMPARE(desktop.readName(), name);
            QCOMPARE(desktop.readIcon(), savedIcon);
            QVERIFY(QFileInfo(path).isExecutable());
            const auto content = read(path);
            QVERIFY(!content.contains("Name[ar]="));
            QVERIFY(!content.contains("Icon[ar]="));
            QVERIFY(content.contains("Comment=Keep this comment"));
            if (target == targets.at(0) || target == targets.at(1)) QVERIFY(content.contains(actions));
        }
        QCOMPARE(read(directory + QStringLiteral("/app.desktop")), unrelated);
        QCOMPARE(read(directory + QStringLiteral("/org.winix.Desktop.ThisPC.desktop")), collision);
        QVERIFY(QFileInfo(directory + QStringLiteral("/symlink.desktop")).isSymLink());
        const auto applied = read(directory + QLatin1Char('/') + targets.first());
        page.applySettings();
        QCOMPARE(read(directory + QLatin1Char('/') + targets.first()), applied);
        QProcess restart;
        restart.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--read-appearance"), name, savedIcon});
        QVERIFY(restart.waitForFinished(30000));
        QCOMPARE(restart.exitCode(), 0);
        QCOMPARE(read(directory + QLatin1Char('/') + targets.first()), applied);

        page.findChild<QPushButton *>(QStringLiteral("restoreThisPcAppearance"))->click();
        QCOMPARE(read(directory + QLatin1Char('/') + targets.first()), applied);
        page.applySettings();
        KDesktopFile reset(directory + QLatin1Char('/') + targets.first());
        QCOMPARE(reset.readName(), defaultName());
        QVERIFY(QFileInfo(reset.readIcon()).isAbsolute());
        QCOMPARE(read(reset.readIcon()), read(defaultIconSource()));

        QDir(directory).removeRecursively();
        QVERIFY(QDir().mkpath(directory));
        nameField(page)->setText(QStringLiteral("No desktop shortcut"));
        chooseIcon(page, QStringLiteral("folder"));
        page.applySettings();
        QVERIFY(QDir(directory).entryList(QDir::Files).isEmpty());
        QDir(directory).removeRecursively();
        nameField(page)->setText(QStringLiteral("No desktop directory"));
        page.applySettings();
        QVERIFY(!QDir(directory).exists());
    }

    void liveInterface_data()
    {
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("rtl");
        QTest::newRow("ltr") << QStringLiteral("My workstation & <Files>") << false;
        QTest::newRow("rtl") << QStringLiteral("حاسوبي الشخصي ومجلداتي") << true;
    }

    void liveInterface()
    {
        QFETCH(QString, name);
        QFETCH(bool, rtl);
        if (!ThisPc::plugin()) {
            QSKIP("Dashboard integration requires the optional This PC plugin.");
        }
        QApplication::setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        WinixExplorerMainWindow first;
        first.openDirectories({ThisPc::url()}, false);
        WinixExplorerMainWindow second;
        second.openDirectories({ThisPc::url()}, false);
        auto *firstTabs = first.findChild<WinixExplorerTabWidget *>();
        QVERIFY(firstTabs);
        firstTabs->openNewTab(ThisPc::url(), QUrl(), WinixExplorerTabWidget::NewTabPosition::AtEnd);
        QVERIFY(firstTabs->count() >= 2);
        firstTabs->currentTabPage()->setSplitViewEnabled(true, WithoutAnimation, ThisPc::url());
        first.resize(1180, 780);
        second.resize(1050, 720);
        first.show();
        second.show();
        QVERIFY(QTest::qWaitForWindowExposed(&first));
        QVERIFY(QTest::qWaitForWindowExposed(&second));

        QTemporaryDir directory;
        WinixExplorerUrlNavigator editor;
        editor.setLocationUrl(QUrl::fromLocalFile(directory.path()));
        editor.setUrlEditable(true);
        editor.lineEdit()->setText(QStringLiteral("/an/unsubmitted/address"));
        const auto history = editor.fileNavigator()->historySize();
        WinixExplorerUrlNavigator pcEditor;
        pcEditor.setLocationUrl(ThisPc::url());
        pcEditor.setUrlEditable(true);
        pcEditor.lineEdit()->setText(QStringLiteral("thispc:/unsubmitted"));
        pcEditor.lineEdit()->setSelection(3, 6);
        auto *places = WinixExplorerPlacesModelSingleton::instance().placesModel();
        QModelIndex place;
        for (int row = 0; row < places->rowCount(); ++row) {
            if (places->url(places->index(row, 0)) == ThisPc::url()) {
                place = places->index(row, 0);
            }
        }
        QVERIFY(place.isValid());
        QSignalSpy modelChanged(places, &QAbstractItemModel::dataChanged);
        QMenu historyMenu;
        auto *historyEntry = WinixExplorerMainWindow::urlNavigatorHistoryAction(ThisPc::url(), 2, &historyMenu);
        WinixExplorerRecentTabsMenu recent(nullptr);
        recent.rememberClosedTab(ThisPc::url(), QByteArray("saved-tab-state"));
        WinixExplorerSettingsDialog dialog(ThisPc::url(), &first);
        auto *page = dialog.findChild<ThisPcSettingsPage *>();
        QVERIFY(page);
        auto *suiteTabs = dialog.findChild<QTabWidget *>(QStringLiteral("winixSettingsTabs"));
        QVERIFY(suiteTabs);
        auto *pages = qobject_cast<KPageWidgetModel *>(dialog.findChild<KPageWidget *>()->model());
        QVERIFY(pages);
        for (int i = 0; i < pages->rowCount(); ++i) {
            auto *item = pages->item(pages->index(i, 0));
            if (item->name() == QLatin1String("Winix")) dialog.setCurrentPage(item);
        }
        suiteTabs->setCurrentWidget(page);
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        // A new profile writes its initial Places bookmarks asynchronously.
        // Finish that native startup reload before testing an appearance change.
        QTest::qWait(1200);
        // Let each native editor finish its initial layout before entering a draft.
        editor.lineEdit()->setText(QStringLiteral("/an/unsubmitted/address"));
        pcEditor.lineEdit()->setText(QStringLiteral("thispc:/unsubmitted"));
        pcEditor.lineEdit()->setSelection(3, 6);
        nameField(*page)->setText(name);
        chooseIcon(*page, QStringLiteral("folder"));
        QCOMPARE(ThisPc::name(), defaultName());
        QCOMPARE(editor.lineEdit()->text(), QStringLiteral("/an/unsubmitted/address"));
        dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Apply)->click();
        QTRY_COMPARE(ThisPc::name(), name);
        QTRY_VERIFY(!modelChanged.isEmpty());
        QCOMPARE(place.data(Qt::DisplayRole).toString(), name);
        QCOMPARE(place.data(Qt::ToolTipRole).toString(), name);
        QCOMPARE(place.data(KFilePlacesModel::IconNameRole).toString(), QStringLiteral("folder"));
        const auto expectedIcon = pixels(QIcon::fromTheme(QStringLiteral("folder")));
        QCOMPARE(pixels(qvariant_cast<QIcon>(place.data(Qt::DecorationRole))), expectedIcon);
        QCOMPARE(pixels(qvariant_cast<QIcon>(place.data(WinixExplorer::SidebarIconRole))), expectedIcon);
        const QString menuName = QString(name).replace(QLatin1Char('&'), QStringLiteral("&&"));
        QCOMPARE(suiteTabs->tabText(suiteTabs->indexOf(page)), menuName);
        QVERIFY(suiteTabs->tabIcon(suiteTabs->indexOf(page)).isNull());
        QCOMPARE(historyEntry->text(), menuName);
        QCOMPARE(historyEntry->data().toInt(), 2);
        QCOMPARE(pixels(historyEntry->icon()), expectedIcon);
        QCOMPARE(recent.menu()->actions().at(2)->text(), menuName);
        QCOMPARE(pixels(recent.menu()->actions().at(2)->icon()), expectedIcon);
        QCOMPARE(editor.lineEdit()->text(), QStringLiteral("/an/unsubmitted/address"));
        QCOMPARE(editor.fileNavigator()->historySize(), history);
        QCOMPARE(pcEditor.lineEdit()->text(), QStringLiteral("thispc:/unsubmitted"));
        QCOMPARE(pcEditor.lineEdit()->selectionStart(), 3);
        QCOMPARE(pcEditor.lineEdit()->selectedText().size(), 6);
        QVERIFY(editor.isUrlEditable());
        QVERIFY(pcEditor.isUrlEditable());
        for (auto *window : {&first, &second}) {
            QTRY_VERIFY(window->windowTitle().contains(name));
            auto *tabs = window->findChild<WinixExplorerTabWidget *>();
            QVERIFY(tabs);
            for (int i = 0; i < tabs->count(); ++i) {
                if (tabs->tabPageAt(i)->splitViewEnabled()) {
                    QCOMPARE(tabs->tabPageAt(i)->primaryViewContainer()->caption(), name);
                    QCOMPARE(tabs->tabPageAt(i)->secondaryViewContainer()->caption(), name);
                    QVERIFY(tabs->tabText(i).contains(name.left(8)));
                } else {
                    QCOMPARE(tabs->tabText(i), menuName);
                }
                QCOMPARE(pixels(tabs->tabIcon(i)), expectedIcon);
            }
            auto *breadcrumb = window->activeViewContainer()->urlNavigator()->findChild<QPushButton *>(QStringLiteral("thisPcLocationButton"));
            QVERIFY(breadcrumb);
            QCOMPARE(breadcrumb->text(), name);
            QCOMPARE(pixels(breadcrumb->icon()), expectedIcon);
            for (auto *navigator : window->findChildren<WinixExplorerUrlNavigator *>()) {
                auto *button = navigator->findChild<QPushButton *>(QStringLiteral("thisPcLocationButton"));
                QVERIFY(button);
                QCOMPARE(button->text(), name);
                QCOMPARE(pixels(button->icon()), expectedIcon);
            }
            auto *dashboard = window->findChild<QWidget *>(QStringLiteral("thisPcView"));
            QVERIFY(dashboard);
            QTRY_COMPARE(dashboard->accessibleName(), name);
        }
        capture(dialog, QString::fromLatin1(QTest::currentDataTag()) + QStringLiteral("-settings"));
        dialog.reject();
        capture(first, QString::fromLatin1(QTest::currentDataTag()) + QStringLiteral("-window"));
        QCOMPARE(editor.lineEdit()->text(), QStringLiteral("/an/unsubmitted/address"));

        // A separately launched process uses Notify; existing windows update through KConfigWatcher.
        QProcess other;
        other.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--write-appearance"), QStringLiteral("Changed elsewhere"), QStringLiteral("drive-harddisk")});
        QVERIFY(other.waitForFinished(30000));
        QCOMPARE(other.exitCode(), 0);
        QTRY_COMPARE(ThisPc::name(), QStringLiteral("Changed elsewhere"));
        QTRY_COMPARE(place.data(Qt::DisplayRole).toString(), QStringLiteral("Changed elsewhere"));
        QTRY_VERIFY(first.windowTitle().contains(QStringLiteral("Changed elsewhere")));
        QTRY_VERIFY(second.windowTitle().contains(QStringLiteral("Changed elsewhere")));
        QCOMPARE(editor.lineEdit()->text(), QStringLiteral("/an/unsubmitted/address"));
        QCOMPARE(pcEditor.lineEdit()->text(), QStringLiteral("thispc:/unsubmitted"));
        ThisPcSettingsPage reset;
        reset.findChild<QPushButton *>(QStringLiteral("restoreThisPcAppearance"))->click();
        reset.applySettings();
        QTRY_VERIFY(first.windowTitle().contains(defaultName()));
        QTRY_VERIFY(second.windowTitle().contains(defaultName()));
        QCOMPARE(place.data(Qt::DisplayRole).toString(), defaultName());
        QCOMPARE(pixels(qvariant_cast<QIcon>(place.data(Qt::DecorationRole))), pixels(QIcon(defaultIconSource())));
        QApplication::setLayoutDirection(Qt::LeftToRight);
    }
};

int main(int argc, char **argv)
{
    QTemporaryDir profile(QStringLiteral("/tmp/winix-thispc-appearance-XXXXXX"));
    if (!qEnvironmentVariableIsSet("WINIX_THISPC_APPEARANCE_PROFILE")) {
        if (!profile.isValid()) qFatal("Cannot create test profile");
        for (const QByteArray &name : {QByteArray("CONFIG"), QByteArray("DATA"), QByteArray("CACHE"), QByteArray("STATE")}) {
            const QByteArray path = QFile::encodeName(profile.path()) + '/' + name.toLower();
            QDir().mkpath(QFile::decodeName(path));
            const QByteArray variable = "XDG_" + name + "_HOME";
            qputenv(variable.constData(), path);
        }
        qputenv("WINIX_THISPC_APPEARANCE_PROFILE", "1");
        qputenv("WINIXCOPY_PREFIX", QFile::encodeName(profile.path() + QStringLiteral("/no-copy")));
        qputenv("WINIXEXPLORER_DESKTOP_CONFIG_HOME", qgetenv("XDG_CONFIG_HOME"));
        qputenv("WINIXEXPLORER_DESKTOP_DATA_HOME", qgetenv("XDG_DATA_HOME"));
        const QString desktop = profile.filePath(QStringLiteral("Desktop"));
        QDir().mkpath(desktop);
        QFile userDirs(QString::fromLocal8Bit(qgetenv("XDG_CONFIG_HOME")) + QStringLiteral("/user-dirs.dirs"));
        if (!userDirs.open(QIODevice::WriteOnly)) qFatal("Cannot isolate the desktop directory");
        userDirs.write((QStringLiteral("XDG_DESKTOP_DIR=\"") + desktop + QStringLiteral("\"\n")).toUtf8());
    }
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("winixexplorer"));
    KLocalizedString::setApplicationDomain("winixexplorer");
    const auto args = app.arguments();
    if (args.size() == 4 && args.at(1) == QLatin1String("--read-appearance")) {
        ThisPcSettingsPage page;
        return ThisPc::name() == args.at(2) && iconSource() == args.at(3)
            && !ThisPc::icon().pixmap(32, 32).isNull()
            && page.findChild<QLineEdit *>(QStringLiteral("thisPcName"))->text() == args.at(2) ? 0 : 1;
    }
    if (args.size() == 4 && args.at(1) == QLatin1String("--write-appearance")) {
        ThisPcSettingsPage page;
        if (args.at(3) == defaultIconSource()) {
            page.findChild<QPushButton *>(QStringLiteral("restoreThisPcAppearance"))->click();
        } else {
            QMetaObject::invokeMethod(page.findChild<KIconButton *>(QStringLiteral("thisPcIcon")), "iconChanged", Q_ARG(QString, args.at(3)));
        }
        page.findChild<QLineEdit *>(QStringLiteral("thisPcName"))->setText(args.at(2));
        page.applySettings();
        return config().sync() ? 0 : 1;
    }
    ThisPcAppearanceTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "thispcappearancetest.moc"
