// SPDX-License-Identifier: GPL-2.0-or-later

#include "networkmounts.h"

#include <KMountPoint>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QMap>
#include <QIODevice>
#include <QRegularExpression>

namespace NetworkMounts
{
bool isSmb(const QString &type)
{
    return type == QLatin1String("cifs") || type == QLatin1String("smb3");
}

bool isSshfs(const QString &type)
{
    return type == QLatin1String("fuse.sshfs") || type == QLatin1String("sshfs");
}

QUrl address(const NetworkLocations::Drive &drive)
{
    if (isSmb(drive.type)) {
        const QUrl url(QStringLiteral("smb:") + drive.source);
        return url.isValid() && !url.host().isEmpty() ? url.adjusted(QUrl::RemovePassword) : QUrl();
    }
    const QRegularExpression pattern(QStringLiteral("^(?:([^@/:]+)@)?(\\[[^\\]]+\\]|[^:/]+):(/.*)$"));
    const auto match = pattern.match(drive.source);
    if (!isSshfs(drive.type) || !match.hasMatch()) {
        return {};
    }
    QUrl url;
    url.setScheme(QStringLiteral("sftp"));
    url.setUserName(match.captured(1));
    auto host = match.captured(2);
    if (host.startsWith(QLatin1Char('['))) {
        host = host.mid(1, host.size() - 2);
    }
    url.setHost(host);
    url.setPath(match.captured(3));
    return url.isValid() ? url : QUrl();
}

QString source(const NetworkLocations::Drive &drive, const QUrl &url)
{
    if (!url.isValid() || url.host().isEmpty() || !url.password().isEmpty() || url.hasQuery() || url.hasFragment()
        || url.port() != -1 || !url.path().startsWith(QLatin1Char('/'))) {
        return {};
    }
    auto host = url.host();
    if (host.contains(QLatin1Char(':'))) {
        host = QLatin1Char('[') + host + QLatin1Char(']');
    }
    if (isSmb(drive.type) && url.scheme() == QLatin1String("smb") && url.userName().isEmpty() && url.path().size() > 1) {
        return QStringLiteral("//") + host + url.path();
    }
    if (isSshfs(drive.type) && url.scheme() == QLatin1String("sftp")) {
        return (url.userName().isEmpty() ? QString() : url.userName() + QLatin1Char('@')) + host + QLatin1Char(':') + url.path();
    }
    return {};
}

namespace
{
const auto networkIdPrefix = QStringLiteral("network:");

QString networkType(const QString &type, const QString &source)
{
    if (type == QLatin1String("fuse") && source.startsWith(QLatin1String("sshfs#"))) {
        return QStringLiteral("fuse.sshfs");
    }
    return isSmb(type) || isSshfs(type) ? type : QString();
}

QString normalizedSource(QString source, const QString &type)
{
    if (isSmb(type)) {
        source.replace(QLatin1Char('\\'), QLatin1Char('/'));
        while (source.endsWith(QLatin1Char('/'))) {
            source.chop(1);
        }
    } else if (source.startsWith(QLatin1String("sshfs#"))) {
        source.remove(0, 6);
    }
    return source;
}

QString savedId(const QString &path, const QString &source, const QString &type)
{
    const auto protocol = isSmb(type) ? QByteArrayLiteral("smb") : QByteArrayLiteral("sshfs");
    const QByteArray key = path.toUtf8() + '\0' + source.toUtf8() + '\0' + protocol;
    return networkIdPrefix + QStringLiteral("drive:") + QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex());
}

QString decodeMountField(QByteArray field)
{
    // Decode backslashes last so a literal "\\040" is not turned into a space.
    field.replace("\\040", " ").replace("\\011", "\t").replace("\\012", "\n").replace("\\134", "\\");
    return QFile::decodeName(field);
}
}

MountTable readMountTable(QIODevice &input)
{
    MountTable result;
    for (auto line = input.readLine(); !line.isEmpty(); line = input.readLine()) {
        const auto separator = line.indexOf(" - ");
        if (separator < 0) {
            continue;
        }
        const auto fields = line.first(separator).split(' ');
        const auto filesystem = line.sliced(separator + 3).split(' ');
        if (fields.size() < 6 || filesystem.size() < 3 || !fields[4].startsWith('/')) {
            continue;
        }
        const auto path = decodeMountField(fields[4]);
        const auto filesystemType = QString::fromLatin1(filesystem[0]);
        const auto source = decodeMountField(filesystem[1]);
        const auto type = networkType(filesystemType, source);
        result.types.insert(path, filesystemType);
        if (path != QLatin1String("/") && !type.isEmpty()) {
            // Include the backing filesystem to distinguish mounts if the kernel reuses an ID.
            const QByteArray key = fields[0] + ' ' + fields[2] + ' ' + fields[3] + ' ' + filesystem[0] + ' ' + filesystem[1];
            const QString id = QStringLiteral("mount:") + QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex());
            result.network.insert(path, {id, path, normalizedSource(source, type), type});
        } else {
            // A later mount at the same target covers the earlier one.
            result.network.remove(path);
        }
    }
    return result;
}

QString settingsId(const NetworkLocations::Drive &drive)
{
    return savedId(drive.path, drive.source, drive.type);
}

QList<NetworkLocations::Drive> readFstab()
{
    // KMountPoint can strip the trailing slash from an SSHFS source such as host:/.
    QHash<QString, QString> sshfsSources;
    QFile fstab(fstabPath);
    if (fstab.open(QIODevice::ReadOnly)) {
        for (auto line = fstab.readLine(); !line.isEmpty(); line = fstab.readLine()) {
            const auto fields = line.simplified().split(' ');
            if (fields.size() < 3 || fields[0].startsWith('#')) {
                continue;
            }
            const auto source = decodeMountField(fields[0]);
            if (isSshfs(networkType(QString::fromLatin1(fields[2]), source))) {
                sshfsSources.insert(QDir::cleanPath(decodeMountField(fields[1])), source);
            }
        }
    }
    QList<NetworkLocations::Drive> drives;
    for (const auto &entry : KMountPoint::possibleMountPoints(KMountPoint::NeedMountOptions)) {
        const auto type = networkType(entry->mountType(), entry->mountedFrom());
        const auto path = QDir::cleanPath(entry->mountPoint());
        if (type.isEmpty() || !path.startsWith(QLatin1Char('/')) || path == QLatin1String("/")) {
            continue;
        }
        const auto source = normalizedSource(isSshfs(type) ? sshfsSources.value(path, entry->mountedFrom()) : entry->mountedFrom(), type);
        const auto options = entry->mountOptions();
        const bool userMount = options.contains(QStringLiteral("user")) || options.contains(QStringLiteral("users"))
            || options.contains(QStringLiteral("owner")) || options.contains(QStringLiteral("group"));
        drives.append({savedId(path, source, type), path, source, type, {}, true, false, true, userMount});
    }
    return drives;
}

QStringList systemdMountUnits(const QByteArray &output)
{
    QStringList units;
    for (const auto &line : output.split('\n')) {
        const auto unit = line.simplified().split(' ').constFirst();
        if (unit.endsWith(".mount")) {
            units.append(QString::fromUtf8(unit));
        }
    }
    return units;
}

QList<NetworkLocations::Drive> readSystemdMounts(const QByteArray &output)
{
    QList<NetworkLocations::Drive> drives;
    for (const auto &block : QString::fromUtf8(output).split(QStringLiteral("\n\n"))) {
        QHash<QString, QString> properties;
        for (const auto &line : block.split(QLatin1Char('\n'))) {
            const auto separator = line.indexOf(QLatin1Char('='));
            if (separator >= 0) {
                properties.insert(line.first(separator), line.sliced(separator + 1));
            }
        }
        const auto what = properties.value(QStringLiteral("What"));
        const auto type = networkType(properties.value(QStringLiteral("Type")), what);
        const auto path = properties.value(QStringLiteral("Where"));
        const auto fragment = properties.value(QStringLiteral("FragmentPath"));
        if (type.isEmpty() || !path.startsWith(QLatin1Char('/')) || path == QLatin1String("/")
            || fragment.isEmpty() || !QFileInfo::exists(fragment) || properties.value(QStringLiteral("LoadState")) != QLatin1String("loaded")) {
            continue;
        }
        const auto source = normalizedSource(what, type);
        const bool generated = properties.value(QStringLiteral("SourcePath")) == fstabPath;
        const auto unit = properties.value(QStringLiteral("Id"));
        const bool unsafe = properties.value(QStringLiteral("ForceUnmount")) == QLatin1String("yes")
            || properties.value(QStringLiteral("LazyUnmount")) == QLatin1String("yes");
        const bool localUnit = fragment == QStringLiteral("/etc/systemd/system/") + unit && !QFileInfo(fragment).isSymLink()
            && properties.value(QStringLiteral("DropInPaths")).isEmpty();
        drives.append({savedId(path, source, type), path, source, type, unit, true, unsafe, generated, false, localUnit});
    }
    return drives;
}

QList<NetworkLocations::Drive> mergeDefinitions(const QList<NetworkLocations::Drive> &fstab, const QList<NetworkLocations::Drive> &systemd)
{
    QMap<QString, NetworkLocations::Drive> byPath;
    for (const auto &drive : fstab) {
        byPath.insert(drive.path, drive);
    }
    for (const auto &drive : systemd) {
        const auto configured = byPath.constFind(drive.path);
        // A generated unit may still refer to an earlier version of fstab.
        if (drive.fromFstab && (configured == byPath.cend() || configured->id != drive.id || configured->userMount)) {
            continue;
        }
        byPath.insert(drive.path, drive);
    }
    return byPath.values();
}
}
