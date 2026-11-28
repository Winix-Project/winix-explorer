// SPDX-License-Identifier: GPL-2.0-or-later

#include "checksumspane.h"
#include "windowtitlebar.h"
#include "runtime.h"
#include "explorerexperienceplugin.h"
#include "scrollbarstyle.h"
#include "settingspage.h"
#include "experiencesettingsplugin.h"
#include "samefolderpaste.h"
#include "samefolderpasteplugin.h"

#include <QFontMetrics>
#include <QGridLayout>
#include <QLabel>

class ExplorerExperiencePlugin final : public QObject,
                                       public WinixExplorer::ExplorerExperiencePlugin,
                                       public WinixExplorer::DetailsPaneStyle,
                                       public WinixExplorer::DetailsPaneChecksums,
                                       public WinixExplorer::NewItemNaming,
                                       public WinixExplorer::SameFolderPaste,
                                       public WinixExplorer::SelectionModePolicy,
                                       public WinixExplorer::ItemActivationPolicy,
                                       public WinixExplorer::IconSelectionStyle,
                                       public WinixExplorer::WindowTitleBar,
                                       public WinixExplorer::ExperienceSettingsPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID WINIXEXPLORER_EXPLORER_EXPERIENCE_IID FILE "explorer-experience.json")
    Q_INTERFACES(WinixExplorer::ExplorerExperiencePlugin WinixExplorer::DetailsPaneStyle WinixExplorer::DetailsPaneChecksums WinixExplorer::NewItemNaming WinixExplorer::SameFolderPaste
                 WinixExplorer::SelectionModePolicy WinixExplorer::ItemActivationPolicy WinixExplorer::IconSelectionStyle WinixExplorer::WindowTitleBar WinixExplorer::ExperienceSettingsPlugin)

public:
    ExplorerExperiencePlugin() { WinixExplorer::Colors::initialize(); }

    void installWindowTitleBar(QMainWindow *window) const override
    {
        ExplorerExperience::installWindowTitleBar(window);
    }

    bool usesFullIconSelection() const override
    {
        return ExplorerExperience::fullIconSelectionEnabled();
    }

    void configurePasteCopyJob(KIO::CopyJob &job, QWidget *window) const override
    {
        if (ExplorerExperience::autoNameSameFolderCopies()) {
            ExplorerExperience::configureSameFolderPaste(job, window);
        }
    }

    bool usesInlineNewItemNaming() const override
    {
        return ExplorerExperience::createItemsWithoutNamingDialog();
    }

    bool showFileItemFocusIndicator() const override
    {
        return false;
    }

    QStyle *createScrollBarStyle(QStyle *baseStyle, ScrollBarTarget target) const override
    {
        return ExplorerExperience::createScrollBarStyle(baseStyle, target);
    }

    bool usesWindowStatusBar() const override
    {
        return true;
    }

    bool usesAltDoubleClickForProperties() const override
    {
        return ExplorerExperience::altDoubleClickPropertiesEnabled();
    }

    bool allowsSelectionMode() const override
    {
        return !ExplorerExperience::selectionModeDisabled();
    }

    QWidget *createSettingsWidget(QWidget *parent, std::function<void()> changed) const override
    {
        auto *page = new ExplorerExperience::SettingsPage(parent);
        connect(page, &ExplorerExperience::SettingsPage::changed, page, std::move(changed));
        return page;
    }

    QIcon settingsIcon() const override
    {
        return QIcon::fromTheme(QStringLiteral("preferences-desktop"));
    }

    bool applySettings(QWidget *widget) const override
    {
        auto *page = qobject_cast<ExplorerExperience::SettingsPage *>(widget);
        return page && page->applySettings();
    }

    void restoreDefaults(QWidget *widget) const override
    {
        if (auto *page = qobject_cast<ExplorerExperience::SettingsPage *>(widget)) {
            page->restoreDefaults();
        }
    }

    void alignDetailsPaneLabels(QLabel &name, QLabel &configurationLabel) const override
    {
        const auto left = Qt::AlignLeft | Qt::AlignAbsolute;
        name.setAlignment(left | Qt::AlignVCenter);
        configurationLabel.setAlignment(left | Qt::AlignVCenter);
    }

    void alignDetailsPaneProperties(QWidget &properties) const override
    {
        auto *grid = qobject_cast<QGridLayout *>(properties.layout());
        if (!grid) {
            return;
        }

        properties.setLayoutDirection(Qt::LeftToRight);
        const auto left = Qt::AlignLeft | Qt::AlignAbsolute;
        int labelColumn = -1;
        for (int index = 0; index < grid->count(); ++index) {
            auto *item = grid->itemAt(index);
            if (!item->widget()) {
                continue;
            }

            item->setAlignment((item->alignment() & ~Qt::AlignHorizontal_Mask) | left);
            if (auto *label = qobject_cast<QLabel *>(item->widget())) {
                label->setAlignment((label->alignment() & ~Qt::AlignHorizontal_Mask) | left);
                if (label->objectName().startsWith(QLatin1String("L_"))) {
                    int row, rowSpan, columnSpan;
                    grid->getItemPosition(index, &row, &labelColumn, &rowSpan, &columnSpan);
                    label->setSizePolicy(QSizePolicy::Preferred, label->sizePolicy().verticalPolicy());
                }
            }
        }

        if (labelColumn >= 0) {
            // Configuration mode adds a checkbox column before the labels.
            grid->setHorizontalSpacing(0);
            const int gapColumn = labelColumn + 1;
            const int valueColumn = gapColumn + 1;
            const int gapWidth = properties.fontMetrics().horizontalAdvance(QStringLiteral("    "));
            for (int column = 0; column < grid->columnCount(); ++column) {
                grid->setColumnMinimumWidth(column, column == gapColumn ? gapWidth : 0);
                grid->setColumnStretch(column, column == valueColumn ? 1 : 0);
            }
        }
        grid->invalidate();
    }

    QWidget *createChecksumsPane(const KFileItem &item, QWidget *parent) const override
    {
        return ExplorerExperience::createChecksumsPane(item, parent);
    }
};

#include "explorerexperienceplugin.moc"
