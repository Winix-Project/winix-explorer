// SPDX-License-Identifier: GPL-2.0-or-later
#include "recyclebintranslations.h"

#include <KLocalizedString>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QLocale>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtEndian>
#include <clocale>

namespace
{
bool initializeMessageLocaleEnabled = false;

void initializeMessageLocale()
{
    if (!initializeMessageLocaleEnabled) {
        return;
    }
    // Qt initializes the C locale in QCoreApplication's constructor. Run after
    // that step: gettext suppresses LANGUAGE while LC_MESSAGES is C/POSIX.
    // Change only this process's message category, leaving formatting and the
    // environment of launched applications untouched.
    const QByteArray current = std::setlocale(LC_MESSAGES, nullptr);
    const auto base = current.split('.').first().split('@').first();
    if (base != "C" && base != "POSIX") {
        return;
    }
    const auto languages = qEnvironmentVariable("LANGUAGE").split(QLatin1Char(':'), Qt::SkipEmptyParts);
    for (const auto &language : languages) {
        const QLocale locale(language);
        if (locale.language() == QLocale::C) {
            continue;
        }
        const auto name = locale.name().toLatin1();
        const QByteArray utf8Name = name + ".UTF-8";
        if (std::setlocale(LC_MESSAGES, utf8Name.constData()) || std::setlocale(LC_MESSAGES, name.constData())) {
            return;
        }
    }
}

Q_COREAPP_STARTUP_FUNCTION(initializeMessageLocale)
}

namespace WinixExplorer::RecycleBin
{
QByteArray rewriteCatalog(const QByteArray &catalog)
{
    if (catalog.size() < 28) {
        return {};
    }
    const auto *bytes = reinterpret_cast<const uchar *>(catalog.constData());
    const auto magic = qFromLittleEndian<quint32>(bytes);
    if (magic != 0x950412de && magic != 0xde120495) {
        return {};
    }
    const auto word = [bytes, magic](qsizetype offset) {
        return magic == 0x950412de ? qFromLittleEndian<quint32>(bytes + offset) : qFromBigEndian<quint32>(bytes + offset);
    };
    const auto count = word(8);
    const auto original = word(12);
    const auto translated = word(16);
    if (word(4) != 0 || quint64(count) * 16 + 28 > quint64(catalog.size())
        || quint64(original) + quint64(count) * 8 > quint64(catalog.size())
        || quint64(translated) + quint64(count) * 8 > quint64(catalog.size())) {
        return {};
    }

    QByteArray result(28 + qsizetype(count) * 16, '\0');
    const auto put = [&result](qsizetype offset, quint32 value) {
        qToLittleEndian(value, reinterpret_cast<uchar *>(result.data()) + offset);
    };
    put(0, 0x950412de);
    put(8, count);
    put(12, 28);
    put(16, 28 + count * 8);
    // GNU gettext accepts a sorted string table without a hash table.
    for (quint32 index = 0; index < count; ++index) {
        for (bool translation : {false, true}) {
            const auto entry = qsizetype(translation ? translated : original) + qsizetype(index) * 8;
            const auto length = word(entry);
            const auto offset = word(entry + 4);
            if (quint64(offset) + length >= quint64(catalog.size()) || catalog.at(qsizetype(offset) + length) != '\0') {
                return {};
            }
            auto message = catalog.mid(offset, length);
            if (translation && index != 0) {
                message.replace("Wastebin", "Recycle Bin");
                message.replace("wastebin", "Recycle Bin");
                message.replace("WASTEBIN", "Recycle Bin");
            }
            const auto target = 28 + (translation ? qsizetype(count) * 8 : 0) + qsizetype(index) * 8;
            put(target, quint32(message.size()));
            put(target + 4, quint32(result.size()));
            result.append(message);
            result.append('\0');
        }
    }
    return result;
}

void initializeTranslations()
{
    initializeMessageLocaleEnabled = true;
    if (QCoreApplication::instance()) {
        initializeMessageLocale();
    }

    static QTemporaryDir directory(QDir::tempPath() + QStringLiteral("/winixexplorer-locale-XXXXXX"));
    static const bool initialized = [] {
        if (!directory.isValid()) {
            return false;
        }
        const QString relative = QStringLiteral("en_GB/LC_MESSAGES/");
        if (!QDir(directory.path()).mkpath(relative)) {
            return false;
        }
        for (const QByteArray &domain : {QByteArrayLiteral("kio6"), QByteArrayLiteral("kconfigwidgets6"), QByteArrayLiteral("kio-extras_kcms")}) {
            const QString name = relative + QString::fromLatin1(domain) + QStringLiteral(".mo");
            const QString source = QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("locale/") + name);
            QFile input(source);
            if (!input.open(QIODevice::ReadOnly)) {
                continue;
            }
            const auto rewritten = rewriteCatalog(input.readAll());
            if (rewritten.isEmpty()) {
                continue;
            }
            QFile output(directory.filePath(name));
            if (!output.open(QIODevice::WriteOnly) || output.write(rewritten) != rewritten.size() || !output.flush()) {
                continue;
            }
            output.close();
            KLocalizedString::addDomainLocaleDir(domain, directory.path());
        }
        return true;
    }();
    Q_UNUSED(initialized);
}
}
