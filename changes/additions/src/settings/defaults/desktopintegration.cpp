// SPDX-License-Identifier: GPL-2.0-or-later
#include "desktopintegration.h"

#include <KApplicationTrader>
#include <KConfigGroup>
#include <KLocalizedString>
#include <KService>
#include <KSharedConfig>
#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusInterface>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTextStream>
#include <QFileInfo>
#include <algorithm>

namespace
{
const QString desktopId = QStringLiteral("org.winix.Explorer.desktop");
const QString directoryMime = QStringLiteral("inode/directory");
constexpr int metaE = int(Qt::MetaModifier) | int(Qt::Key_E);

// KGlobalAccel requires exactly four integers per (ai), padded with zeros.
struct ShortcutKey { QList<int> keys; };
QDBusArgument &operator<<(QDBusArgument &argument, const ShortcutKey &key)
{
    argument.beginStructure();
    argument.beginArray(QMetaType::fromType<int>());
    for (int i = 0; i < 4; ++i) argument << key.keys.value(i);
    argument.endArray(); argument.endStructure(); return argument;
}
const QDBusArgument &operator>>(const QDBusArgument &argument, ShortcutKey &key)
{
    argument.beginStructure(); argument >> key.keys; argument.endStructure();
    while (!key.keys.isEmpty() && key.keys.last() == 0) key.keys.removeLast();
    return argument;
}
using ShortcutKeys = QList<ShortcutKey>;
}
Q_DECLARE_METATYPE(ShortcutKey)
Q_DECLARE_METATYPE(ShortcutKeys)
namespace
{
bool isMetaE(const ShortcutKey &key) { return key.keys == QList<int>{metaE}; }
bool containsMetaE(const ShortcutKeys &keys)
{
    return std::any_of(keys.cbegin(), keys.cend(), isMetaE);
}
QJsonArray encodeKeys(const ShortcutKeys &keys)
{
    QJsonArray result;
    for (const auto &key : keys) {
        QJsonArray sequence;
        for (int value : key.keys) sequence.append(value);
        result.append(sequence);
    }
    return result;
}
QJsonArray encodeId(const QStringList &id)
{
    QJsonArray result;
    for (const auto &part : id) result.append(part);
    return result;
}
QStringList decodeId(const QJsonArray &array)
{
    QStringList result;
    for (const auto &part : array) result.append(part.toString());
    return result;
}
QString preferredManager()
{
    const auto service = KApplicationTrader::preferredService(directoryMime);
    return service ? service->storageId() : QString();
}
bool refreshApplications(QString &error)
{
    const auto program = QStandardPaths::findExecutable(QStringLiteral("kbuildsycoca6"));
    QProcess process;
    process.start(program, {QStringLiteral("--noincremental")});
    if (program.isEmpty() || !process.waitForFinished(10000) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        process.kill(); process.waitForFinished();
        error = i18nc("@info", "Could not refresh the desktop application registry.");
        return false;
    }
    return true;
}
struct AssociationEntry { QString file; QString group; QString key; };
const QList<AssociationEntry> associationEntries = {
    {QStringLiteral("mimeapps.list"), QStringLiteral("Default Applications"), directoryMime},
    {QStringLiteral("mimeapps.list"), QStringLiteral("Added Associations"), directoryMime},
    {QStringLiteral("filetypesrc"), QStringLiteral("EmbedSettings"), QStringLiteral("embed-inode/directory")},
};
QJsonArray associationSnapshot()
{
    QJsonArray snapshot;
    for (const auto &entry : associationEntries) {
        const auto config = KSharedConfig::openConfig(entry.file, KConfig::NoGlobals);
        const KConfigGroup group(config, entry.group);
        snapshot.append(QJsonObject{{QStringLiteral("present"), group.hasKey(entry.key)},
                                   {QStringLiteral("value"), group.readEntry(entry.key, QString())}});
    }
    return snapshot;
}
bool restoreAssociations(const QJsonArray &snapshot)
{
    if (snapshot.size() != associationEntries.size()) return false;
    for (int i = 0; i < associationEntries.size(); ++i) {
        const auto &entry = associationEntries.at(i);
        const auto config = KSharedConfig::openConfig(entry.file, KConfig::NoGlobals);
        KConfigGroup group(config, entry.group);
        const auto saved = snapshot.at(i).toObject();
        if (saved.value(QStringLiteral("present")).toBool()) group.writeEntry(entry.key, saved.value(QStringLiteral("value")).toString());
        else group.deleteEntry(entry.key);
        if (!config->sync()) return false;
    }
    return true;
}
bool setDefault(bool value, KConfigGroup &settings, QString &error)
{
    if (value) {
        const auto service = KService::serviceByStorageId(desktopId);
        if (!service || !service->mimeTypes().contains(directoryMime)) {
            error = i18nc("@info", "Winix Explorer is not registered as a file manager. Start it again and retry.");
            return false;
        }
        const auto snapshot = associationSnapshot();
        settings.writeEntry("DefaultBackup", QString::fromUtf8(QJsonDocument(snapshot).toJson(QJsonDocument::Compact)));
        if (!settings.sync()) return false;
        KApplicationTrader::setPreferredService(directoryMime, service);
        const auto mimeConfig = KSharedConfig::openConfig(QStringLiteral("mimeapps.list"), KConfig::NoGlobals);
        mimeConfig->reparseConfiguration();
        const bool saved = mimeConfig->group(QStringLiteral("Default Applications")).readXdgListEntry(directoryMime).value(0) == desktopId;
        // Verify the saved association directly; this process's trader can retain its
        // previous cache briefly even after an external rebuild has completed.
        if (!saved || !refreshApplications(error)) {
            restoreAssociations(snapshot);
            QString ignored; refreshApplications(ignored);
            if (error.isEmpty()) error = i18nc("@info", "Could not make Winix Explorer the default file manager.");
            return false;
        }
    } else if (preferredManager() == desktopId) {
        const auto snapshot = QJsonDocument::fromJson(settings.readEntry("DefaultBackup", QString()).toUtf8()).array();
        if (!restoreAssociations(snapshot) || !refreshApplications(error)) {
            if (error.isEmpty()) error = i18nc("@info", "Could not restore the previous file manager.");
            return false;
        }
    }
    if (!value) settings.deleteEntry("DefaultBackup");
    return true;
}
bool setMetaE(bool value, KConfigGroup &settings, QString &error)
{
    qDBusRegisterMetaType<ShortcutKey>();
    qDBusRegisterMetaType<ShortcutKeys>();
    QDBusInterface daemon(QStringLiteral("org.kde.kglobalaccel"), QStringLiteral("/kglobalaccel"), QStringLiteral("org.kde.KGlobalAccel"));
    daemon.setTimeout(5000);
    if (!daemon.isValid()) {
        error = i18nc("@info", "The desktop shortcut service is unavailable.");
        return false;
    }
    const QStringList winix{desktopId, QStringLiteral("_launch"), QStringLiteral("Winix Explorer"), QStringLiteral("Winix Explorer")};
    const QDBusReply<QStringList> current = daemon.call(QStringLiteral("actionList"), QVariant::fromValue(ShortcutKey{{metaE}}));
    if (!current.isValid()) { error = current.error().message(); return false; }
    auto readKeys = [&](const QStringList &id, ShortcutKeys &keys) {
        const QDBusReply<ShortcutKeys> reply = daemon.call(QStringLiteral("shortcutKeys"), id);
        if (!reply.isValid()) { error = reply.error().message(); return false; }
        keys = reply.value(); return true;
    };
    auto writeKeys = [&](const QStringList &id, const ShortcutKeys &keys) {
        const auto registration = daemon.call(QStringLiteral("doRegister"), id);
        if (registration.type() == QDBusMessage::ErrorMessage) { error = registration.errorMessage(); return false; }
        // NoAutoloading | SetPresent: apply immediately and retain the launcher after exit.
        const QDBusReply<ShortcutKeys> reply = daemon.call(QStringLiteral("setShortcutKeys"), id, QVariant::fromValue(keys), uint(6));
        if (!reply.isValid()) { error = reply.error().message(); return false; }
        return encodeKeys(reply.value()) == encodeKeys(keys);
    };
    if (value) {
        const auto registration = daemon.call(QStringLiteral("doRegister"), winix);
        if (registration.type() == QDBusMessage::ErrorMessage) { error = registration.errorMessage(); return false; }
        const auto owner = current.value();
        ShortcutKeys oldOwner, oldWinix;
        if (!readKeys(winix, oldWinix) || (!owner.isEmpty() && !readKeys(owner, oldOwner))) return false;
        const QJsonObject backup{{QStringLiteral("owner"), encodeId(owner)}, {QStringLiteral("ownerKeys"), encodeKeys(oldOwner)},
                                 {QStringLiteral("winixKeys"), encodeKeys(oldWinix)}};
        settings.writeEntry("ShortcutBackup", QString::fromUtf8(QJsonDocument(backup).toJson(QJsonDocument::Compact)));
        if (!settings.sync()) return false;
        auto remaining = oldOwner;
        remaining.removeIf(isMetaE);
        if (!owner.isEmpty() && owner.first() != desktopId && !writeKeys(owner, remaining)) return false;
        auto requested = oldWinix;
        if (!containsMetaE(requested)) requested.append(ShortcutKey{{metaE}});
        if (!writeKeys(winix, requested)) {
            const auto detail = error;
            writeKeys(winix, oldWinix);
            if (!owner.isEmpty() && owner.first() != desktopId) writeKeys(owner, oldOwner);
            error = detail.isEmpty() ? i18nc("@info", "Could not assign Meta+E to Winix Explorer.") : detail;
            return false;
        }
    } else {
        const auto backup = QJsonDocument::fromJson(settings.readEntry("ShortcutBackup", QString()).toUtf8()).object();
        const auto previousOwner = decodeId(backup.value(QStringLiteral("owner")).toArray());
        if (backup.isEmpty()) { error = i18nc("@info", "The previous shortcut could not be found."); return false; }
        // Respect changes made in System Settings after our assignment.
        if ((current.value().isEmpty() || current.value().first() == desktopId) && previousOwner.value(0) != desktopId) {
            ShortcutKeys keys;
            if (!readKeys(winix, keys)) return false;
            const auto oldWinix = keys;
            keys.removeIf(isMetaE);
            if (!writeKeys(winix, keys)) return false;
            if (!previousOwner.isEmpty()) {
                ShortcutKeys previous;
                if (!readKeys(previousOwner, previous)) { writeKeys(winix, oldWinix); return false; }
                if (!containsMetaE(previous)) previous.append(ShortcutKey{{metaE}});
                if (!writeKeys(previousOwner, previous)) { writeKeys(winix, oldWinix); return false; }
            }
        }
        settings.deleteEntry("ShortcutBackup");
    }
    return true;
}
}

QString WinixExplorer::DesktopIntegration::configPath()
{
    const auto desktop = qEnvironmentVariable("WINIXEXPLORER_DESKTOP_CONFIG_HOME");
    const auto config = desktop.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) : desktop;
    return QDir(config).filePath(QStringLiteral("winixexplorer-integrationrc"));
}
bool WinixExplorer::DesktopIntegration::enabled(const char *key)
{
    const KConfigGroup group(KSharedConfig::openConfig(configPath(), KConfig::NoGlobals), QStringLiteral("DesktopIntegration"));
    return group.readEntry(key, false);
}
int WinixExplorer::DesktopIntegration::configure(int argc, char **argv)
{
    QCoreApplication application(argc, argv);
    KLocalizedString::setApplicationDomain("winixexplorer");
    const auto document = QJsonDocument::fromJson(QByteArray(argv[2]));
    const auto request = document.object();
    const auto key = request.value(QStringLiteral("option")).toString();
    QString error;
    bool ok = request.value(QStringLiteral("enabled")).isBool()
        && (key == QLatin1String("DefaultFileManager") || key == QLatin1String("MetaE"));
    if (!ok) error = i18nc("@info", "Invalid desktop integration request.");
    const auto path = configPath();
    QLockFile lock(path + QStringLiteral(".integration.lock"));
    if (ok && (!QDir().mkpath(QFileInfo(path).absolutePath()) || !lock.tryLock(1000))) {
        error = i18nc("@info", "Could not save desktop integration settings. Try again."); ok = false;
    }
    if (ok) {
        const auto config = KSharedConfig::openConfig(path, KConfig::NoGlobals);
        KConfigGroup settings(config, QStringLiteral("DesktopIntegration"));
        const bool value = request.value(QStringLiteral("enabled")).toBool();
        if (!config->isConfigWritable(true)) { ok = false; }
        else if (settings.readEntry(key, false) != value) {
            ok = key == QLatin1String("MetaE") ? setMetaE(value, settings, error) : setDefault(value, settings, error);
            if (ok) { settings.writeEntry(key, value); ok = settings.sync(); }
        }
        if (!ok && error.isEmpty()) error = i18nc("@info", "Could not save desktop integration settings.");
    }
    QTextStream(stdout) << QJsonDocument(QJsonObject{{QStringLiteral("ok"), ok}, {QStringLiteral("error"), error}}).toJson(QJsonDocument::Compact) << Qt::endl;
    return ok ? 0 : 1;
}
