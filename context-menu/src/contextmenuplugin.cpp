// SPDX-License-Identifier: GPL-2.0-or-later

#include "contextmenuplugin.h"
#include "menureview.h"
#include "menustyle.h"

#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDockWidget>
#include <QEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPointer>
#include <QScrollBar>
#include <QTextEdit>
#include <QTimer>
#include <QToolBar>

#include <map>

namespace
{
using WinixExplorer::ContextMenu::surfaceProperty;

bool inWidget(const QWidget *widget, const char *className, const char *objectName = "")
{
    for (auto *parent = widget; parent; parent = parent->parentWidget()) {
        if (parent->inherits(className) && (!*objectName || parent->objectName() == QLatin1String(objectName))) {
            return true;
        }
    }
    return false;
}

QString inputSurface(const QWidget &widget)
{
    if (const auto *bar = qobject_cast<const QScrollBar *>(&widget)) {
        return bar->orientation() == Qt::Vertical ? QStringLiteral("D12") : QStringLiteral("D13");
    }
    if (inWidget(&widget, "KItemListRoleEditor")) {
        return QStringLiteral("A14");
    }
    if (inWidget(&widget, "QPlainTextEdit", "previewText")) {
        return QStringLiteral("C10");
    }
    if (inWidget(&widget, "QLabel") && inWidget(&widget, "QDockWidget", "infoDock")) {
        if (const auto *label = qobject_cast<const QLabel *>(&widget); label && label->textInteractionFlags()) {
            return QStringLiteral("C9");
        }
    }
    if (const auto *edit = qobject_cast<const QLineEdit *>(&widget)) {
        if (edit->objectName() == QLatin1String("ribbonSearchBox")) {
            return QStringLiteral("D5");
        }
        if (inWidget(edit, "WinixExplorerSearchBox")) {
            return QStringLiteral("D4");
        }
        if (inWidget(edit, "FilterBar")) {
            return QStringLiteral("D6");
        }
        if (inWidget(edit, "WinixExplorerUrlNavigator")) {
            return QStringLiteral("D3");
        }
        if (edit->echoMode() != QLineEdit::Normal) {
            return QStringLiteral("E2");
        }
        if (inWidget(edit, "QAbstractSpinBox")) {
            return QStringLiteral("E3");
        }
        return inWidget(edit, "QComboBox") ? QStringLiteral("E4") : QStringLiteral("E1");
    }
    if (inWidget(&widget, "QAbstractSpinBox")) {
        return QStringLiteral("E3");
    }
    if (inWidget(&widget, "KUrlNavigator")) {
        return inWidget(&widget, "QDialog") ? QStringLiteral("E7") : QStringLiteral("D2");
    }
    if (inWidget(&widget, "KDirOperator") || (inWidget(&widget, "QFileDialog") && inWidget(&widget, "QAbstractItemView"))) {
        return QStringLiteral("E6");
    }
    if (inWidget(&widget, "KFilePlacesView") && inWidget(&widget, "QDialog")) {
        return QStringLiteral("E8");
    }
    if (qobject_cast<const QToolBar *>(&widget)) {
        return QStringLiteral("D7");
    }
    if (qobject_cast<const QDockWidget *>(&widget)) {
        return QStringLiteral("D8");
    }
    if (inWidget(&widget, "QDialog")
        && (inWidget(&widget, "QLabel") || inWidget(&widget, "QTextEdit") || inWidget(&widget, "QPlainTextEdit"))) {
        return QStringLiteral("E5");
    }
    return {};
}

struct MenuSession {
    ContextMenu::Layout layout;
    QPointer<QStyle> style;
    QFont font;
    bool localStyle = false;
    bool localFont = false;
    bool translucent = false;
    bool toolTipsVisible = false;
    bool arranged = false;
    QString surface;
    QMetaObject::Connection destroyed;
    QList<QMetaObject::Connection> submenus;
};

class Controller final : public QObject
{
public:
    explicit Controller(QApplication &application)
        : QObject(&application)
    {
        application.installEventFilter(this);
    }

    void inferWidgetMenus()
    {
        m_infer = true;
    }

    void preparePopup(QMenu &menu)
    {
        open(menu, true);
    }

    bool eventFilter(QObject *object, QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::ContextMenu:
            if (auto *widget = qobject_cast<QWidget *>(object); m_infer && widget) {
                armFor(*widget);
            }
            break;
        case QEvent::Polish:
        case QEvent::Show:
            if (auto *menu = qobject_cast<QMenu *>(object)) {
                open(*menu, event->type() == QEvent::Show);
            }
            break;
        case QEvent::Hide:
            if (auto *menu = qobject_cast<QMenu *>(object); menu && m_sessions.contains(menu)) {
                QTimer::singleShot(0, menu, [this, menu] {
                    if (!menu->isVisible()) {
                        close(*menu);
                    }
                });
            }
            break;
        default:
            break;
        }
        return false;
    }

private:
    void armFor(QWidget &widget)
    {
        if (inWidget(&widget, "QDockWidget", "terminalDock") || inWidget(&widget, "Konsole::TerminalDisplay")) {
            m_excluded = true;
            m_pending.clear();
        } else if (!m_excluded) {
            const auto surface = inputSurface(widget);
            if (!surface.isEmpty() && m_pending.isEmpty()) {
                m_pending = surface;
            }
        }
        const auto sequence = ++m_sequence;
        QTimer::singleShot(0, this, [this, sequence] {
            if (sequence == m_sequence) {
                m_pending.clear();
                m_excluded = false;
            }
        });
    }

    void open(QMenu &menu, bool showing)
    {
        if (const auto existing = m_sessions.find(&menu); existing != m_sessions.end()) {
            if (showing && !existing->second.arranged) {
                arrange(menu, existing->second);
                menu.adjustSize();
            }
            return;
        }
        if (m_excluded
            || inWidget(&menu, "QDockWidget", "terminalDock")
            || inWidget(&menu, "Konsole::TerminalDisplay")) {
            return;
        }
        auto surface = menu.property(surfaceProperty).toString();
        bool subsidiary = false;
        if (surface.isEmpty()) {
            for (const auto &[parent, session] : m_sessions) {
                if (parent->isVisible() && parent->actions().contains(menu.menuAction())) {
                    subsidiary = true;
                    if (!session.surface.isEmpty()) {
                        surface = session.surface + QLatin1Char('.') + ContextMenu::commandKey(*menu.menuAction());
                    }
                    break;
                }
            }
        }
        if (surface.isEmpty() && !subsidiary) {
            surface = qApp->property(WinixExplorer::ContextMenu::nextMenuProperty).toString();
        }
        if (surface.isEmpty() && !subsidiary) {
            surface = m_pending;
        }
        if (surface.isEmpty() && !subsidiary) {
            return;
        }

        auto &session = m_sessions[&menu];
        session.surface = surface;
        session.style = menu.style();
        session.localStyle = menu.testAttribute(Qt::WA_SetStyle);
        session.font = menu.font();
        session.localFont = menu.testAttribute(Qt::WA_SetFont);
        session.translucent = menu.testAttribute(Qt::WA_TranslucentBackground);
        session.toolTipsVisible = menu.toolTipsVisible();
        if (surface == QLatin1String("F1")) {
            menu.setToolTipsVisible(true);
        }
        session.destroyed = connect(&menu, &QObject::destroyed, this, [this, key = &menu] { m_sessions.erase(key); });
        if (showing) {
            arrange(menu, session);
        }
        m_style.prepare(menu, session.layout);
        if (showing) {
            menu.adjustSize();
        }
    }

    void arrange(QMenu &menu, MenuSession &session)
    {
        session.arranged = true;
        session.layout.arrange(menu, session.surface);
        for (auto *action : menu.actions()) {
            if (auto *child = action->menu()) {
                session.submenus.append(connect(child, &QMenu::aboutToShow, &menu, [this, child] {
                    open(*child, true);
                }));
            }
        }
    }

    void close(QMenu &menu)
    {
        const auto it = m_sessions.find(&menu);
        if (it == m_sessions.end()) {
            return;
        }
        menu.setStyle(it->second.localStyle ? it->second.style.data() : nullptr);
        menu.setFont(it->second.localFont ? it->second.font : QFont{});
        menu.setProperty("winixexplorerXplorerMenuLayout", {});
        menu.setAttribute(Qt::WA_TranslucentBackground, it->second.translucent);
        menu.setToolTipsVisible(it->second.toolTipsVisible);
        it->second.layout.restore(menu);
        disconnect(it->second.destroyed);
        for (const auto &link : it->second.submenus) {
            disconnect(link);
        }
        m_sessions.erase(it);
    }

    ContextMenu::MenuStyle m_style;
    std::map<QMenu *, MenuSession> m_sessions;
    QString m_pending;
    unsigned m_sequence = 0;
    bool m_excluded = false;
    bool m_infer = false;
};

class Plugin final : public QObject, public WinixExplorer::ContextMenuPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID WINIXEXPLORER_CONTEXT_MENU_IID FILE "context-menu.json")
    Q_INTERFACES(WinixExplorer::ContextMenuPlugin)

public:
    void install(QApplication &application, bool inferWidgetMenus) override
    {
        if (!m_controller) {
            m_controller = new Controller(application);
        }
        if (inferWidgetMenus) {
            application.setProperty(WinixExplorer::ContextMenu::enabledProperty, true);
            m_controller->inferWidgetMenus();
        }
    }

    QAction *exec(QMenu &source, const QPoint &position) override
    {
        const QPointer<QMenu> popup(new QMenu(source.parentWidget()));
        popup->setProperty(surfaceProperty, source.property(surfaceProperty));
        constexpr auto variant = WinixExplorer::ContextMenu::variantProperty;
        popup->setProperty(variant, source.property(variant));
        popup->setFont(source.font());
        popup->setPalette(source.palette());
        popup->setLayoutDirection(source.layoutDirection());
        popup->setToolTipsVisible(source.toolTipsVisible());
        popup->setMinimumSize(source.minimumSize());
        popup->setMaximumSize(source.maximumSize());
        popup->setSeparatorsCollapsible(source.separatorsCollapsible());

        // QAction connections to their original menu survive the presentation's reordering.
        const QPointer<QMenu> original(&source);
        connect(&source, &QObject::destroyed, popup, &QMenu::close);
        Q_EMIT source.aboutToShow();
        QPointer<QAction> selected;
        if (original && popup) {
            popup->addActions(original->actions());
            popup->setDefaultAction(original->defaultAction());
            m_controller->preparePopup(*popup);
            selected = popup->exec(position);
        }
        if (popup) {
            popup->deleteLater();
        }
        if (original) {
            Q_EMIT original->aboutToHide();
        }
        return selected;
    }

private:
    QPointer<Controller> m_controller;
};
}

#include "contextmenuplugin.moc"
