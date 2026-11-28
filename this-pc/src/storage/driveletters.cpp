// SPDX-License-Identifier: GPL-2.0-or-later

#include "driveletters.h"
#include "driveletterdevices.h"

#include "networklocations.h"
#include "registeredvolumes.h"

#include <KConfig>
#include <KConfigGroup>
#include <KLocalizedString>

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLockFile>
#include <QSet>
#include <QStandardPaths>
#include <QSysInfo>
#include <Solid/Device>
#include <Solid/GenericInterface>

#include <algorithm>
#include <optional>
#include <tuple>
#include <utility>

namespace
{
using DriveLetterDevices::homeKey;
using DriveLetterDevices::systemId;
const auto configGroup = QStringLiteral("Assignments");
const auto ownersGroup = QStringLiteral("Last Owners");

bool isDriveLetter(QChar letter)
{
    return letter >= QLatin1Char('C') && letter <= QLatin1Char('Z');
}

bool isReserved(const QString &record)
{
    return record.size() == 2 && record.endsWith(QLatin1Char('!'));
}

QString assignment(QChar letter, bool reserved)
{
    return reserved ? QString(letter) + QLatin1Char('!') : QString(letter);
}

QHash<QString, QString> readAssignments(const KConfig &config)
{
    QHash<QString, QString> assignments;
    const auto entries = config.group(configGroup).entryMap();
    for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
        if ((it.value().size() == 1 || isReserved(it.value())) && isDriveLetter(it.value().front())) {
            assignments.insert(it.key(), it.value());
        }
    }
    return assignments;
}

bool lockConfig(QLockFile &lock, const QString &path)
{
    return QDir().mkpath(QFileInfo(path).absolutePath()) && lock.tryLock(50);
}

QString mountConfigPath(const QString &configPath)
{
    const auto mountNamespace = QFile::symLinkTarget(QStringLiteral("/proc/self/ns/mnt"));
    const auto bootId = QSysInfo::bootUniqueId();
    if (mountNamespace.isEmpty() || bootId.isEmpty()) {
        return {};
    }
    const auto runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (runtime.isEmpty()) {
        return {};
    }
    const auto identity = QStringLiteral("%1\n%2\n%3").arg(configPath, mountNamespace, QString::fromLatin1(bootId)).toUtf8();
    const auto scope = QString::fromLatin1(QCryptographicHash::hash(identity, QCryptographicHash::Sha256).toHex());
    return QDir(runtime).filePath(QStringLiteral("winixexplorer-mount-letters-%1rc").arg(scope));
}

QChar firstFreeLetter(const QSet<QChar> &used)
{
    for (char next = 'C'; next <= 'Z'; ++next) {
        if (!used.contains(QLatin1Char(next))) {
            return QLatin1Char(next);
        }
    }
    return {};
}

QString deviceName(const QString &path)
{
    return path.startsWith(QLatin1String("/dev/")) ? QFileInfo(path).fileName() : QString();
}
}

DriveLetters &DriveLetters::instance()
{
    static DriveLetters letters(QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)).filePath(QStringLiteral("winixexplorer-drive-lettersrc")));
    return letters;
}

DriveLetters::DriveLetters(const QString &configPath)
    : m_configPath(configPath)
    , m_mountConfigPath(mountConfigPath(configPath))
{
    const KConfig config(m_configPath, KConfig::SimpleConfig);
    const auto group = config.group(QStringLiteral("Display"));
    m_showLetters = group.readEntry("ShowLetters", true);
    m_showDeviceNames = group.readEntry("ShowDeviceNames", true);
}

void DriveLetters::refresh(const KFilePlacesModel &places)
{
    auto &registeredVolumes = RegisteredVolumes::instance();
    connect(&registeredVolumes, &RegisteredVolumes::changed, this, &DriveLetters::storageChanged, Qt::UniqueConnection);
    auto &networkLocations = NetworkLocations::instance();
    connect(&networkLocations, &NetworkLocations::changed, this, &DriveLetters::storageChanged, Qt::UniqueConnection);
    connect(&networkLocations, &NetworkLocations::mountsChanged, this, &DriveLetters::storageChanged, Qt::UniqueConnection);
    if (!m_networkDefinitionConnection) {
        m_networkDefinitionConnection = connect(&networkLocations, &NetworkLocations::definitionRemoved, this, [this](const QString &id) {
            m_removedNetworkDefinitions.insert(id);
        });
    }

    auto inventory = DriveLetterDevices::discover(places, registeredVolumes, networkLocations);
    for (const auto &device : inventory.systemDevices) {
        if (const auto *properties = device.as<Solid::GenericInterface>()) {
            connect(properties, &Solid::GenericInterface::propertyChanged, this, &DriveLetters::storageChanged, Qt::UniqueConnection);
        }
    }
    m_names = std::move(inventory.names);
    const bool labelsChanged = m_labels != inventory.labels;
    m_labels = std::move(inventory.labels);
    update(std::move(inventory.volumes), inventory.mountIds);
    if (labelsChanged) {
        Q_EMIT changed();
    }
}

void DriveLetters::update(QList<Volume> volumes, const QStringList &mountIds)
{
    QHash<QString, int> count;
    for (const auto &volume : std::as_const(volumes)) {
        ++count[volume.id];
    }
    volumes.removeIf([&count](const Volume &volume) {
        return volume.id.isEmpty() || volume.id == systemId || count.value(volume.id) != 1;
    });

    std::sort(volumes.begin(), volumes.end(), [](const Volume &a, const Volume &b) {
        return std::tuple(NetworkLocations::isId(a.id), !a.home, !a.systemDisk, a.removable, a.disk.isEmpty(), a.disk, a.partition, a.id)
            < std::tuple(NetworkLocations::isId(b.id), !b.home, !b.systemDisk, b.removable, b.disk.isEmpty(), b.disk, b.partition, b.id);
    });

    // Keep C as the initial root letter, including for existing profiles. Once
    // saved, the root participates in the same allocation and swaps as other volumes.
    volumes.prepend({systemId, {}, 0, false, true});

    QLockFile lock(m_configPath + QStringLiteral(".assignments.lock"));
    if (!lockConfig(lock, m_configPath)) {
        return;
    }
    KConfig config(m_configPath, KConfig::SimpleConfig);
    auto assignments = readAssignments(config);
    auto group = config.group(configGroup);
    auto lastOwners = config.group(ownersGroup);
    const auto removedDefinitions = m_removedNetworkDefinitions;
    for (const auto &id : removedDefinitions) {
        if (count.contains(id)) {
            continue;
        }
        assignments.remove(id);
        group.deleteEntry(id);
        for (const auto &letter : lastOwners.keyList()) {
            if (lastOwners.readEntry(letter, QString()) == id) {
                lastOwners.deleteEntry(letter);
            }
        }
    }
    QSet<QChar> used;
    QSet<QChar> savedLetters;
    for (auto it = assignments.cbegin(); it != assignments.cend(); ++it) {
        const auto &record = it.value();
        // An absent network entry was removed from its configuration. An absent disk can still return.
        if (!NetworkLocations::isId(it.key()) || count.contains(it.key())) {
            savedLetters.insert(record.front());
        }
        if (isReserved(record)) {
            used.insert(record.front());
        }
    }

    QHash<QString, QChar> active;
    for (const auto &volume : std::as_const(volumes)) {
        const auto record = assignments.value(volume.id);
        if (isReserved(record)) {
            active.insert(volume.id, record.front());
        }
    }
    // Restore the last holder first if two removable devices remember the
    // same letter, including after the application or the machine restarts.
    for (const bool lastHolder : {true, false}) {
        for (const auto &volume : std::as_const(volumes)) {
            const auto record = assignments.value(volume.id);
            if (record.isEmpty() || used.contains(record.front())
                || (lastOwners.readEntry(record.left(1), QString()) == volume.id) != lastHolder) {
                continue;
            }
            active.insert(volume.id, record.front());
            used.insert(record.front());
        }
    }

    std::optional<KConfig> mountConfig;
    if (!m_mountConfigPath.isEmpty() && (!mountIds.isEmpty() || QFile::exists(m_mountConfigPath))) {
        mountConfig.emplace(m_mountConfigPath, KConfig::SimpleConfig);
    }
    const auto rememberedMounts = mountConfig ? readAssignments(*mountConfig) : QHash<QString, QString>{};
    QHash<QString, QChar> mounted;
    // Keep letters for surviving mounts before allocating letters to newly discovered volumes.
    for (const auto &id : mountIds) {
        const auto remembered = rememberedMounts.value(id);
        const auto letter = remembered.isEmpty() ? m_mountLetters.value(id) : remembered.front();
        if (isDriveLetter(letter) && !savedLetters.contains(letter) && !used.contains(letter)) {
            mounted.insert(id, letter);
            used.insert(letter);
        }
    }

    for (const auto &volume : std::as_const(volumes)) {
        if (active.contains(volume.id)) {
            continue;
        }
        const auto letter = firstFreeLetter(used);
        if (letter.isNull()) {
            break;
        }
        const auto record = assignment(letter, volume.home || (!volume.removable && !NetworkLocations::isId(volume.id)));
        group.writeEntry(volume.id, record);
        assignments.insert(volume.id, record);
        active.insert(volume.id, letter);
        used.insert(letter);
    }

    // A mount must leave even offline volumes' remembered letters available for their return.
    used.unite(savedLetters);
    for (const auto &id : mountIds) {
        if (mounted.contains(id)) {
            continue;
        }
        const auto letter = firstFreeLetter(used);
        if (letter.isNull()) {
            break;
        }
        mounted.insert(id, letter);
        used.insert(letter);
    }

    for (auto it = active.cbegin(); it != active.cend(); ++it) {
        lastOwners.writeEntry(QString(it.value()), it.key());
    }
    if (!config.sync()) {
        return;
    }
    m_removedNetworkDefinitions.subtract(removedDefinitions);
    if (mountConfig) {
        auto mountGroup = mountConfig->group(configGroup);
        for (auto it = rememberedMounts.cbegin(); it != rememberedMounts.cend(); ++it) {
            if (!mounted.contains(it.key())) {
                mountGroup.deleteEntry(it.key());
            }
        }
        for (auto it = mounted.cbegin(); it != mounted.cend(); ++it) {
            const auto record = QString(it.value());
            if (rememberedMounts.value(it.key()) != record) {
                mountGroup.writeEntry(it.key(), record);
            }
        }
        mountConfig->sync();
    }
    m_saved = std::move(assignments);
    if (m_active != active || m_mountLetters != mounted) {
        m_active = std::move(active);
        m_mountLetters = std::move(mounted);
        Q_EMIT changed();
    }
}

DriveLetters::Label DriveLetters::forDevice(const Solid::Device &device) const
{
    return m_labels.value(device.udi());
}

DriveLetters::Label DriveLetters::forRegistration(const QString &id) const
{
    return m_labels.value(QStringLiteral("registration:") + id);
}

DriveLetters::Label DriveLetters::system() const
{
    return m_labels.value(systemId, {systemId, {}, i18nc("@item system volume", "System")});
}

DriveLetters::Label DriveLetters::home() const
{
    return m_labels.value(homeKey);
}

QChar DriveLetters::letter(const QString &id) const
{
    return m_active.value(id, m_mountLetters.value(id));
}

QString DriveLetters::displayName(const QString &name, const Label &label) const
{
    const auto &baseName = label.preferredName.isEmpty() ? name : label.preferredName;
    QString suffix;
    const QChar assigned = letter(label.id);
    if (m_showLetters && !assigned.isNull()) {
        suffix = QString(assigned) + QLatin1Char(':');
    }
    if (const auto device = deviceName(label.devicePath); m_showDeviceNames && !device.isEmpty()) {
        if (!suffix.isEmpty()) {
            suffix += QLatin1Char(' ');
        }
        suffix += device;
    }
    if (suffix.isEmpty()) {
        return baseName;
    }
    if (QGuiApplication::layoutDirection() == Qt::RightToLeft || baseName.isRightToLeft()) {
        suffix = QChar(0x2066) + suffix + QChar(0x2069); // Left-to-right isolate.
    }
    return i18nc("@item volume label followed by its drive letter and/or Linux device name", "%1 (%2)", baseName, suffix);
}

bool DriveLetters::showLetters() const
{
    return m_showLetters;
}

bool DriveLetters::showDeviceNames() const
{
    return m_showDeviceNames;
}

void DriveLetters::setDisplayOptions(bool letters, bool deviceNames)
{
    QLockFile lock(m_configPath + QStringLiteral(".assignments.lock"));
    if (!lockConfig(lock, m_configPath)) {
        return;
    }
    KConfig config(m_configPath, KConfig::SimpleConfig);
    auto group = config.group(QStringLiteral("Display"));
    group.writeEntry("ShowLetters", letters);
    group.writeEntry("ShowDeviceNames", deviceNames);
    if (config.sync()) {
        m_showLetters = letters;
        m_showDeviceNames = deviceNames;
        Q_EMIT changed();
    }
}

QString DriveLetters::letterOwner(QChar letter) const
{
    for (auto it = m_saved.cbegin(); it != m_saved.cend(); ++it) {
        if (isReserved(it.value()) && it.value().front() == letter) {
            return it.key();
        }
    }
    const auto active = m_active.key(letter);
    return active.isEmpty() ? m_mountLetters.key(letter) : active;
}

QString DriveLetters::volumeName(const QString &id) const
{
    return m_names.value(id);
}

bool DriveLetters::canChangeLetter(const QString &id) const
{
    return m_active.contains(id) || (!m_mountConfigPath.isEmpty() && m_mountLetters.contains(id));
}

bool DriveLetters::canUseLetter(const QString &id, QChar candidate) const
{
    const auto owner = letterOwner(candidate);
    if (!isDriveLetter(candidate) || !canChangeLetter(id)
        || (!owner.isEmpty() && (!canChangeLetter(owner) || m_mountLetters.contains(id) != m_mountLetters.contains(owner)))) {
        return false;
    }
    if (m_mountLetters.contains(id)) {
        // Temporary mounts must leave even offline devices' remembered letters available.
        for (const auto &record : m_saved) {
            if (record.front() == candidate) {
                return false;
            }
        }
    }
    return true;
}

bool DriveLetters::changeLetter(const QString &id, QChar newLetter, const QString &expectedOwner)
{
    const QChar previous = letter(id);
    if (!canUseLetter(id, newLetter) || letterOwner(newLetter) != expectedOwner
        || (!expectedOwner.isEmpty() && !canChangeLetter(expectedOwner))) {
        return false;
    }
    QLockFile lock(m_configPath + QStringLiteral(".assignments.lock"));
    if (!lockConfig(lock, m_configPath)) {
        return false;
    }
    KConfig config(m_configPath, KConfig::SimpleConfig);
    if (readAssignments(config) != m_saved) {
        return false;
    }
    if (m_mountLetters.contains(id)) {
        KConfig mountConfig(m_mountConfigPath, KConfig::SimpleConfig);
        QHash<QString, QString> expected;
        for (auto it = m_mountLetters.cbegin(); it != m_mountLetters.cend(); ++it) {
            expected.insert(it.key(), QString(it.value()));
        }
        if (readAssignments(mountConfig) != expected) {
            return false;
        }
        auto group = mountConfig.group(configGroup);
        group.writeEntry(id, QString(newLetter));
        if (!expectedOwner.isEmpty() && expectedOwner != id) {
            group.writeEntry(expectedOwner, QString(previous));
        }
        if (!mountConfig.sync()) {
            return false;
        }
        m_mountLetters.insert(id, newLetter);
        if (!expectedOwner.isEmpty() && expectedOwner != id) {
            m_mountLetters.insert(expectedOwner, previous);
        }
        Q_EMIT changed();
        return true;
    }
    if (!m_mountConfigPath.isEmpty() && QFile::exists(m_mountConfigPath)) {
        const KConfig mountConfig(m_mountConfigPath, KConfig::SimpleConfig);
        const auto mounted = readAssignments(mountConfig);
        if (mounted.values().contains(QString(newLetter))) {
            return false;
        }
    }
    auto group = config.group(configGroup);
    auto owners = config.group(ownersGroup);
    // A deleted shortcut releases its letter, including a manually assigned one.
    const auto newAssignment = assignment(newLetter, !NetworkLocations::isId(id));
    const auto swappedAssignment = assignment(previous, !NetworkLocations::isId(expectedOwner));
    group.writeEntry(id, newAssignment);
    owners.writeEntry(QString(newLetter), id);
    if (!expectedOwner.isEmpty() && expectedOwner != id) {
        group.writeEntry(expectedOwner, swappedAssignment);
        owners.writeEntry(QString(previous), expectedOwner);
    }
    if (!config.sync()) {
        return false;
    }
    m_saved.insert(id, newAssignment);
    m_active.insert(id, newLetter);
    if (!expectedOwner.isEmpty() && expectedOwner != id) {
        m_saved.insert(expectedOwner, swappedAssignment);
        m_active.insert(expectedOwner, previous);
    }
    Q_EMIT changed();
    return true;
}
