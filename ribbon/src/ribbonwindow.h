// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "plugins/ribbonplugin.h"

#include <QObject>
#include <QPointer>

#include <memory>

class KXmlGuiWindow;
class QTabBar;
class QToolBar;
class QToolButton;
class QWidgetAction;
class RibbonPage;
class RibbonToolbarBuilder;
class RibbonCustomizationDialog;

class RibbonWindow final : public QObject
{
    Q_OBJECT

public:
    RibbonWindow(KXmlGuiWindow &window,
                 std::function<WinixExplorer::RibbonContext()> context,
                 std::function<void(const QString &)> submitSearch);
    ~RibbonWindow() override;

    WinixExplorer::RibbonContext context() const;
    void submitSearch(const QString &query);

Q_SIGNALS:
    void contextChanged();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    Q_SLOT void syncContext();
    Q_SLOT void focusSearch();
    void activateSearchTools();
    void syncToolbars();
    void installCustomizationAction();
    void configureToolbars();
    void reloadToolbars();
    void renderPage();
    void syncTheme();
    void setCollapsed(bool collapsed);

    KXmlGuiWindow &m_window;
    const std::function<WinixExplorer::RibbonContext()> m_context;
    const std::function<void(const QString &)> m_submitSearch;
    std::unique_ptr<RibbonToolbarBuilder> m_builder;
    QToolBar *m_tabsRow;
    QTabBar *m_tabs;
    QToolButton *m_collapse;
    QToolBar *m_commandRow;
    RibbonPage *m_page;
    QPointer<QWidgetAction> m_searchTools;
    QPointer<RibbonCustomizationDialog> m_customization;
    bool m_collapsed;
};
