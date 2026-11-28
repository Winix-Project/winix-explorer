// SPDX-License-Identifier: GPL-2.0-or-later
#include "settingspage.h"
#include "tabpreferences.h"
#include "runtime.h"
#include <QComboBox>

#include <KConfigGroup>
#include <KContextualHelpButton>
#include <KLocalizedString>
#include <KSharedConfig>

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

namespace
{
KSharedConfig::Ptr config()
{
    return KSharedConfig::openConfig(QStringLiteral("winixexplorerrc"));
}
}

bool ExplorerExperience::selectionModeDisabled()
{
    return KConfigGroup(config(), QStringLiteral("ExplorerExperience")).readEntry("DisableSelectionMode", true);
}

bool ExplorerExperience::altDoubleClickPropertiesEnabled()
{
    return KConfigGroup(config(), QStringLiteral("ExplorerExperience")).readEntry("AltDoubleClickProperties", true);
}

bool ExplorerExperience::fullIconSelectionEnabled()
{
    return KConfigGroup(config(), QStringLiteral("ExplorerExperience")).readEntry("FullIconSelection", true);
}

bool ExplorerExperience::autoNameSameFolderCopies()
{
    return KConfigGroup(config(), QStringLiteral("ExplorerExperience")).readEntry("AutoNameSameFolderCopies", true);
}

bool ExplorerExperience::createItemsWithoutNamingDialog()
{
    return KConfigGroup(config(), QStringLiteral("ExplorerExperience")).readEntry("CreateItemsWithoutNamingDialog", true);
}

ExplorerExperience::SettingsPage::SettingsPage(QWidget *parent)
    : QWidget(parent)
    , m_colorMode(new QComboBox(this))
    , m_savedColorMode(WinixExplorer::Colors::mode())
    , m_disableSelectionMode(new QCheckBox(i18ndc("winixexplorer-experience", "@option:check", "Disable Selection Mode"), this))
    , m_altDoubleClickProperties(new QCheckBox(i18ndc("winixexplorer-experience", "@option:check", "Open Properties with Alt + double-click"), this))
    , m_fullIconSelection(new QCheckBox(i18ndc("winixexplorer-experience", "@option:check", "Full item selection background"), this))
    , m_underlineActiveFolderTab(new QCheckBox(i18ndc("winixexplorer-experience", "@option:check", "Underline active folder tab"), this))
    , m_windowsTitleBar(new QCheckBox(i18ndc("winixexplorer-experience", "@option:check", "Use Winix-style"), this))
    , m_autoNameSameFolderCopies(new QCheckBox(i18ndc("winixexplorer-experience", "@option:check", "Automatically name copies in the same folder"), this))
    , m_createItemsWithoutNamingDialog(new QCheckBox(i18ndc("winixexplorer-experience", "@option:check", "Create new items without a naming dialog"), this))
    , m_error(new QLabel(this))
    , m_savedDisabled(selectionModeDisabled())
    , m_savedAutoNameSameFolderCopies(autoNameSameFolderCopies())
    , m_savedAltDoubleClickProperties(altDoubleClickPropertiesEnabled())
    , m_savedFullIconSelection(fullIconSelectionEnabled())
    , m_savedUnderlineActiveFolderTab(underlineActiveFolderTab())
    , m_savedWindowsTitleBar(KConfigGroup(config(), QStringLiteral("ExplorerExperience")).readEntry("WindowsStyleTitleBar", true))
    , m_savedCreateItemsWithoutNamingDialog(createItemsWithoutNamingDialog())
{
    setObjectName(QStringLiteral("experienceSettingsPage"));
    m_disableSelectionMode->setObjectName(QStringLiteral("disableSelectionMode"));
    m_disableSelectionMode->setChecked(m_savedDisabled);
    auto *layout = new QVBoxLayout(this);
    auto *colorRow = new QHBoxLayout;
    auto *colorLabel = new QLabel(i18ndc("winixexplorer-experience", "@label:listbox", "Interface colors:"), this);
    m_colorMode->setObjectName(QStringLiteral("experienceColorMode"));
    m_colorMode->addItem(i18ndc("winixexplorer-experience", "@item:inlistbox", "Dark"), QStringLiteral("Dark"));
    m_colorMode->addItem(i18ndc("winixexplorer-experience", "@item:inlistbox", "System"), QStringLiteral("System"));
    m_colorMode->setCurrentIndex(m_colorMode->findData(m_savedColorMode));
    colorLabel->setBuddy(m_colorMode);
    colorRow->addWidget(colorLabel);
    colorRow->addWidget(m_colorMode);
    auto *colorHelp = new KContextualHelpButton(
        i18ndc("winixexplorer-experience", "@info", "Dark keeps Winix Explorer's own dark colors for backgrounds, text, menus and controls. "
        "System follows your desktop colors without custom color overrides. The choice also applies to Winix Copy. "
        "Changes take effect when you click Apply or OK."), m_colorMode, this);
    colorHelp->setObjectName(QStringLiteral("experienceColorModeHelp"));
    colorHelp->setAccessibleName(i18ndc("winixexplorer-experience", "@info:accessibility", "About interface colors"));
    colorRow->addWidget(colorHelp); colorRow->addStretch(); layout->addLayout(colorRow);
    connect(m_colorMode, &QComboBox::currentIndexChanged, this, [this] { m_error->hide(); Q_EMIT changed(); });
    m_windowsTitleBar->setObjectName(QStringLiteral("windowsStyleTitleBar"));
    m_windowsTitleBar->setChecked(m_savedWindowsTitleBar);
    auto *titleRow = new QHBoxLayout;
    titleRow->addWidget(m_windowsTitleBar);
    auto *titleHelp = new KContextualHelpButton(
        i18ndc("winixexplorer-experience", "@info",
            "Use a compact Winix-style title bar with matching colors and minimize, maximize, restore and close buttons. "
            "Uncheck this to use your desktop's title bar. The window can still be moved, resized and maximized. "
            "Changes take effect when you click Apply or OK. Winix Copy has its own independent option."), m_windowsTitleBar, this);
    titleHelp->setObjectName(QStringLiteral("windowsStyleTitleBarHelp"));
    titleHelp->setAccessibleName(i18ndc("winixexplorer-experience", "@info:accessibility", "About the Winix-style title bar"));
    titleRow->addWidget(titleHelp);
    titleRow->addStretch();
    layout->addLayout(titleRow);
    m_underlineActiveFolderTab->setObjectName(QStringLiteral("underlineActiveFolderTab"));
    m_underlineActiveFolderTab->setChecked(m_savedUnderlineActiveFolderTab);
    auto *tabsRow = new QHBoxLayout;
    tabsRow->addWidget(m_underlineActiveFolderTab);
    auto *tabsHelp = new KContextualHelpButton(
        i18ndc("winixexplorer-experience", "@info",
            "Mark the active folder tab with a thin blue underline and a rounded frame with equally thin top and side edges. "
            "System colors use the desktop's highlight color.\n\n"
            "Uncheck this to restore the usual tab frame and its thicker top highlight, without the blue underline. The thin divider below the tab strip stays the same. "
            "Changes take effect when you click Apply or OK."), m_underlineActiveFolderTab, this);
    tabsHelp->setObjectName(QStringLiteral("underlineActiveFolderTabHelp"));
    tabsHelp->setAccessibleName(i18ndc("winixexplorer-experience", "@info:accessibility", "About the active folder tab underline"));
    tabsRow->addWidget(tabsHelp);
    tabsRow->addStretch();
    layout->addLayout(tabsRow);
    auto *row = new QHBoxLayout;
    row->addWidget(m_disableSelectionMode);
    const auto description = i18ndc("winixexplorer-experience", "@info",
        "Selection Mode shows bars above and below the file view to help you select files before choosing an action. "
        "It can open when you press Copy, Cut, Rename or Delete without selecting a file first, or when you press Space.\n\n"
        "Keep this checked to disable Selection Mode. Select files normally before using file commands. "
        "Uncheck it to restore Selection Mode. Changes take effect when you click Apply or OK.");
    auto *help = new KContextualHelpButton(description, m_disableSelectionMode, this);
    help->setObjectName(QStringLiteral("disableSelectionModeHelp"));
    help->setAccessibleName(i18ndc("winixexplorer-experience", "@info:accessibility", "About Selection Mode"));
    row->addWidget(help);
    row->addStretch();
    layout->addLayout(row);
    m_altDoubleClickProperties->setObjectName(QStringLiteral("altDoubleClickProperties"));
    m_altDoubleClickProperties->setChecked(m_savedAltDoubleClickProperties);
    auto *propertiesRow = new QHBoxLayout;
    propertiesRow->addWidget(m_altDoubleClickProperties);
    auto *propertiesHelp = new KContextualHelpButton(
        i18ndc("winixexplorer-experience", "@info",
            "Hold Alt and double-click a file or folder with the left mouse button to open its Properties. "
            "With single-click activation, the first Alt-click does not open the item.\n\n"
            "Uncheck this to restore the usual Winix Explorer click behavior. "
            "Changes take effect when you click Apply or OK."), m_altDoubleClickProperties, this);
    propertiesHelp->setObjectName(QStringLiteral("altDoubleClickPropertiesHelp"));
    propertiesHelp->setAccessibleName(i18ndc("winixexplorer-experience", "@info:accessibility", "About Alt + double-click Properties"));
    propertiesRow->addWidget(propertiesHelp);
    propertiesRow->addStretch();
    layout->addLayout(propertiesRow);
    m_fullIconSelection->setObjectName(QStringLiteral("fullIconSelection"));
    m_fullIconSelection->setChecked(m_savedFullIconSelection);
    auto *selectionRow = new QHBoxLayout;
    selectionRow->addWidget(m_fullIconSelection);
    auto *selectionHelp = new KContextualHelpButton(
        i18ndc("winixexplorer-experience", "@info",
            "Highlight the icon, name and surrounding space together in Extra large, Large, Medium and Small icons. "
            "Icons and thumbnails keep their original colors.\n\n"
            "Uncheck this to restore Winix Explorer's original selection appearance and icon tint. Other layouts keep their existing appearance. "
            "Changes take effect when you click Apply or OK."), m_fullIconSelection, this);
    selectionHelp->setObjectName(QStringLiteral("fullIconSelectionHelp"));
    selectionHelp->setAccessibleName(i18ndc("winixexplorer-experience", "@info:accessibility", "About the full item selection background"));
    selectionRow->addWidget(selectionHelp);
    selectionRow->addStretch();
    layout->addLayout(selectionRow);
    m_autoNameSameFolderCopies->setObjectName(QStringLiteral("autoNameSameFolderCopies"));
    m_autoNameSameFolderCopies->setChecked(m_savedAutoNameSameFolderCopies);
    auto *copyRow = new QHBoxLayout;
    copyRow->addWidget(m_autoNameSameFolderCopies);
    const auto copyDescription = i18ndc("winixexplorer-experience", "@info",
        "When you paste copied files or folders into the same folder, create separate copies automatically with names such as "
        "Report - Copy.txt and Report - Copy (2).txt.\n\n"
        "Uncheck this to restore Winix Explorer's rename dialog for these copies. "
        "Moving items and conflicts between different folders keep their usual behavior. "
        "Changes affect new paste operations after you click Apply or OK.");
    auto *copyHelp = new KContextualHelpButton(copyDescription, m_autoNameSameFolderCopies, this);
    copyHelp->setObjectName(QStringLiteral("autoNameSameFolderCopiesHelp"));
    copyHelp->setAccessibleName(i18ndc("winixexplorer-experience", "@info:accessibility", "About automatic copy names"));
    copyRow->addWidget(copyHelp);
    copyRow->addStretch();
    layout->addLayout(copyRow);
    m_createItemsWithoutNamingDialog->setObjectName(QStringLiteral("createItemsWithoutNamingDialog"));
    m_createItemsWithoutNamingDialog->setChecked(m_savedCreateItemsWithoutNamingDialog);
    auto *creationRow = new QHBoxLayout;
    creationRow->addWidget(m_createItemsWithoutNamingDialog);
    auto *creationHelp = new KContextualHelpButton(
        i18ndc("winixexplorer-experience", "@info",
            "Create folders and document templates immediately with an available default name, then edit the name in the file view. "
            "The file extension is kept outside the initial name selection.\n\n"
            "Uncheck this to show the usual naming dialog before creating an item. "
            "Changes affect new items after you click Apply or OK."), m_createItemsWithoutNamingDialog, this);
    creationHelp->setObjectName(QStringLiteral("createItemsWithoutNamingDialogHelp"));
    creationHelp->setAccessibleName(i18ndc("winixexplorer-experience", "@info:accessibility", "About creating new items without a naming dialog"));
    creationRow->addWidget(creationHelp);
    creationRow->addStretch();
    layout->addLayout(creationRow);
    m_error->setObjectName(QStringLiteral("experienceSettingsError"));
    m_error->setTextFormat(Qt::PlainText);
    m_error->setWordWrap(true);
    m_error->hide();
    layout->addWidget(m_error);
    layout->addStretch();
    for (auto *option : {m_windowsTitleBar, m_disableSelectionMode, m_altDoubleClickProperties, m_fullIconSelection, m_underlineActiveFolderTab, m_autoNameSameFolderCopies, m_createItemsWithoutNamingDialog}) {
        connect(option, &QCheckBox::toggled, this, [this] {
            m_error->hide();
            Q_EMIT changed();
        });
    }
}

bool ExplorerExperience::SettingsPage::applySettings()
{
    const bool titleBarChanged = m_windowsTitleBar->isChecked() != m_savedWindowsTitleBar;
    const bool colorModeChanged = m_colorMode->currentData().toString() != m_savedColorMode;
    const bool copyNamingChanged = m_autoNameSameFolderCopies->isChecked() != m_savedAutoNameSameFolderCopies;
    const bool selectionChanged = m_disableSelectionMode->isChecked() != m_savedDisabled;
    const bool propertiesChanged = m_altDoubleClickProperties->isChecked() != m_savedAltDoubleClickProperties;
    const bool fullIconSelectionChanged = m_fullIconSelection->isChecked() != m_savedFullIconSelection;
    const bool tabUnderlineChanged = m_underlineActiveFolderTab->isChecked() != m_savedUnderlineActiveFolderTab;
    const bool creationNamingChanged = m_createItemsWithoutNamingDialog->isChecked() != m_savedCreateItemsWithoutNamingDialog;
    if (!titleBarChanged && !copyNamingChanged && !selectionChanged && !propertiesChanged && !fullIconSelectionChanged && !tabUnderlineChanged && !creationNamingChanged && !colorModeChanged) {
        return true;
    }
    const auto settings = config();
    const auto fail = [this] {
        m_error->setText(i18ndc("winixexplorer-experience", "@info", "Could not save Experience settings. Check that your configuration folder is writable and try again."));
        m_error->show();
        return false;
    };
    if (!settings->isConfigWritable(false)) {
        return fail();
    }
    if (colorModeChanged && !WinixExplorer::Colors::saveMode(m_colorMode->currentData().toString())) return fail();
    KConfigGroup group(settings, QStringLiteral("ExplorerExperience"));
    const bool hadTitleBar = group.hasKey("WindowsStyleTitleBar");
    const bool previousTitleBar = group.readEntry("WindowsStyleTitleBar", true);
    const bool hadEntry = group.hasKey("DisableSelectionMode");
    const bool previous = group.readEntry("DisableSelectionMode", true);
    const bool hadCopyNaming = group.hasKey("AutoNameSameFolderCopies");
    const bool previousCopyNaming = group.readEntry("AutoNameSameFolderCopies", true);
    const bool hadPropertiesEntry = group.hasKey("AltDoubleClickProperties");
    const bool previousProperties = group.readEntry("AltDoubleClickProperties", true);
    const bool hadFullIconSelectionEntry = group.hasKey("FullIconSelection");
    const bool previousFullIconSelection = group.readEntry("FullIconSelection", true);
    const bool hadTabUnderline = group.hasKey("UnderlineActiveFolderTab");
    const bool previousTabUnderline = group.readEntry("UnderlineActiveFolderTab", true);
    const bool hadCreationNaming = group.hasKey("CreateItemsWithoutNamingDialog");
    const bool previousCreationNaming = group.readEntry("CreateItemsWithoutNamingDialog", true);
    if (titleBarChanged) {
        group.writeEntry("WindowsStyleTitleBar", m_windowsTitleBar->isChecked(), KConfig::Notify);
    }
    if (selectionChanged) {
        group.writeEntry("DisableSelectionMode", m_disableSelectionMode->isChecked(), KConfig::Notify);
    }
    if (propertiesChanged) {
        group.writeEntry("AltDoubleClickProperties", m_altDoubleClickProperties->isChecked(), KConfig::Notify);
    }
    if (fullIconSelectionChanged) {
        group.writeEntry("FullIconSelection", m_fullIconSelection->isChecked(), KConfig::Notify);
    }
    if (tabUnderlineChanged) {
        group.writeEntry("UnderlineActiveFolderTab", m_underlineActiveFolderTab->isChecked(), KConfig::Notify);
    }
    if (copyNamingChanged) {
        group.writeEntry("AutoNameSameFolderCopies", m_autoNameSameFolderCopies->isChecked(), KConfig::Notify);
    }
    if (creationNamingChanged) {
        group.writeEntry("CreateItemsWithoutNamingDialog", m_createItemsWithoutNamingDialog->isChecked(), KConfig::Notify);
    }
    if (!group.sync()) {
        if (colorModeChanged) WinixExplorer::Colors::saveMode(m_savedColorMode);
        if (titleBarChanged) {
            if (hadTitleBar) group.writeEntry("WindowsStyleTitleBar", previousTitleBar);
            else group.deleteEntry("WindowsStyleTitleBar");
        }
        if (selectionChanged) {
            if (hadEntry) {
                group.writeEntry("DisableSelectionMode", previous);
            } else {
                group.deleteEntry("DisableSelectionMode");
            }
        }
        if (propertiesChanged) {
            if (hadPropertiesEntry) {
                group.writeEntry("AltDoubleClickProperties", previousProperties);
            } else {
                group.deleteEntry("AltDoubleClickProperties");
            }
        }
        if (fullIconSelectionChanged) {
            if (hadFullIconSelectionEntry) {
                group.writeEntry("FullIconSelection", previousFullIconSelection);
            } else {
                group.deleteEntry("FullIconSelection");
            }
        }
        if (tabUnderlineChanged) {
            if (hadTabUnderline) {
                group.writeEntry("UnderlineActiveFolderTab", previousTabUnderline);
            } else {
                group.deleteEntry("UnderlineActiveFolderTab");
            }
        }
        if (copyNamingChanged) {
            if (hadCopyNaming) {
                group.writeEntry("AutoNameSameFolderCopies", previousCopyNaming);
            } else {
                group.deleteEntry("AutoNameSameFolderCopies");
            }
        }
        if (creationNamingChanged) {
            if (hadCreationNaming) {
                group.writeEntry("CreateItemsWithoutNamingDialog", previousCreationNaming);
            } else {
                group.deleteEntry("CreateItemsWithoutNamingDialog");
            }
        }
        return fail();
    }
    m_savedWindowsTitleBar = m_windowsTitleBar->isChecked();
    m_savedColorMode = m_colorMode->currentData().toString();
    m_savedDisabled = m_disableSelectionMode->isChecked();
    m_savedAutoNameSameFolderCopies = m_autoNameSameFolderCopies->isChecked();
    m_savedAltDoubleClickProperties = m_altDoubleClickProperties->isChecked();
    m_savedFullIconSelection = m_fullIconSelection->isChecked();
    m_savedUnderlineActiveFolderTab = m_underlineActiveFolderTab->isChecked();
    m_savedCreateItemsWithoutNamingDialog = m_createItemsWithoutNamingDialog->isChecked();
    m_error->hide();
    return true;
}

void ExplorerExperience::SettingsPage::restoreDefaults()
{
    m_windowsTitleBar->setChecked(true);
    m_colorMode->setCurrentIndex(0);
    m_autoNameSameFolderCopies->setChecked(true);
    m_disableSelectionMode->setChecked(true);
    m_altDoubleClickProperties->setChecked(true);
    m_fullIconSelection->setChecked(true);
    m_underlineActiveFolderTab->setChecked(true);
    m_createItemsWithoutNamingDialog->setChecked(true);
}
