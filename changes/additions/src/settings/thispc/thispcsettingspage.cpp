// SPDX-License-Identifier: GPL-2.0-or-later
#include "thispcsettingspage.h"

#include "winixexplorer_generalsettings.h"
#include "views/thispclocation.h"

#include <KIconButton>
#include <KDesktopFile>
#include <KLocalizedString>
#include <KMessageBox>
#include <KShell>

#include <QCheckBox>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QStandardPaths>

namespace
{
bool opensThisPc(const KDesktopFile &desktop)
{
    const auto group = desktop.desktopGroup();
    if (desktop.hasLinkType()) {
        return QUrl(group.readPathEntry("URL", QString())) == ThisPc::url();
    }
    if (!desktop.hasApplicationType()) {
        return false;
    }
    KShell::Errors error;
    const auto args = KShell::splitArgs(group.readEntry("Exec", QString()), KShell::AbortOnMeta, &error);
    if (error != KShell::NoError || args.isEmpty()) {
        return false;
    }
    const auto program = QFileInfo(args.first()).fileName();
    const bool explorerCommand = program == QLatin1String("winixexplorer") || program == QLatin1String("run-winixexplorer.sh")
        || ((program == QLatin1String("sh") || program == QLatin1String("bash"))
            && args.size() > 1 && QFileInfo(args.at(1)).fileName() == QLatin1String("run-winixexplorer.sh"));
    if (explorerCommand) {
        return args.contains(ThisPc::url().toString());
    }
    // Winix Desktop's independent launcher also works without Explorer.
    // Match its actual command, rather than the user-editable label/filename.
    const bool desktopCommand = program == QLatin1String("winix-desktop")
        || ((program == QLatin1String("python3") || program == QLatin1String("python"))
            && args.size() > 1 && QFileInfo(args.at(1)).fileName() == QLatin1String("winix-desktop"));
    return desktopCommand && args.contains(QStringLiteral("--open-this-pc"));
}

QString desktopEntryString(QString value)
{
    value.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    value.replace(QLatin1Char('\n'), QStringLiteral("\\n"));
    value.replace(QLatin1Char('\r'), QStringLiteral("\\r"));
    value.replace(QLatin1Char('\t'), QStringLiteral("\\t"));
    value.replace(QLatin1Char(' '), QStringLiteral("\\s"));
    return value;
}

QString desktopIconSource()
{
    using namespace WinixExplorer::ThisPcAppearance;
    const QString source = iconForSource(iconSource()).isNull() ? defaultIconSource() : iconSource();
    if (!source.startsWith(QLatin1Char(':'))) {
        return source;
    }
    // Qt resources cannot be read by Plasma or another desktop application.
    // Export the original vector bytes to a persistent, ordinary local file.
    QFile resource(source);
    if (!resource.open(QIODevice::ReadOnly)) {
        return {};
    }
    const auto data = resource.readAll();
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/thispc-icons");
    if (!QDir().mkpath(directory)) {
        return {};
    }
    const QString path = directory + QLatin1Char('/') + QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex())
        + QLatin1Char('.') + QFileInfo(source).suffix();
    QFile existing(path);
    if (existing.open(QIODevice::ReadOnly) && existing.readAll() == data) {
        return path;
    }
    QSaveFile saved(path);
    return saved.open(QIODevice::WriteOnly) && saved.write(data) == data.size() && saved.commit() ? path : QString();
}

QStringList synchronizeDesktopShortcuts()
{
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if (!QDir::isAbsolutePath(directory) || QDir::cleanPath(directory) == QDir::homePath()) {
        return {};
    }
    const auto files = QDir(directory).entryInfoList({QStringLiteral("*.desktop")}, QDir::Files | QDir::NoSymLinks);
    QStringList failures;
    QString icon;
    for (const auto &info : files) {
        const auto path = info.absoluteFilePath();
        const KDesktopFile desktop(path);
        if (!opensThisPc(desktop)) {
            continue;
        }
        if (icon.isEmpty()) {
            icon = desktopIconSource();
        }
        QFile file(path);
        if (icon.isEmpty() || !info.isWritable() || !file.open(QIODevice::ReadOnly)) {
            failures.append(path);
            continue;
        }
        const auto original = file.readAll();
        const auto permissions = file.permissions();
        file.close();
        const auto lines = QString::fromUtf8(original).split(QLatin1Char('\n'));
        QStringList updated;
        bool mainGroup = false;
        for (const auto &line : lines) {
            const auto stripped = line.trimmed();
            if (stripped.startsWith(QLatin1Char('[')) && stripped.endsWith(QLatin1Char(']'))) {
                mainGroup = stripped == QLatin1String("[Desktop Entry]");
                updated.append(line);
                if (mainGroup) {
                    updated.append(QStringLiteral("Name=") + desktopEntryString(ThisPc::name()));
                    updated.append(QStringLiteral("Icon=") + desktopEntryString(icon));
                }
                continue;
            }
            const QString key = line.section(QLatin1Char('='), 0, 0).trimmed();
            const bool presentation = key == QLatin1String("Name") || key == QLatin1String("Icon")
                || key.startsWith(QLatin1String("Name[")) || key.startsWith(QLatin1String("Icon["));
            if (!mainGroup || !line.contains(QLatin1Char('=')) || !presentation) {
                updated.append(line);
            }
        }
        const auto content = updated.join(QLatin1Char('\n')).toUtf8();
        if (content == original) {
            continue;
        }
        QSaveFile saved(path);
        if (!saved.open(QIODevice::WriteOnly) || !saved.setPermissions(permissions)
            || saved.write(content) != content.size() || !saved.commit()) {
            failures.append(path);
        }
    }
    return failures;
}
}

ThisPcSettingsPage::ThisPcSettingsPage(QWidget *parent)
    : SettingsPageBase(parent)
    , m_name(new QLineEdit(this))
    , m_icon(new KIconButton(this))
    , m_showThisPc(new QCheckBox(i18nc("@option:check", "Show this page at the start of the path"), this))
    , m_showRoot(new QCheckBox(i18nc("@option:check", "Show Root (/) at the start of the path"), this))
{
    setObjectName(QStringLiteral("thisPcSettingsPage"));
    m_name->setObjectName(QStringLiteral("thisPcName"));
    m_name->setClearButtonEnabled(true);
    m_name->setPlaceholderText(WinixExplorer::ThisPcAppearance::defaultName());
    m_icon->setObjectName(QStringLiteral("thisPcIcon"));
    m_icon->setIconType(KIconLoader::NoGroup, KIconLoader::Any);
    m_icon->setIconSize(48);
    m_icon->setButtonIconSize(32);
    m_icon->setAccessibleName(i18nc("@action:button", "Choose icon"));
    m_icon->setToolTip(i18nc("@info:tooltip", "Choose a theme icon or an image file"));
    auto *reset = new QPushButton(i18nc("@action:button", "Restore Default Name and Icon"), this);
    reset->setObjectName(QStringLiteral("restoreThisPcAppearance"));
    m_showThisPc->setObjectName(QStringLiteral("showThisPcInBreadcrumb"));
    m_showRoot->setObjectName(QStringLiteral("showRootInBreadcrumb"));

    auto *layout = new QFormLayout(this);
    layout->addRow(i18nc("@label:textbox", "Name:"), m_name);
    auto *iconRow = new QHBoxLayout;
    iconRow->addWidget(m_icon);
    iconRow->addWidget(reset);
    iconRow->addStretch();
    layout->addRow(i18nc("@label", "Icon:"), iconRow);
    layout->addRow(i18nc("@title:group", "Location bar:"), m_showThisPc);
    layout->addRow(QString(), m_showRoot);
    auto *description = new QLabel(i18nc("@info", "These options apply when the location bar is not being edited. "
                                                "The current location always remains visible, even when both options are off. "
                                                "Editing always shows the real address."), this);
    description->setWordWrap(true);
    layout->addRow(QString(), description);

    loadSettings();
    connect(m_name, &QLineEdit::textChanged, this, &SettingsPageBase::changed);
    connect(m_icon, &KIconButton::iconChanged, this, &ThisPcSettingsPage::setDraftIcon);
    connect(reset, &QPushButton::clicked, this, &ThisPcSettingsPage::restoreAppearanceDefaults);
    connect(m_showThisPc, &QCheckBox::toggled, this, &SettingsPageBase::changed);
    connect(m_showRoot, &QCheckBox::toggled, this, &SettingsPageBase::changed);
}

void ThisPcSettingsPage::loadSettings()
{
    m_name->setText(ThisPc::name());
    m_iconSource = WinixExplorer::ThisPcAppearance::iconSource();
    m_icon->setIcon(m_iconSource);
    m_showThisPc->setChecked(GeneralSettings::showThisPcInBreadcrumb());
    m_showRoot->setChecked(GeneralSettings::showRootInBreadcrumb());
}

void ThisPcSettingsPage::applySettings()
{
    // Initialize the observer before writing so even a settings-only caller
    // gets an immediate local notification. Notify also reaches other processes.
    auto *appearance = ThisPc::Appearance::instance();
    const QString previousName = ThisPc::name();
    const QString previousIcon = WinixExplorer::ThisPcAppearance::iconSource();
    GeneralSettings::setShowThisPcInBreadcrumb(m_showThisPc->isChecked());
    GeneralSettings::setShowRootInBreadcrumb(m_showRoot->isChecked());
    GeneralSettings::self()->save();
    auto group = WinixExplorer::ThisPcAppearance::config();
    const QString name = m_name->text().trimmed();
    if (name.isEmpty() || name == WinixExplorer::ThisPcAppearance::defaultName()) {
        group.deleteEntry("Name", KConfig::Notify);
    } else {
        group.writeEntry("Name", name, KConfig::Notify);
    }
    if (m_iconSource == WinixExplorer::ThisPcAppearance::defaultIconSource()) {
        group.deleteEntry("Icon", KConfig::Notify);
    } else {
        group.writeEntry("Icon", m_iconSource, KConfig::Notify);
    }
    group.sync();
    appearance->refresh();
    m_name->setText(ThisPc::name());
    if (previousName != ThisPc::name() || previousIcon != WinixExplorer::ThisPcAppearance::iconSource()) {
        const auto failures = synchronizeDesktopShortcuts();
        if (!failures.isEmpty()) {
            KMessageBox::detailedError(this, i18nc("@info", "The name and icon were saved, but some desktop shortcuts could not be updated."),
                                      failures.join(QLatin1Char('\n')));
        }
    }
}

void ThisPcSettingsPage::restoreDefaults()
{
    GeneralSettings::self()->useDefaults(true);
    loadSettings();
    GeneralSettings::self()->useDefaults(false);
    restoreAppearanceDefaults();
}

void ThisPcSettingsPage::restoreAppearanceDefaults()
{
    m_name->setText(WinixExplorer::ThisPcAppearance::defaultName());
    m_iconSource = WinixExplorer::ThisPcAppearance::defaultIconSource();
    m_icon->setIcon(m_iconSource);
    Q_EMIT changed();
}

void ThisPcSettingsPage::setDraftIcon(const QString &source)
{
    if (source == m_iconSource) {
        return;
    }
    using namespace WinixExplorer::ThisPcAppearance;
    QString selected = source;
    if (QDir::isAbsolutePath(source)) {
        QFile file(source);
        const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/thispc-icons");
        if (!file.open(QIODevice::ReadOnly) || !QDir().mkpath(directory)) {
            m_icon->setIcon(m_iconSource);
            KMessageBox::error(this, i18nc("@info", "Could not save the selected icon."));
            return;
        }
        const QByteArray data = file.readAll();
        selected = directory + QLatin1Char('/') + QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex())
            + QLatin1Char('.') + QFileInfo(source).suffix();
        QSaveFile saved(selected);
        if (iconForSource(source).isNull() || !saved.open(QIODevice::WriteOnly) || saved.write(data) != data.size() || !saved.commit()) {
            m_icon->setIcon(m_iconSource);
            KMessageBox::error(this, i18nc("@info", "Could not save the selected icon."));
            return;
        }
    }
    m_iconSource = selected;
    m_icon->setIcon(selected);
    Q_EMIT changed();
}

#include "moc_thispcsettingspage.cpp"
