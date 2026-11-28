// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QtPlugin>

class KFileItem;
class QLabel;
class QMainWindow;
class QStyle;
class QWidget;

namespace WinixExplorer
{
class ExplorerExperiencePlugin
{
public:
    virtual ~ExplorerExperiencePlugin() = default;

    virtual bool showFileItemFocusIndicator() const = 0;

    using ScrollBarTarget = bool (*)(const QWidget *widget);

    // The returned style takes ownership of baseStyle. A null result leaves it with the caller.
    virtual QStyle *createScrollBarStyle(QStyle *baseStyle, ScrollBarTarget target) const = 0;

    virtual bool usesWindowStatusBar() const = 0;
};

class DetailsPaneStyle
{
public:
    virtual ~DetailsPaneStyle() = default;

    virtual void alignDetailsPaneLabels(QLabel &name, QLabel &configurationLabel) const = 0;
    virtual void alignDetailsPaneProperties(QWidget &properties) const = 0;
};

class DetailsPaneChecksums
{
public:
    virtual ~DetailsPaneChecksums() = default;

    virtual QWidget *createChecksumsPane(const KFileItem &item, QWidget *parent) const = 0;
};

class SelectionModePolicy
{
public:
    virtual ~SelectionModePolicy() = default;
    virtual bool allowsSelectionMode() const = 0;
};

class ItemActivationPolicy
{
public:
    virtual ~ItemActivationPolicy() = default;
    virtual bool usesAltDoubleClickForProperties() const = 0;
};

class NewItemNaming
{
public:
    virtual ~NewItemNaming() = default;
    virtual bool usesInlineNewItemNaming() const = 0;
};

class WindowTitleBar
{
public:
    virtual ~WindowTitleBar() = default;
    virtual void installWindowTitleBar(QMainWindow *window) const = 0;
};

class IconSelectionStyle
{
public:
    virtual ~IconSelectionStyle() = default;
    virtual bool usesFullIconSelection() const = 0;
};
}

#define WINIXEXPLORER_EXPLORER_EXPERIENCE_IID "org.winix.ExplorerExperience/3.0"
Q_DECLARE_INTERFACE(WinixExplorer::ExplorerExperiencePlugin, WINIXEXPLORER_EXPLORER_EXPERIENCE_IID)
Q_DECLARE_INTERFACE(WinixExplorer::DetailsPaneStyle, "org.winix.DetailsPaneStyle/2.0")
Q_DECLARE_INTERFACE(WinixExplorer::DetailsPaneChecksums, "org.winix.DetailsPaneChecksums/1.0")
Q_DECLARE_INTERFACE(WinixExplorer::SelectionModePolicy, "org.winix.SelectionModePolicy/1.0")
Q_DECLARE_INTERFACE(WinixExplorer::ItemActivationPolicy, "org.winix.ItemActivationPolicy/1.0")
Q_DECLARE_INTERFACE(WinixExplorer::NewItemNaming, "org.winix.NewItemNaming/1.0")
Q_DECLARE_INTERFACE(WinixExplorer::IconSelectionStyle, "org.winix.IconSelectionStyle/1.0")

Q_DECLARE_INTERFACE(WinixExplorer::WindowTitleBar, "org.winix.WindowTitleBar/1.0")
