// SPDX-License-Identifier: GPL-2.0-or-later

#include "ribbonwindow.h"
#include "plugins/experiencecolors.h"
#include "plugins/contextmenuplugin.h"
#include "ribbonnavigation.h"
#include "ribboncontext.h"
#include "ribboncustomization.h"
#include "ribbontheme.h"
#include "ribbonpage.h"
#include "ribbonshare.h"
#include "ribboncomputer.h"

#include <KActionCollection>
#include <KConfigGroup>
#include <KHamburgerMenu>
#include <KLocalizedString>
#include <KSharedConfig>
#include <KToolBar>
#include <KUrlComboBox>
#include <KUrlNavigator>
#include <KXMLGUIFactory>
#include <KXmlGuiWindow>

#include <QApplication>
#include <QContextMenuEvent>
#include <QDomElement>
#include <QEvent>
#include <QFile>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QProxyStyle>
#include <QSignalBlocker>
#include <QStyleOptionMenuItem>
#include <QStylePainter>
#include <QTabBar>
#include <QTimer>
#include <QToolButton>
#include <QWidgetAction>

#include <array>
#include <utility>

using namespace Qt::StringLiterals;

// KDE's editor reads and saves these ToolBar elements normally. Their containers
// keep the ordered QAction lists for the three-row page renderer.
class RibbonToolbarBuilder final : public KXMLGUIBuilder
{
public:
    explicit RibbonToolbarBuilder(KXmlGuiWindow &window)
        : KXMLGUIBuilder(&window)
        , m_storage(new QWidget(&window))
    {
        m_storage->hide();
    }

    QWidget *createContainer(QWidget *, int, const QDomElement &element, QAction *&containerAction) override
    {
        const auto name = element.attribute(u"name"_s);
        if (element.tagName() != u"ToolBar" || !name.startsWith(u"ribbon")) {
            return nullptr;
        }
        containerAction = nullptr;
        auto *model = new QWidget(m_storage);
        model->setObjectName(name);
        return model;
    }

    QAction *createCustomElement(QWidget *parent, int index, const QDomElement &element) override
    {
        const auto tag = element.tagName().toLower();
        if (tag != u"separator" && tag != u"spacer") {
            return nullptr;
        }
        auto *entry = new QAction(parent);
        entry->setSeparator(tag == u"separator");
        entry->setProperty("ribbonSpacer", tag == u"spacer");
        parent->insertAction(parent->actions().value(index), entry);
        return entry;
    }

    void removeContainer(QWidget *container, QWidget *, QDomElement &, QAction *) override
    {
        delete container;
    }

private:
    QWidget *m_storage;
};

namespace
{
using Ribbon::Page;

class ChoiceMenuStyle final : public QProxyStyle
{
public:
    explicit ChoiceMenuStyle(QMenu &menu, bool lightSeparators)
        : m_lightSeparators(lightSeparators)
    {
        setParent(&menu);
    }

    QSize sizeFromContents(ContentsType type, const QStyleOption *option, const QSize &contents, const QWidget *widget) const override
    {
        auto size = QProxyStyle::sizeFromContents(type, option, contents, widget);
        const auto *item = qstyleoption_cast<const QStyleOptionMenuItem *>(option);
        if (m_lightSeparators && type == CT_MenuItem && item && item->menuItemType == QStyleOptionMenuItem::Separator && item->text.isEmpty()) {
            size.setHeight(6);
        }
        return size;
    }

    void drawControl(ControlElement element, const QStyleOption *option, QPainter *painter, const QWidget *widget) const override
    {
        const auto *item = qstyleoption_cast<const QStyleOptionMenuItem *>(option);
        if (m_lightSeparators && element == CE_MenuItem && item && item->menuItemType == QStyleOptionMenuItem::Separator && item->text.isEmpty()) {
            const qreal stroke = 1.0 / painter->device()->devicePixelRatioF();
            painter->save();
            painter->setPen(QPen(WinixExplorer::Colors::color("choice.separator", item->palette, QPalette::Mid), stroke));
            painter->drawLine(item->rect.left() + 4, item->rect.center().y(), item->rect.right() - 4, item->rect.center().y());
            painter->restore();
            return;
        }
        if (element != CE_MenuItem || !item || item->checkType != QStyleOptionMenuItem::Exclusive) {
            QProxyStyle::drawControl(element, option, painter, widget);
            return;
        }

        // Keep the native row and its check column, replacing only the radio indicator.
        auto plain = *item;
        plain.checkType = QStyleOptionMenuItem::NotCheckable;
        plain.checked = false;
        QProxyStyle::drawControl(element, &plain, painter, widget);
        if (!item->checked) {
            return;
        }

        const int columnWidth = qMax(item->maxIconWidth, pixelMetric(PM_IndicatorWidth, option, widget));
        const int margin = pixelMetric(PM_MenuHMargin, option, widget);
        const QRect column(item->rect.left() + margin, item->rect.top(), columnWidth, item->rect.height());
        const auto center = visualRect(item->direction, item->rect, column).center();
        const auto group = item->state.testFlag(State_Enabled) ? QPalette::Active : QPalette::Disabled;
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(item->palette.color(group, QPalette::WindowText));
        painter->drawEllipse(center, 3, 3);
        painter->restore();
    }

private:
    const bool m_lightSeparators;
};

void styleChoiceMenu(QMenu &menu, bool lightSeparators = false)
{
    menu.setStyle(new ChoiceMenuStyle(menu, lightSeparators));
    for (auto *action : menu.actions()) {
        if (auto *submenu = action->menu()) {
            styleChoiceMenu(*submenu, lightSeparators);
        }
    }
}

constexpr std::array pages{Page::File, Page::Home, Page::Share, Page::View};

KConfigGroup ribbonSettings()
{
    return KSharedConfig::openConfig()->group("Ribbon");
}

void fixRow(QToolBar &row, const QString &name)
{
    row.setObjectName(name);
    row.setAllowedAreas(Qt::TopToolBarArea);
    row.setMovable(false);
    row.setFloatable(false);
    row.setContextMenuPolicy(Qt::DefaultContextMenu);
}

bool paintAddressFolder(KUrlComboBox &editor)
{
    static const QIcon folder(u":/winixexplorer/sidebar/folder.svg"_s);
    if (folder.isNull() || editor.itemIcon(editor.currentIndex()).isNull()) {
        return false;
    }

    // KIO owns the model. Changing its current item can reset the editable text.
    QStyleOptionComboBox option;
    option.initFrom(&editor);
    option.editable = editor.isEditable();
    option.frame = editor.hasFrame();
    option.iconSize = editor.iconSize();
    option.currentIcon = folder;
    QStylePainter painter(&editor);
    painter.drawComplexControl(QStyle::CC_ComboBox, option);
    painter.drawControl(QStyle::CE_ComboBoxLabel, option);
    return true;
}
}

RibbonWindow::RibbonWindow(KXmlGuiWindow &window,
                           std::function<WinixExplorer::RibbonContext()> context,
                           std::function<void(const QString &)> submitSearch)
    : QObject(&window)
    , m_window(window)
    , m_context(std::move(context))
    , m_submitSearch(std::move(submitSearch))
    , m_builder(std::make_unique<RibbonToolbarBuilder>(window))
    , m_tabsRow(new QToolBar(&window))
    , m_tabs(new QTabBar(m_tabsRow))
    , m_collapse(new QToolButton(m_tabsRow))
    , m_commandRow(new QToolBar(&window))
    , m_page(new RibbonPage(m_commandRow))
    , m_collapsed(ribbonSettings().readEntry("Collapsed", false))
{
    m_window.setClientBuilder(m_builder.get());

    fixRow(*m_tabsRow, u"ribbonTabsRow"_s);
    fixRow(*m_commandRow, u"ribbonCommandRow"_s);
    m_tabsRow->setWindowTitle(i18ndc("winixexplorer-context-menu", "Menu command", "Ribbon Tabs"));
    m_commandRow->setWindowTitle(i18ndc("winixexplorer-context-menu", "Menu command", "Ribbon Commands"));
    m_tabsRow->setMinimumHeight(25);
    m_tabsRow->installEventFilter(this);
    m_commandRow->installEventFilter(this);

    auto *tabStrip = new QWidget(m_tabsRow);
    tabStrip->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto *layout = new QHBoxLayout(tabStrip);
    layout->setContentsMargins(6, 1, 5, 1);
    layout->setSpacing(4);
    m_tabs->setObjectName(u"ribbonTabs"_s);
    m_tabs->setDrawBase(false);
    m_tabs->setExpanding(false);
    m_tabs->setUsesScrollButtons(true);
    m_tabs->setElideMode(Qt::ElideNone);
    m_tabs->addTab(i18nc("ribbon tab", "File"));
    m_tabs->addTab(i18nc("ribbon tab", "Home"));
    m_tabs->addTab(i18nc("ribbon tab", "Share"));
    m_tabs->addTab(i18nc("ribbon tab", "View"));
    m_tabs->setCurrentIndex(static_cast<int>(Page::View));
    layout->addWidget(m_tabs, 1);
    auto *menuButton = new QToolButton(tabStrip);
    menuButton->setObjectName(u"ribbonMenu"_s);
    menuButton->setAutoRaise(true);
    menuButton->setIcon(Ribbon::icon("more"));
    menuButton->setToolTip(i18nc("ribbon tooltip", "Ribbon options"));
    menuButton->setAccessibleName(menuButton->toolTip());
    menuButton->setPopupMode(QToolButton::InstantPopup);
    auto *menu = new QMenu(menuButton);
    connect(menu, &QMenu::aboutToShow, this, [this, menu] {
        menu->clear();
        for (const auto *name : {"options_configure_toolbars", "options_show_menubar", "options_configure"}) {
            if (auto *action = m_window.actionCollection()->action(QString::fromLatin1(name))) {
                menu->addAction(action);
            }
        }
        if (auto *hamburger = qobject_cast<KHamburgerMenu *>(m_window.actionCollection()->action(u"hamburger_menu"_s))) {
            hamburger->addToMenu(menu);
        }
    });
    menuButton->setMenu(menu);
    layout->addWidget(menuButton);
    layout->addWidget(m_collapse);
    auto *newTab = new QToolButton(tabStrip);
    newTab->setDefaultAction(m_window.actionCollection()->action(u"new_tab"_s));
    newTab->setAutoRaise(true);
    newTab->setIcon(Ribbon::icon("add-tab"));
    newTab->setToolButtonStyle(Qt::ToolButtonIconOnly);
    layout->addWidget(newTab);
    m_tabsRow->addWidget(tabStrip);

    m_commandRow->addWidget(m_page);

    auto &actions = *m_window.actionCollection();
    Ribbon::registerViewMenus(actions);
    Ribbon::registerNavigation(actions, *this);
    Ribbon::registerShareActions(actions, *this);
    Ribbon::registerComputerActions(actions, *this);
    Ribbon::registerCommands(actions);
    auto *searchTools = actions.addAction(u"ribbon_search_tools"_s);
    searchTools->setText(i18nc("ribbon toolbar action", "Search filters and scope"));
    searchTools->setIcon(QIcon::fromTheme(u"edit-find"_s));

    for (const auto *name : {"sort", "ribbon_group_by"}) {
        if (auto *action = actions.action(QString::fromLatin1(name))) {
            if (auto *menu = action->menu()) {
                styleChoiceMenu(*menu, true);
            }
        }
    }

    m_window.addToolBar(m_tabsRow);
    m_window.addToolBarBreak();
    m_window.addToolBar(m_commandRow);
    setCollapsed(m_collapsed);

    connect(m_tabs, &QTabBar::currentChanged, this, [this](int) {
        if (m_collapsed) {
            setCollapsed(false);
        }
        renderPage();
    });
    connect(m_tabs, &QTabBar::tabBarClicked, this, [this](int index) {
        if (index >= 0 && m_collapsed) {
            setCollapsed(false);
        }
    });
    connect(m_tabs, &QTabBar::tabBarDoubleClicked, this, [this](int index) {
        if (index >= 0) {
            setCollapsed(!m_collapsed);
        }
    });
    connect(m_collapse, &QToolButton::clicked, this, [this] { setCollapsed(!m_collapsed); });

    // The Configure Toolbars dialog can recreate the native bars twice when applying.
    // Reattach to the final widgets once KDE has restored the window's saved state.
    connect(m_window.guiFactory(), &KXMLGUIFactory::makingChanges, this, [this](bool changing) {
        if (!changing) {
            installCustomizationAction();
            QTimer::singleShot(0, this, &RibbonWindow::syncToolbars);
        }
    });
    connect(&window, SIGNAL(ribbonContextChanged()), this, SLOT(syncContext()));
    connect(&window, SIGNAL(ribbonSearchRequested()), this, SLOT(focusSearch()));
    window.installEventFilter(this);
    syncTheme();
}

RibbonWindow::~RibbonWindow() = default;

WinixExplorer::RibbonContext RibbonWindow::context() const
{
    return m_context();
}

void RibbonWindow::submitSearch(const QString &query)
{
    m_submitSearch(query);
    if (!query.isEmpty()) {
        activateSearchTools();
    }
}

void RibbonWindow::focusSearch()
{
    activateSearchTools();
    if (auto *edit = m_window.findChild<QLineEdit *>(u"ribbonSearchBox"_s)) {
        edit->setFocus();
        edit->selectAll();
    }
}

void RibbonWindow::activateSearchTools()
{
    for (int index = 0; index < m_tabs->count(); ++index) {
        if (m_tabs->tabData(index) == u"search"_s) {
            if (m_tabs->currentIndex() == index) {
                if (m_collapsed) {
                    setCollapsed(false);
                }
                renderPage();
            } else {
                m_tabs->setCurrentIndex(index);
            }
            return;
        }
    }
}

void RibbonWindow::syncContext()
{
    Ribbon::styleAddressFields(m_window, *this);
    const auto state = context();
    const auto tabs = Ribbon::contextualTabs(state);
    const bool activateSearch = state.searchTools && m_searchTools != state.searchTools;
    m_searchTools = state.searchTools;
    if (auto *search = m_window.actionCollection()->action(u"ribbon_search_tools"_s)) {
        search->setEnabled(m_searchTools != nullptr);
    }
    QList<Ribbon::ContextTab> extraTabs;
    const auto toolbars = m_window.domDocument().documentElement();
    for (auto bar = toolbars.firstChildElement(u"ToolBar"_s); !bar.isNull(); bar = bar.nextSiblingElement(u"ToolBar"_s)) {
        const auto id = bar.attribute(u"name"_s);
        if (id.startsWith(u"ribbonCustom_")) {
            const auto label = bar.firstChildElement(u"text"_s).text();
            const auto prefix = i18nc("ribbon custom toolbar name", "Ribbon – %1", QString());
            auto title = bar.attribute(u"ribbonTitle"_s, label.startsWith(prefix) ? label.mid(prefix.size()) : label);
            extraTabs.append({id, title.replace(QLatin1Char('&'), u"&&"_s)});
        }
    }
    extraTabs.append(tabs);
    const int firstExtra = static_cast<int>(pages.size());
    bool unchanged = m_tabs->count() == firstExtra + extraTabs.size();
    for (int i = 0; unchanged && i < extraTabs.size(); ++i) {
        unchanged = m_tabs->tabData(firstExtra + i) == extraTabs.at(i).id
            && m_tabs->tabText(firstExtra + i) == extraTabs.at(i).title;
    }
    if (!unchanged) {
        const int selected = m_tabs->currentIndex();
        const auto selectedContext = m_tabs->tabData(selected);
        const QSignalBlocker block(m_tabs);
        while (m_tabs->count() > firstExtra) {
            m_tabs->removeTab(firstExtra);
        }
        int next = selected < firstExtra ? selected : firstExtra - 1;
        for (const auto &tab : extraTabs) {
            const int index = m_tabs->addTab(tab.title);
            m_tabs->setTabData(index, tab.id);
            if (selectedContext == tab.id) {
                next = index;
            }
        }
        m_tabs->setCurrentIndex(next);
        if (!activateSearch && selected >= firstExtra) {
            renderPage();
        }
    }
    if (activateSearch) {
        activateSearchTools();
    }
    Q_EMIT contextChanged();
}

void RibbonWindow::syncToolbars()
{
    installCustomizationAction();
    auto *toolbar = m_window.findChild<KToolBar *>(u"mainToolBar"_s, Qt::FindDirectChildrenOnly);
    if (!toolbar) {
        return;
    }
    syncTheme();
    if (m_window.toolBarArea(toolbar) != Qt::TopToolBarArea) {
        m_window.addToolBar(Qt::TopToolBarArea, toolbar);
    }
    m_window.removeToolBarBreak(m_tabsRow);
    m_window.removeToolBarBreak(m_commandRow);
    m_window.removeToolBarBreak(toolbar);
    m_window.insertToolBar(toolbar, m_tabsRow);
    m_window.insertToolBar(toolbar, m_commandRow);
    m_window.insertToolBarBreak(m_commandRow);
    m_window.insertToolBarBreak(toolbar);

    m_tabsRow->show();
    m_commandRow->setVisible(!m_collapsed);
    for (const auto page : {Page::File, Page::Home, Page::Share, Page::View, Page::Computer}) {
        if (auto *model = m_window.guiFactory()->container(Ribbon::toolbarName(page), &m_window)) {
            model->installEventFilter(this);
        }
    }
    for (const auto &tab : Ribbon::allContextTabs()) {
        if (auto *model = m_window.guiFactory()->container(Ribbon::contextToolbarName(tab.id), &m_window)) {
            model->installEventFilter(this);
        }
    }
    const auto bars = m_window.domDocument().elementsByTagName(u"ToolBar"_s);
    for (int i = 0; i < bars.size(); ++i) {
        const auto name = bars.at(i).toElement().attribute(u"name"_s);
        if (name.startsWith(u"ribbonCustom_")) {
            if (auto *model = m_window.guiFactory()->container(name, &m_window)) {
                model->installEventFilter(this);
            }
        }
    }
    syncContext();
    renderPage();
}

void RibbonWindow::installCustomizationAction()
{
    if (auto *configure = m_window.actionCollection()->action(u"options_configure_toolbars"_s);
        configure && !configure->property("ribbonCustomizationConnected").toBool()) {
        QObject::disconnect(configure, nullptr, &m_window, nullptr);
        connect(configure, &QAction::triggered, this, &RibbonWindow::configureToolbars);
        configure->setProperty("ribbonCustomizationConnected", true);
    }
}

void RibbonWindow::configureToolbars()
{
    if (!m_customization) {
        KConfigGroup settings(KSharedConfig::openConfig(), QString());
        m_window.saveMainWindowSettings(settings);
        m_customization = new RibbonCustomizationDialog(m_window);
        connect(m_customization, &RibbonCustomizationDialog::applied, this, [] {
            // All open windows share the saved layout, including user-created tabs.
            QList<QPointer<RibbonWindow>> ribbons;
            for (auto *widget : QApplication::topLevelWidgets()) {
                if (auto *window = qobject_cast<KXmlGuiWindow *>(widget)) {
                    if (auto *ribbon = window->findChild<RibbonWindow *>()) {
                        ribbons.append(ribbon);
                    }
                }
            }
            // Reloading can delete tooltips and other top-level widgets.
            for (const auto &ribbon : ribbons) {
                if (ribbon) {
                    ribbon->reloadToolbars();
                }
            }
        });
    }
    m_customization->show();
    m_customization->raise();
    m_customization->activateWindow();
}

void RibbonWindow::reloadToolbars()
{
    m_page->rebuild(Page::Custom, {});
    m_window.guiFactory()->removeClient(&m_window);
    m_window.setXMLGUIBuildDocument(QDomDocument());
    // Customization saves the complete merged document, including standard menus.
    m_window.reloadXML();
    m_window.guiFactory()->addClient(&m_window);
    QMetaObject::invokeMethod(&m_window, "saveNewToolbarConfig", Qt::DirectConnection);
    syncToolbars();
}

void RibbonWindow::renderPage()
{
    const int index = m_tabs->currentIndex();
    if (index < 0) {
        return;
    }
    const auto id = m_tabs->tabData(index).toString();
    const bool builtin = index < static_cast<int>(pages.size());
    const auto page = builtin ? pages.at(index) : id == u"computer" ? Page::Computer : id == u"search" ? Page::Search : Page::Custom;
    const auto name = builtin ? Ribbon::toolbarName(page)
        : id.startsWith(u"ribbonCustom_") ? id : Ribbon::contextToolbarName(id);
    if (const auto *model = m_window.guiFactory()->container(name, &m_window)) {
        m_page->rebuild(page, model->actions(), m_searchTools.data(), id.startsWith(u"ribbonCustom_"));
    }
}

bool RibbonWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Paint) {
        if (auto *editor = qobject_cast<KUrlComboBox *>(watched)) {
            return paintAddressFolder(*editor);
        }
        // The Ribbon supplies the frame. Keep the breadcrumb toggle clickable while hiding its icon.
        if (qobject_cast<KUrlNavigator *>(watched) || watched->inherits("KDEPrivate::KUrlNavigatorToggleButton")) {
            return true;
        }
    }
    if ((watched == m_tabsRow || watched == m_commandRow) && event->type() == QEvent::ContextMenu) {
        QMenu menu;
        const auto *context = static_cast<QContextMenuEvent *>(event);
        bool command = false;
        if (watched == m_commandRow) {
            for (auto *hit = m_commandRow->childAt(context->pos()); hit && hit != m_commandRow; hit = hit->parentWidget()) {
                if (qobject_cast<QToolButton *>(hit)) {
                    command = true;
                    break;
                }
            }
        }
        WinixExplorer::ContextMenu::mark(menu, watched == m_tabsRow ? "D9" : "D10", command ? "command" : nullptr);
        if (qApp->property(WinixExplorer::ContextMenu::enabledProperty).toBool()) {
            auto *collapse = menu.addAction(i18ndc("winixexplorer-context-menu", "Menu command", "Collapse Ribbon"), this, [this] {
                setCollapsed(!m_collapsed);
            });
            collapse->setCheckable(true);
            collapse->setChecked(m_collapsed);
            WinixExplorer::ContextMenu::mark(collapse, "minimize ribbon");
        }
        for (const auto *name : {"options_configure_toolbars", "options_configure"}) {
            if (auto *configure = m_window.actionCollection()->action(QString::fromLatin1(name))) {
                menu.addAction(configure);
            }
        }
        WinixExplorer::ContextMenu::exec(menu, context->globalPos());
        return true;
    }
    if (watched == &m_window && event->type() == QEvent::PaletteChange) {
        syncTheme();
        renderPage();
    } else if (watched == &m_window
               && (event->type() == QEvent::FontChange || event->type() == QEvent::ApplicationFontChange
                   || event->type() == QEvent::LayoutDirectionChange)) {
        syncTheme();
    } else if (watched != &m_window && (event->type() == QEvent::ActionAdded || event->type() == QEvent::ActionRemoved)) {
        QTimer::singleShot(0, this, &RibbonWindow::renderPage);
    }
    return QObject::eventFilter(watched, event);
}

void RibbonWindow::setCollapsed(bool collapsed)
{
    m_collapsed = collapsed;
    m_commandRow->setVisible(!collapsed);
    m_collapse->setAutoRaise(true);
    m_collapse->setIcon(Ribbon::icon(collapsed ? "down" : "collapse"));
    m_collapse->setToolTip(collapsed ? i18nc("ribbon tooltip", "Expand Ribbon") : i18nc("ribbon tooltip", "Collapse Ribbon"));
    m_collapse->setAccessibleName(m_collapse->toolTip());
    auto settings = ribbonSettings();
    if (settings.readEntry("Collapsed", false) != collapsed) {
        settings.writeEntry("Collapsed", collapsed);
        settings.sync();
    }
}

void RibbonWindow::syncTheme()
{
    const auto css = Ribbon::styleSheet(m_window.palette(), m_window.font());
    m_collapse->setIcon(Ribbon::icon(m_collapsed ? "down" : "collapse"));
    m_tabsRow->setStyleSheet(css);
    m_commandRow->setStyleSheet(css);
    if (auto *navigation = m_window.findChild<KToolBar *>(u"mainToolBar"_s, Qt::FindDirectChildrenOnly)) {
        navigation->setWindowTitle(i18ndc("winixexplorer-context-menu", "Menu command", "Ribbon – Navigation"));
        Ribbon::styleNavigation(*navigation);
        navigation->setStyleSheet(css);
        Ribbon::styleAddressFields(m_window, *this);
    }
}
