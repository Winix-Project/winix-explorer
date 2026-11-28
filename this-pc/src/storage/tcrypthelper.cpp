/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "tcryptdevices.h"

#include <QByteArray>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScopeGuard>
#include <QUuid>

#include <libcryptsetup.h>

#include <fcntl.h>
#include <grp.h>
#include <limits>
#include <memory>
#include <pwd.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace
{
enum Result { Success, InvalidRequest, InvalidSource, UnlockFailed, LockFailed };

QString mappingSysfs(const QByteArray &name)
{
    return TcryptDevices::sysfsDevice(QStringLiteral("/dev/mapper/") + QString::fromLatin1(name));
}

int openBlockAlias(QStringView path, QStringView directory)
{
    const auto openDirectory = [](int parent, const char *name) {
        const int fd = openat(parent, name, O_PATH | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        struct stat info{};
        if (fd >= 0 && (fstat(fd, &info) != 0 || info.st_uid != 0 || (info.st_mode & (S_IWGRP | S_IWOTH)))) {
            close(fd);
            return -1;
        }
        return fd;
    };
    const int dev = openDirectory(AT_FDCWD, "/dev");
    if (dev < 0) {
        return -1;
    }
    const auto closeDev = qScopeGuard([dev] { close(dev); });
    const int disk = openDirectory(dev, "disk");
    if (disk < 0) {
        return -1;
    }
    const auto closeDisk = qScopeGuard([disk] { close(disk); });
    const int aliases = openDirectory(disk, directory.endsWith(u"by-id") ? "by-id" : "by-partuuid");
    if (aliases < 0) {
        return -1;
    }
    const auto closeAliases = qScopeGuard([aliases] { close(aliases); });
    const auto name = QFile::encodeName(path.sliced(directory.size() + 1).toString());
    struct stat alias{};
    if (fstatat(aliases, name.constData(), &alias, AT_SYMLINK_NOFOLLOW) != 0 || !S_ISLNK(alias.st_mode) || alias.st_uid != 0) {
        return -1;
    }
    // udev's aliases point directly to a block device in /dev.
    QByteArray link(256, Qt::Uninitialized);
    const auto length = readlinkat(aliases, name.constData(), link.data(), size_t(link.size()));
    if (length <= 0 || length >= link.size()) {
        return -1;
    }
    link.truncate(length);
    QByteArray target;
    if (link.startsWith("../../")) {
        target = link.sliced(6);
    } else if (link.startsWith("/dev/")) {
        target = link.sliced(5);
    }
    if (target.isEmpty() || target == "." || target == ".." || target.contains('/')) {
        return -1;
    }
    return openat(dev, target.constData(), O_PATH | O_NOFOLLOW | O_CLOEXEC);
}

int openPinnedSource(int pinned, bool block)
{
    if (pinned < 0) {
        return -1;
    }
    const auto closePinned = qScopeGuard([pinned] { close(pinned); });
    struct stat info{};
    if (fstat(pinned, &info) != 0 || (block ? !S_ISBLK(info.st_mode) || info.st_uid != 0 : !S_ISREG(info.st_mode))) {
        return -1;
    }
    const auto path = QByteArrayLiteral("/proc/self/fd/") + QByteArray::number(pinned);
    return open(path.constData(), O_RDWR | O_CLOEXEC | O_NONBLOCK);
}

int openSource(const QString &source, QStringView aliasDirectory, uid_t caller)
{
    if (!aliasDirectory.isEmpty()) {
        return openPinnedSource(openBlockAlias(source, aliasDirectory), true);
    }
    // File containers require the caller's read and write access. Open a
    // path-only descriptor first so type checking precedes device I/O.
    const gid_t originalGroup = getegid();
    if (caller != 0) {
        const auto *user = getpwuid(caller);
        if (!user || initgroups(user->pw_name, user->pw_gid) != 0 || setegid(user->pw_gid) != 0 || seteuid(caller) != 0
            || prctl(PR_SET_DUMPABLE, 0) != 0) {
            return -1;
        }
    }
    const auto path = QFile::encodeName(source);
    const int fd = openPinnedSource(open(path.constData(), O_PATH | O_CLOEXEC | O_NOFOLLOW), false);
    if (caller != 0 && (seteuid(0) != 0 || setegid(originalGroup) != 0 || setgroups(0, nullptr) != 0
                        || prctl(PR_SET_DUMPABLE, 0) != 0)) {
        _exit(InvalidSource);
    }
    return fd;
}

int unlock(const QByteArray &name, uid_t caller)
{
    QFile input;
    if (!input.open(STDIN_FILENO, QIODevice::ReadOnly)) {
        return InvalidRequest;
    }
    auto request = input.readLine(TcryptRequest::maxSize + 2);
    const auto clearRequest = qScopeGuard([&request] {
        crypt_safe_memzero(request.data(), size_t(request.size()));
    });
    if (request.size() > TcryptRequest::maxSize || !request.endsWith('\n')) {
        return InvalidRequest;
    }
    const auto data = QJsonDocument::fromJson(request).object();
    const auto path = data.value(QStringLiteral("source")).toString();
    const auto aliasDirectory = TcryptRequest::blockAliasDirectory(path);
    auto password = data.value(QStringLiteral("password")).toString().toUtf8();
    const auto clearPassword = qScopeGuard([&password] {
        crypt_safe_memzero(password.data(), size_t(password.size()));
    });
    const auto format = data.value(QStringLiteral("format")).toString();
    const bool detect = format == QLatin1String("auto");
    if (!path.startsWith(u'/') || path.contains(u'\0') || password.isEmpty()
        || (!detect && format != QLatin1String("veracrypt") && format != QLatin1String("truecrypt"))) {
        return InvalidRequest;
    }
    const int fd = openSource(path, aliasDirectory, caller);
    if (fd < 0) {
        return InvalidSource;
    }

    const auto closeSource = qScopeGuard([fd] { close(fd); });
    const QByteArray source = QByteArrayLiteral("/proc/self/fd/") + QByteArray::number(fd);
    crypt_device *context = nullptr;
    const int initialized = crypt_init(&context, source.constData());
    const std::unique_ptr<crypt_device, decltype(&crypt_free)> device(context, crypt_free);
    const auto loadHeader = [&](uint32_t flags) {
        crypt_params_tcrypt parameters{};
        parameters.passphrase = password.constData();
        parameters.passphrase_size = password.size();
        parameters.flags = flags;
        return crypt_load(device.get(), CRYPT_TCRYPT, &parameters);
    };
    bool veraCrypt = format == QLatin1String("veracrypt");
    int loaded = initialized == 0 ? loadHeader(veraCrypt ? CRYPT_TCRYPT_VERA_MODES : CRYPT_TCRYPT_LEGACY_MODES) : initialized;
    if (detect && initialized == 0 && loaded < 0) {
        // VeraCrypt-enabled probing also accepts common TrueCrypt headers.
        // Probe TrueCrypt alone first so a successful open identifies the format.
        veraCrypt = true;
        loaded = loadHeader(CRYPT_TCRYPT_VERA_MODES);
    }
    if (loaded == 0 && !aliasDirectory.isEmpty()) {
        const auto mapping = mappingSysfs(name);
        if (TcryptDevices::isOwnedMapping(mapping, name) && !TcryptDevices::hasBackingDevice(mapping)
            && crypt_deactivate(nullptr, name.constData()) < 0) {
            return LockFailed;
        }
    }
    const int result = loaded == 0 ? crypt_activate_by_volume_key(device.get(), name.constData(), nullptr, 0, 0) : loaded;
    if (result >= 0 && detect) {
        QFile output;
        if (output.open(STDOUT_FILENO, QIODevice::WriteOnly)) {
            output.write(veraCrypt ? QByteArrayLiteral("veracrypt\n") : QByteArrayLiteral("truecrypt\n"));
        }
    }
    return result >= 0 ? Success : UnlockFailed;
}

int lock(const QByteArray &name)
{
    const auto mapping = mappingSysfs(name);
    if (!TcryptDevices::isOwnedMapping(mapping, name)) {
        return crypt_status(nullptr, name.constData()) == CRYPT_INACTIVE ? Success : LockFailed;
    }
    if (!TcryptDevices::hasBackingDevice(mapping)) {
        return crypt_deactivate(nullptr, name.constData()) == 0 ? Success : LockFailed;
    }
    crypt_device *context = nullptr;
    const int initialized = crypt_init_by_name(&context, name.constData());
    const std::unique_ptr<crypt_device, decltype(&crypt_free)> device(context, crypt_free);
    if (initialized < 0) {
        return crypt_status(nullptr, name.constData()) == CRYPT_INACTIVE ? Success : LockFailed;
    }
    const char *type = crypt_get_type(device.get());
    if (!type || QByteArrayView(type) != QByteArrayView(CRYPT_TCRYPT)) {
        return LockFailed;
    }
    return crypt_deactivate(device.get(), name.constData()) == 0 ? Success : LockFailed;
}
}

int main(int argc, char **argv)
{
    if (getuid() != 0 || geteuid() != 0 || argc != 3 || prctl(PR_SET_DUMPABLE, 0) != 0) {
        return InvalidRequest;
    }
    const QByteArray action(argv[1]);
    const QByteArray id(argv[2]);
    const QUuid uuid = QUuid::fromString(id);
    if (uuid.isNull() || uuid.toByteArray(QUuid::WithoutBraces) != id) {
        return InvalidRequest;
    }
    const QByteArray pkexecUid = qgetenv("PKEXEC_UID");
    bool validUid = false;
    const auto caller = pkexecUid.isEmpty() ? qulonglong(getuid()) : pkexecUid.toULongLong(&validUid);
    if ((!pkexecUid.isEmpty() && !validUid) || caller >= std::numeric_limits<uid_t>::max()) {
        return InvalidRequest;
    }
    const QByteArray name = QByteArrayLiteral("winixexplorer-tcrypt-") + QByteArray::number(caller) + '-' + id;
    if (action == "open") {
        return unlock(name, uid_t(caller));
    }
    return action == "close" ? lock(name) : InvalidRequest;
}
