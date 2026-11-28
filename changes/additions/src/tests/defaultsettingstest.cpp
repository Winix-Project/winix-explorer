// SPDX-License-Identifier: GPL-2.0-or-later
#include "settings/defaults/defaultsettingspage.h"
#include "settings/winixexplorersettingsdialog.h"
#include <KConfigGroup>
#include <KContextualHelpButton>
#include <KSharedConfig>
#include <QCheckBox>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QProcess>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>

struct TestKey { QList<int> keys; };
using TestKeys = QList<TestKey>;
Q_DECLARE_METATYPE(TestKey)
Q_DECLARE_METATYPE(TestKeys)
QDBusArgument &operator<<(QDBusArgument &a, const TestKey &v)
{
    a.beginStructure(); a.beginArray(QMetaType::fromType<int>());
    for (int i = 0; i < 4; ++i) a << v.keys.value(i);
    a.endArray(); a.endStructure(); return a;
}
const QDBusArgument &operator>>(const QDBusArgument &a, TestKey &v)
{
    a.beginStructure(); a >> v.keys; a.endStructure();
    while (!v.keys.isEmpty() && v.keys.last() == 0) v.keys.removeLast();
    return a;
}
constexpr int metaE = int(Qt::MetaModifier) | int(Qt::Key_E);

// Exercise the real helper's D-Bus protocol on a disposable bus, including rejections.
class ShortcutService : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.KGlobalAccel")
public:
    QMap<QString, TestKeys> bindings;
    QMap<QString, QStringList> identifiers;
    bool rejectWinix = false;
    static QString name(const QStringList &id) { return id.value(0) + QLatin1Char('|') + id.value(1); }
    QStringList owner() const { return actionList(TestKey{{metaE}}); }
    void reset()
    {
        bindings.clear(); identifiers.clear(); rejectWinix = false;
        const QStringList dolphin{QStringLiteral("org.kde.dolphin.desktop"), QStringLiteral("_launch"), QStringLiteral("Dolphin"), QStringLiteral("Dolphin")};
        doRegister(dolphin);
        bindings[name(dolphin)] = {TestKey{{metaE}}, TestKey{{int(Qt::CTRL) | int(Qt::ALT) | int(Qt::Key_D)}}};
    }
public Q_SLOTS:
    QStringList actionList(const TestKey &key) const
    {
        for (auto it = bindings.cbegin(); it != bindings.cend(); ++it)
            for (const auto &sequence : it.value()) if (sequence.keys == key.keys) return identifiers.value(it.key());
        return {};
    }
    void doRegister(const QStringList &id) { identifiers.insert(name(id), id); if (!bindings.contains(name(id))) bindings.insert(name(id), {}); }
    TestKeys shortcutKeys(const QStringList &id) const { return bindings.value(name(id)); }
    TestKeys setShortcutKeys(const QStringList &id, const TestKeys &keys, uint)
    {
        if (rejectWinix && id.value(0) == QLatin1String("org.winix.Explorer.desktop") && !keys.isEmpty()) return bindings.value(name(id));
        for (const auto &sequence : keys) {
            const auto other = actionList(sequence);
            if (!other.isEmpty() && name(other) != name(id)) return bindings.value(name(id));
        }
        doRegister(id); bindings[name(id)] = keys; return keys;
    }
};

class DefaultSettingsTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_fixture;
    ShortcutService m_shortcuts;
    QString config() const { return m_fixture.path() + QStringLiteral("/desktop config"); }
    QString mimePath() const { return config() + QStringLiteral("/mimeapps.list"); }
    QCheckBox *first(QWidget &page) const { return page.findChild<QCheckBox *>(QStringLiteral("makeWinixDefault")); }
    QCheckBox *second(QWidget &page) const { return page.findChild<QCheckBox *>(QStringLiteral("openWinixWithMetaE")); }
    QString defaultManager() const
    {
        KConfig c(mimePath(), KConfig::NoGlobals);
        return c.group(QStringLiteral("Default Applications")).readXdgListEntry(QStringLiteral("inode/directory")).value(0);
    }
    static QByteArray read(const QString &path) { QFile f(path); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); }
    static void write(const QString &path, const QByteArray &data)
    {
        QDir().mkpath(QFileInfo(path).absolutePath()); QFile f(path); QVERIFY(f.open(QIODevice::WriteOnly)); QCOMPARE(f.write(data), data.size());
    }
private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_fixture.isValid());
        qDBusRegisterMetaType<TestKey>(); qDBusRegisterMetaType<TestKeys>();
        // Registration must fail on a real Plasma bus, preventing accidental live writes.
        QVERIFY(QDBusConnection::sessionBus().registerService(QStringLiteral("org.kde.kglobalaccel")));
        QVERIFY(QDBusConnection::sessionBus().registerObject(QStringLiteral("/kglobalaccel"), &m_shortcuts, QDBusConnection::ExportAllSlots));
        qputenv("WINIXEXPLORER_DESKTOP_CONFIG_HOME", config().toUtf8());
        qputenv("WINIXEXPLORER_DESKTOP_DATA_HOME", (m_fixture.path() + QStringLiteral("/desktop data")).toUtf8());
        qputenv("WINIXEXPLORER_DESKTOP_CACHE_HOME", (m_fixture.path() + QStringLiteral("/desktop cache")).toUtf8());
        qputenv("WINIXEXPLORER_DESKTOP_STATE_HOME", (m_fixture.path() + QStringLiteral("/desktop state")).toUtf8());
        qputenv("WINIXEXPLORER_DESKTOP_CONFIG_DIRS", "/etc/xdg");
        qputenv("WINIXEXPLORER_DESKTOP_DATA_DIRS", "/usr/local/share:/usr/share");
        const auto data = m_fixture.path() + QStringLiteral("/desktop data/applications/");
        write(data + QStringLiteral("org.winix.Explorer.desktop"), "[Desktop Entry]\nType=Application\nName=Winix Explorer\nExec=/bin/true %u\nCategories=FileManager;\nMimeType=inode/directory;\n");
        write(data + QStringLiteral("org.kde.dolphin.desktop"), "[Desktop Entry]\nType=Application\nName=Dolphin\nExec=/bin/true %u\nCategories=FileManager;\nMimeType=inode/directory;\n");
        write(data + QStringLiteral("org.gnome.Nautilus.desktop"), "[Desktop Entry]\nType=Application\nName=Alternate test file manager\nExec=/bin/true %u\nCategories=FileManager;\nMimeType=inode/directory;\n");
    }
    void init()
    {
        QDir(config()).removeRecursively();
        QDir(m_fixture.path() + QStringLiteral("/desktop cache")).removeRecursively();
        write(mimePath(), "[Default Applications]\ninode/directory=org.kde.dolphin.desktop;\ntext/plain=org.kde.kate.desktop;\n[Added Associations]\ninode/directory=org.kde.dolphin.desktop;\n");
        write(config() + QStringLiteral("/menus/applications.menu"), "<Menu><Name>Applications</Name><DefaultAppDirs/><Include><All/></Include></Menu>\n");
        m_shortcuts.reset();
    }
    void defaultsCancellationAndInformation()
    {
        const auto before = read(mimePath());
        {
            DefaultSettingsPage page(nullptr, QStringLiteral(WINIX_INTEGRATION_PROGRAM));
            QVERIFY(!first(page)->isChecked()); QVERIFY(!second(page)->isChecked());
            QVERIFY(first(page)->isEnabled()); QVERIFY(second(page)->isEnabled());
            QCOMPARE(page.findChildren<KContextualHelpButton *>().size(), 2);
            QVERIFY(page.findChild<QLabel *>(QStringLiteral("WinixDefaultsSettingsError"))->isHidden());
            QVERIFY2(page.applySettings(), qPrintable(page.findChild<QLabel *>(QStringLiteral("WinixDefaultsSettingsError"))->text()));
            first(page)->setChecked(true); second(page)->setChecked(true);
        }
        QCOMPARE(read(mimePath()), before);
        QVERIFY(!QFileInfo::exists(config() + QStringLiteral("/winixexplorer-integrationrc")));
        QCOMPARE(m_shortcuts.owner().first(), QStringLiteral("org.kde.dolphin.desktop"));
    }
    void defaultManagerIsIndependentAndRestores()
    {
        DefaultSettingsPage page(nullptr, QStringLiteral(WINIX_INTEGRATION_PROGRAM));
        first(page)->setChecked(true); QVERIFY2(page.applySettings(), qPrintable(page.findChild<QLabel *>(QStringLiteral("WinixDefaultsSettingsError"))->text()));
        QCOMPARE(defaultManager(), QStringLiteral("org.winix.Explorer.desktop"));
        QCOMPARE(m_shortcuts.owner().first(), QStringLiteral("org.kde.dolphin.desktop"));
        DefaultSettingsPage reopened(nullptr, QStringLiteral(WINIX_INTEGRATION_PROGRAM));
        QVERIFY(first(reopened)->isChecked()); QVERIFY(!second(reopened)->isChecked());
        first(reopened)->setChecked(false); QVERIFY(reopened.applySettings());
        QCOMPARE(defaultManager(), QStringLiteral("org.kde.dolphin.desktop"));
        QVERIFY(read(mimePath()).contains("text/plain=org.kde.kate.desktop;"));
    }
    void shortcutIsIndependentAndRestores()
    {
        DefaultSettingsPage page(nullptr, QStringLiteral(WINIX_INTEGRATION_PROGRAM));
        second(page)->setChecked(true); QVERIFY2(page.applySettings(), qPrintable(page.findChild<QLabel *>(QStringLiteral("WinixDefaultsSettingsError"))->text()));
        QCOMPARE(defaultManager(), QStringLiteral("org.kde.dolphin.desktop"));
        QCOMPARE(m_shortcuts.owner().first(), QStringLiteral("org.winix.Explorer.desktop"));
        QCOMPARE(m_shortcuts.bindings.value(QStringLiteral("org.kde.dolphin.desktop|_launch")).size(), 1);
        DefaultSettingsPage reopened(nullptr, QStringLiteral(WINIX_INTEGRATION_PROGRAM));
        QVERIFY(!first(reopened)->isChecked()); QVERIFY(second(reopened)->isChecked());
        reopened.restoreDefaults(); QVERIFY(reopened.applySettings());
        QCOMPARE(m_shortcuts.owner().first(), QStringLiteral("org.kde.dolphin.desktop"));
        QCOMPARE(m_shortcuts.bindings.value(QStringLiteral("org.kde.dolphin.desktop|_launch")).size(), 2);
    }
    void rejectedAssignmentRestoresPreviousShortcut()
    {
        m_shortcuts.rejectWinix = true;
        DefaultSettingsPage page(nullptr, QStringLiteral(WINIX_INTEGRATION_PROGRAM));
        second(page)->setChecked(true); QVERIFY(!page.applySettings());
        QVERIFY(second(page)->isChecked());
        QVERIFY(!page.findChild<QLabel *>(QStringLiteral("WinixDefaultsSettingsError"))->isHidden());
        QCOMPARE(m_shortcuts.owner().first(), QStringLiteral("org.kde.dolphin.desktop"));
        m_shortcuts.rejectWinix = false; QVERIFY2(page.applySettings(), qPrintable(page.findChild<QLabel *>(QStringLiteral("WinixDefaultsSettingsError"))->text()));
        QCOMPARE(m_shortcuts.owner().first(), QStringLiteral("org.winix.Explorer.desktop"));
    }
    void externalChangesArePreserved()
    {
        DefaultSettingsPage page(nullptr, QStringLiteral(WINIX_INTEGRATION_PROGRAM));
        first(page)->setChecked(true); second(page)->setChecked(true); QVERIFY2(page.applySettings(), qPrintable(page.findChild<QLabel *>(QStringLiteral("WinixDefaultsSettingsError"))->text()));
        KConfig mime(mimePath(), KConfig::NoGlobals);
        mime.group(QStringLiteral("Default Applications")).writeXdgListEntry(QStringLiteral("inode/directory"), {QStringLiteral("org.gnome.Nautilus.desktop")});
        QVERIFY(mime.sync());
        m_shortcuts.bindings.clear();
        const QStringList other{QStringLiteral("other"), QStringLiteral("launch"), QStringLiteral("Other"), QStringLiteral("Other")};
        m_shortcuts.doRegister(other); m_shortcuts.bindings[ShortcutService::name(other)] = {TestKey{{metaE}}};
        page.restoreDefaults(); QVERIFY2(page.applySettings(), qPrintable(page.findChild<QLabel *>(QStringLiteral("WinixDefaultsSettingsError"))->text()));
        QCOMPARE(defaultManager(), QStringLiteral("org.gnome.Nautilus.desktop"));
        QCOMPARE(m_shortcuts.owner().first(), QStringLiteral("other"));
    }
    void layoutAndDialogTab()
    {
        WinixExplorerSettingsDialog dialog(QUrl::fromLocalFile(m_fixture.path()));
        auto *tabs = dialog.findChild<QTabWidget *>(QStringLiteral("winixSettingsTabs")); QVERIFY(tabs);
        QCOMPARE(tabs->tabText(0), QStringLiteral("General"));
        QVERIFY(tabs->widget(0)->findChild<DefaultSettingsPage *>());
        QVERIFY(tabs->widget(0)->findChild<QWidget *>(QStringLiteral("WinixFileChooserSettingsPage")));
        DefaultSettingsPage page(nullptr, QStringLiteral(WINIX_INTEGRATION_PROGRAM));
        page.resize(640, 240); page.show(); QVERIFY(QTest::qWaitForWindowExposed(&page));
        QVERIFY(first(page)->geometry().width() >= first(page)->sizeHint().width());
        const auto shots = qEnvironmentVariable("WINIX_DEFAULTS_SHOTS");
        if (!shots.isEmpty()) { QDir().mkpath(shots); QVERIFY(page.grab().save(shots + QStringLiteral("/defaults-ltr.png"))); }
        page.setLayoutDirection(Qt::RightToLeft); QCoreApplication::processEvents();
        if (!shots.isEmpty()) QVERIFY(page.grab().save(shots + QStringLiteral("/defaults-rtl.png")));
    }
};
QTEST_MAIN(DefaultSettingsTest)
#include "defaultsettingstest.moc"
