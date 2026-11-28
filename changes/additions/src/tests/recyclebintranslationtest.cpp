// SPDX-License-Identifier: GPL-2.0-or-later
#include "trash/recyclebintranslations.h"
#include "winixexplorermainwindow.h"
#include "winixexplorerviewcontainer.h"
#include "winixexplorerurlnavigator.h"
#include "winixexplorerplacesmodelsingleton.h"
#include "winixexplorer_generalsettings.h"
#include "settings/winixexplorersettingsdialog.h"
#include "settings/trash/trashsettingspage.h"
#include "plugins/contextmenuhost.h"

#include <KFilePlacesModel>
#include <KLocalizedString>
#include <KIO/DeleteOrTrashJob>
#include <KIO/AskUserActionInterface>
#include <KPageWidgetItem>
#include <KCModule>
#include <KUrlNavigator>
#include <QAbstractButton>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QPointer>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QTimer>
#include <QTest>
#include <QtEndian>
#include <algorithm>
#include <clocale>

static QList<QByteArray> originalLocaleEnvironment;

class RecycleBinTranslationTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void localeEnvironmentIsUnchanged()
    {
        const QList<QByteArray> current{qgetenv("LANG"), qgetenv("LC_ALL"), qgetenv("LC_MESSAGES"), qgetenv("LANGUAGE")};
        QCOMPARE(current, originalLocaleEnvironment);
        if (qgetenv("LC_ALL").startsWith("C")) {
            QVERIFY(QByteArray(std::setlocale(LC_NUMERIC, nullptr)).startsWith("C"));
            QVERIFY(QByteArray(std::setlocale(LC_TIME, nullptr)).startsWith("C"));
        }
    }
    void catalog_data()
    {
        QTest::addColumn<bool>("bigEndian");
        QTest::newRow("little-endian") << false;
        QTest::newRow("big-endian") << true;
    }
    void catalog()
    {
        QFETCH(bool, bigEndian);
        const QList<QByteArray> keys{"", QByteArrayLiteral("@info\4Trash item\0Trash items"), "Ordinary"};
        const QList<QByteArray> values{"Content-Type: text/plain; charset=UTF-8\n", QByteArrayLiteral("Wastebin item\0wastebin items"), "Untouched"};
        QByteArray input(28 + keys.size() * 16, '\0');
        const auto put = [&input, bigEndian](qsizetype offset, quint32 value) {
            auto *target = reinterpret_cast<uchar *>(input.data()) + offset;
            if (bigEndian) { qToBigEndian(value, target); } else { qToLittleEndian(value, target); }
        };
        put(0, 0x950412de); put(8, keys.size()); put(12, 28); put(16, 28 + keys.size() * 8);
        for (qsizetype i = 0; i < keys.size(); ++i) {
            for (bool translation : {false, true}) {
                const auto &text = translation ? values.at(i) : keys.at(i);
                const auto entry = 28 + (translation ? keys.size() * 8 : 0) + i * 8;
                put(entry, text.size()); put(entry + 4, input.size()); input += text; input += '\0';
            }
        }
        const auto output = WinixExplorer::RecycleBin::rewriteCatalog(input);
        QVERIFY(!output.isEmpty());
        QVERIFY(output.contains(keys.at(1))); // Context and plural message IDs are unchanged.
        QVERIFY(output.contains(QByteArrayLiteral("Recycle Bin item\0Recycle Bin items")));
        QVERIFY(output.contains(values.at(0))); QVERIFY(output.contains(values.at(2)));
        QVERIFY(!output.contains("Wastebin")); QVERIFY(!output.contains("wastebin"));
        QVERIFY(WinixExplorer::RecycleBin::rewriteCatalog(input.first(15)).isEmpty());
        input[0] = '\0'; QVERIFY(WinixExplorer::RecycleBin::rewriteCatalog(input).isEmpty());
    }
    void nativeTranslations()
    {
        QCOMPARE(i18ndc("kio6", "@action:button", "Empty Trash"), QStringLiteral("Empty Recycle Bin"));
        QCOMPARE(i18nd("kconfigwidgets6", "&Move to Trash"), QStringLiteral("&Move to Recycle Bin"));
        QCOMPARE(i18ndc("kio6", "KFile System Bookmarks", "Trash"), QStringLiteral("Recycle Bin"));
        const auto confirmation = i18ndcp("kio6", "@info", "Do you really want to move this %1 item to the Trash?",
                                         "Do you really want to move these %1 items to the Trash?", 2);
        QVERIFY(confirmation.contains(QStringLiteral("Recycle Bin")));
        // Substitution happens after catalog lookup: user file names remain literal.
        const auto literal = i18ndc("kio6", "@info", "Do you really want to move this item to the Trash?<nl/><filename>%1</filename>",
                                    QStringLiteral("Wastebin-notes.txt"));
        QVERIFY(literal.contains(QStringLiteral("Wastebin-notes.txt")));
        QVERIFY(literal.contains(QStringLiteral("Recycle Bin")));
    }
    void hostLabels()
    {
        GeneralSettings::setEditableUrl(false);
        GeneralSettings::setShowFullPath(false);
        WinixExplorerMainWindow window;
        window.show();
        window.openDirectories({QUrl(QStringLiteral("trash:/"))}, false);
        auto *container = window.activeViewContainer();
        QTRY_COMPARE(container->caption(), QStringLiteral("Recycle Bin"));
        auto *navigator = container->urlNavigator();
        QTRY_VERIFY(([navigator] {
            const auto buttons = navigator->findChildren<QAbstractButton *>();
            return std::any_of(buttons.cbegin(), buttons.cend(),
                               [](const auto *button) { return button->text().remove(QLatin1Char('&')) == QStringLiteral("Recycle Bin"); });
        })());
        const auto buttons = window.findChildren<QPushButton *>();
        QVERIFY(std::any_of(buttons.cbegin(), buttons.cend(), [](const auto *button) { return button->text() == QStringLiteral("Empty Recycle Bin"); }));
        WinixExplorerSettingsDialog settings(QUrl(QStringLiteral("trash:/")), &window, window.actionCollection());
        if (settings.trashSettings) {
            QCOMPARE(settings.trashSettings->name(), QStringLiteral("Recycle Bin"));
        }
        const auto output = qEnvironmentVariable("WINIX_RECYCLE_BIN_SHOTS");
        if (!output.isEmpty()) { QVERIFY(QDir().mkpath(output)); QVERIFY(window.grab().save(output + QStringLiteral("/explorer.png"))); }
    }
    void placesLabels()
    {
        auto *places = WinixExplorerPlacesModelSingleton::instance().placesModel();
        const auto bin = places->closestItem(QUrl(QStringLiteral("trash:/")));
        QVERIFY(bin.isValid());
        QCOMPARE(places->url(bin), QUrl(QStringLiteral("trash:/")));
        QCOMPARE(places->text(bin), QStringLiteral("Recycle Bin"));
        QCOMPARE(bin.data(Qt::DisplayRole).toString(), QStringLiteral("Recycle Bin"));
        QCOMPARE(bin.data(WinixExplorerPlacesModel::OriginalLabelRole).toString(), QStringLiteral("Recycle Bin"));

        // Naming is a presentation policy, not a rewrite of stored bookmarks
        // or of user labels that happen to contain the old wording.
        QCOMPARE(places->bookmarkForIndex(bin).text(), QStringLiteral("Trash"));
        QTemporaryDir directory;
        const auto ordinary = QUrl::fromLocalFile(directory.path());
        places->addPlace(QStringLiteral("Trash notes"), ordinary);
        const auto notes = places->closestItem(ordinary);
        QCOMPARE(places->url(notes), ordinary);
        QCOMPARE(places->text(notes), QStringLiteral("Trash notes"));
        places->removePlace(notes);
    }
    void menuLabels_data()
    {
        QTest::addColumn<QByteArray>("surface");
        QTest::addColumn<QByteArray>("key");
        QTest::addColumn<QString>("label");
        for (const auto &surface : {"A2", "A3", "A4", "A5", "A6", "A7", "A8", "A9", "A9.file", "A10", "A10.folder"}) {
            QTest::newRow(surface) << QByteArray(surface) << QByteArray("movetotrash") << QStringLiteral("Move to Recycle Bin");
        }
        QTest::newRow("A11") << QByteArray("A11") << QByteArray("empty trash") << QStringLiteral("Empty Recycle Bin");
        QTest::newRow("C4-empty") << QByteArray("C4") << QByteArray("empty trash") << QStringLiteral("Empty Recycle Bin");
        QTest::newRow("C4-configure") << QByteArray("C4") << QByteArray("configure trash") << QStringLiteral("Configure Recycle Bin…");
        QTest::newRow("C6") << QByteArray("C6") << QByteArray("trash") << QStringLiteral("Move to Recycle Bin");
    }
    void menuLabels()
    {
        if (!qApp->property(WinixExplorer::ContextMenu::instanceProperty).value<quintptr>()) { QSKIP("Optional Context Menu plugin is absent"); }
        QFETCH(QByteArray, surface); QFETCH(QByteArray, key); QFETCH(QString, label);
        QMenu menu;
        WinixExplorer::ContextMenu::mark(menu, surface.constData());
        auto *action = menu.addAction(QStringLiteral("Original native label"));
        action->setObjectName(QString::fromLatin1(key));
        WinixExplorer::ContextMenu::mark(action, key.constData());
        QSignalSpy triggered(action, &QAction::triggered);
        menu.popup(QPoint(40, 40));
        QTRY_COMPARE(action->text().remove(QLatin1Char('&')), label);
        QVERIFY(menu.actions().contains(action));
        action->trigger(); QCOMPARE(triggered.size(), 1);
        menu.hide();
        QTRY_COMPARE(action->text(), QStringLiteral("Original native label"));
    }
    void defaultsBeforeDiscoveryAreSafe()
    {
        TrashSettingsPage page(nullptr);
        page.restoreDefaults();
        page.applySettings(); // No initialized form means no settings write.
        QTRY_VERIFY(page.findChild<QDoubleSpinBox *>());
        QCOMPARE(page.findChild<QDoubleSpinBox *>()->value(), 10.0);
    }
    void settingsModuleFollowsPageLifetime()
    {
        for (int iteration = 0; iteration < 3; ++iteration) {
            auto *settings = new WinixExplorerSettingsDialog(QUrl(QStringLiteral("trash:/")), nullptr);
            QVERIFY(settings->trashSettings);
            auto *page = settings->trashSettings->widget();
            QPointer<KCModule> module = page->findChild<KCModule *>();
            QVERIFY(module);
            delete settings;
            QVERIFY(module.isNull());
            QTest::qWait(50);
        }
    }
    void nativeConfirmation()
    {
        QTemporaryDir files;
        const QString name = QStringLiteral("Wastebin-notes.txt");
        QFile file(files.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly)); file.write("keep this file"); file.close();
        QString message;
        QTimer cancel;
        connect(&cancel, &QTimer::timeout, this, [&] {
            for (auto *widget : QApplication::topLevelWidgets()) {
                auto *dialog = qobject_cast<QDialog *>(widget);
                if (!dialog || !dialog->isVisible()) { continue; }
                message = dialog->windowTitle();
                for (const auto *label : dialog->findChildren<QLabel *>()) { message += QLatin1Char('\n') + label->text(); }
                for (const auto *button : dialog->findChildren<QAbstractButton *>()) { message += QLatin1Char('\n') + button->text(); }
                const auto output = qEnvironmentVariable("WINIX_RECYCLE_BIN_SHOTS");
                if (!output.isEmpty()) { dialog->grab().save(output + QStringLiteral("/confirmation.png")); }
                dialog->reject();
            }
        });
        auto *job = new KIO::DeleteOrTrashJob({QUrl::fromLocalFile(file.fileName())}, KIO::AskUserActionInterface::Trash,
                                            KIO::AskUserActionInterface::ForceConfirmation, nullptr);
        QSignalSpy finished(job, &KJob::result);
        cancel.start(20);
        job->start();
        QTRY_VERIFY_WITH_TIMEOUT(!finished.isEmpty(), 10000);
        cancel.stop();
        QVERIFY(QFile::exists(file.fileName()));
        QVERIFY(message.contains(QStringLiteral("Recycle Bin")));
        QVERIFY(message.contains(name));
        message.remove(name);
        QVERIFY(!message.contains(QStringLiteral("Wastebin"), Qt::CaseInsensitive));
    }
    void arabicRemainsLocalized()
    {
        KLocalizedString::setLanguages({QStringLiteral("ar")});
        QCOMPARE(i18ndc("kio6", "@action:button", "Empty Trash"), QString::fromUtf8("أفرِغ المهملات"));
    }
};

int main(int argc, char **argv)
{
    originalLocaleEnvironment = {qgetenv("LANG"), qgetenv("LC_ALL"), qgetenv("LC_MESSAGES"), qgetenv("LANGUAGE")};
    QTemporaryDir profile;
    qputenv("XDG_CONFIG_HOME", profile.filePath(QStringLiteral("config")).toUtf8());
    qputenv("XDG_DATA_HOME", profile.filePath(QStringLiteral("data")).toUtf8());
    qputenv("XDG_STATE_HOME", profile.filePath(QStringLiteral("state")).toUtf8());
    qputenv("XDG_CACHE_HOME", profile.filePath(QStringLiteral("cache")).toUtf8());
    WinixExplorer::RecycleBin::initializeTranslations();
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("winixexplorer"));
    KLocalizedString::setApplicationDomain("winixexplorer");
    WinixExplorer::ContextMenu::install(app, false);
    RecycleBinTranslationTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "recyclebintranslationtest.moc"
