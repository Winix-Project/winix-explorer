// SPDX-License-Identifier: GPL-2.0-or-later

#include "explorerexperiencehost.h"
#include "explorerexperienceplugin.h"
#include "experiencesettingsplugin.h"
#include "samefolderpasteplugin.h"
#include "samefolderpastehost.h"

#include <KPluginMetaData>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPluginLoader>

namespace
{
const QObject *pluginObject()
{
    static const auto *const instance = []() -> const QObject * {
        const auto metadata = KPluginMetaData::findPluginById(QStringLiteral("winixexplorer"), QStringLiteral("explorer-experience"));
        if (!metadata.isValid()) {
            return nullptr;
        }

        QPluginLoader loader(metadata.fileName());
        QObject *object = loader.instance();
        if (!object) {
            qWarning() << "Could not load Explorer Experience:" << loader.errorString();
            return nullptr;
        }

        if (!qobject_cast<WinixExplorer::ExplorerExperiencePlugin *>(object)) {
            qWarning() << "Explorer Experience has an incompatible plugin interface:" << metadata.fileName();
            return nullptr;
        }

        const QDir pluginDirectory = QFileInfo(metadata.fileName()).absoluteDir();
        QCoreApplication::addLibraryPath(pluginDirectory.filePath(QStringLiteral("explorer-experience")));
        return object;
    }();
    return instance;
}
}

const WinixExplorer::ExplorerExperiencePlugin *WinixExplorer::ExplorerExperience::plugin()
{
    static const auto *const instance = qobject_cast<const ExplorerExperiencePlugin *>(pluginObject());
    return instance;
}

const WinixExplorer::DetailsPaneStyle *WinixExplorer::ExplorerExperience::detailsPaneStyle()
{
    static const auto *const style = qobject_cast<const DetailsPaneStyle *>(pluginObject());
    return style;
}

const WinixExplorer::ExperienceSettingsPlugin *WinixExplorer::ExplorerExperience::settingsPlugin()
{
    static const auto *const settings = qobject_cast<const ExperienceSettingsPlugin *>(pluginObject());
    return settings;
}

const WinixExplorer::DetailsPaneChecksums *WinixExplorer::ExplorerExperience::detailsPaneChecksums()
{
    static const auto *const checksums = qobject_cast<const DetailsPaneChecksums *>(pluginObject());
    return checksums;
}

const QString &WinixExplorer::ExplorerExperience::defaultFolderIconPath()
{
    static const QString path = [] {
        const QString resourcePath = QStringLiteral(":/winixexplorer/explorer-experience/folder.svg");
        return plugin() && QFile::exists(resourcePath) ? resourcePath : QString();
    }();
    return path;
}

bool WinixExplorer::ExplorerExperience::usesWindowStatusBar()
{
    const auto *experience = plugin();
    return experience && experience->usesWindowStatusBar();
}

bool WinixExplorer::ExplorerExperience::usesInlineNewItemNaming()
{
    const auto *naming = qobject_cast<const NewItemNaming *>(pluginObject());
    return naming && naming->usesInlineNewItemNaming();
}

bool WinixExplorer::ExplorerExperience::allowsSelectionMode()
{
    static const auto *const policy = qobject_cast<const SelectionModePolicy *>(pluginObject());
    return !policy || policy->allowsSelectionMode();
}

bool WinixExplorer::ExplorerExperience::usesAltDoubleClickForProperties()
{
    static const auto *const policy = qobject_cast<const ItemActivationPolicy *>(pluginObject());
    return policy && policy->usesAltDoubleClickForProperties();
}

bool WinixExplorer::ExplorerExperience::usesFullIconSelection()
{
    static const auto *const selection = qobject_cast<const IconSelectionStyle *>(pluginObject());
    return selection && selection->usesFullIconSelection();
}

void WinixExplorer::ExplorerExperience::configurePasteCopyJob(KIO::CopyJob &job, QWidget *window)
{
    if (const auto *policy = qobject_cast<const SameFolderPaste *>(pluginObject())) {
        policy->configurePasteCopyJob(job, window);
    }
}

void WinixExplorer::ExplorerExperience::installWindowTitleBar(QMainWindow *window)
{
    if (const auto *decoration = qobject_cast<const WindowTitleBar *>(pluginObject())) {
        decoration->installWindowTitleBar(window);
    }
}
