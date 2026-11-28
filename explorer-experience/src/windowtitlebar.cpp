// SPDX-License-Identifier: GPL-2.0-or-later
#include "windowtitlebar.h"
#include "experiencecolors.h"

#include <KConfigGroup>
#include <KConfigWatcher>
#include <KLocalizedString>
#include <KSharedConfig>
#include <QAbstractButton>
#include <QApplication>
#include <QHBoxLayout>
#include <QMainWindow>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QWindow>

namespace
{
constexpr int captionHeight = 30;
const Qt::WindowFlags decorationFlags = Qt::FramelessWindowHint | Qt::CustomizeWindowHint
    | Qt::WindowTitleHint | Qt::WindowSystemMenuHint | Qt::WindowMinimizeButtonHint
    | Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint | Qt::WindowContextHelpButtonHint;
QColor color(const char *role, QPalette::ColorRole native = QPalette::Window)
{
    return WinixExplorer::Colors::color(role, qApp->palette(), native);
}
bool canMaximize(QWidget *window)
{
    return window->windowFlags().testFlag(Qt::WindowMaximizeButtonHint)
        && window->minimumWidth() < window->maximumWidth()
        && window->minimumHeight() < window->maximumHeight();
}
void toggleMaximize(QWidget *window)
{
    if (window->isMaximized()) window->showNormal();
    else if (canMaximize(window)) window->showMaximized();
}

class CaptionButton final : public QAbstractButton
{
public:
    enum Action { Minimize, Maximize, Close };
    CaptionButton(Action action, QWidget *parent) : QAbstractButton(parent), m_action(action)
    {
        setFixedSize(46, captionHeight);
        setFocusPolicy(Qt::NoFocus);
        setObjectName(action == Minimize ? QStringLiteral("titleBarMinimize")
                      : action == Maximize ? QStringLiteral("titleBarMaximize") : QStringLiteral("titleBarClose"));
    }
    void refresh()
    {
        const auto title = m_action == Minimize ? i18nc("@action:button", "Minimize")
            : m_action == Close ? i18nc("@action:button", "Close")
            : window()->isMaximized() ? i18nc("@action:button", "Restore") : i18nc("@action:button", "Maximize");
        setToolTip(title);
        setAccessibleName(title);
        const auto flag = m_action == Minimize ? Qt::WindowMinimizeButtonHint
            : m_action == Close ? Qt::WindowCloseButtonHint : Qt::WindowMaximizeButtonHint;
        setEnabled(m_action == Maximize ? window()->isMaximized() || canMaximize(window()) : window()->windowFlags().testFlag(flag));
        update();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        const bool hover = underMouse() && isEnabled();
        if (hover) p.fillRect(rect(), color(m_action == Close
            ? (isDown() ? "titlebar.closePressed" : "titlebar.closeHover")
            : (isDown() ? "titlebar.pressed" : "titlebar.hover"), QPalette::Mid));
        const QColor ink = !isEnabled() ? color("titlebar.disabled", QPalette::PlaceholderText)
            : hover && m_action == Close && WinixExplorer::Colors::dark() ? QColor(Qt::white)
            : color(window()->isActiveWindow() ? "titlebar.text" : "titlebar.inactiveText", QPalette::WindowText);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(width() / 2.0, height() / 2.0);
        p.setPen(QPen(ink, 1));
        if (m_action == Minimize) p.drawLine(QPointF(-5, .5), QPointF(5, .5));
        else if (m_action == Close) {
            p.drawLine(QPointF(-4.5, -4.5), QPointF(4.5, 4.5));
            p.drawLine(QPointF(-4.5, 4.5), QPointF(4.5, -4.5));
        } else if (window()->isMaximized()) {
            p.drawPolyline(QPolygonF{QPointF(-2.5,-2.5), QPointF(-2.5,-5), QPointF(5,-5), QPointF(5,2.5), QPointF(2.5,2.5)});
            p.drawRect(QRectF(-5,-2.5,7.5,7.5));
        } else p.drawRect(QRectF(-4.5,-4.5,9,9));
    }
    void enterEvent(QEnterEvent *event) override { QAbstractButton::enterEvent(event); update(); }
    void leaveEvent(QEvent *event) override { QAbstractButton::leaveEvent(event); update(); }
private:
    Action m_action;
};

class Caption final : public QWidget
{
public:
    explicit Caption(QMainWindow *window) : QWidget(window)
    {
        setObjectName(QStringLiteral("windowsTitleBar"));
        setLayoutDirection(Qt::LeftToRight);
        setFixedHeight(captionHeight);
        auto *row = new QHBoxLayout(this);
        row->setContentsMargins(0,0,0,0);
        row->setSpacing(0);
        row->addStretch();
        for (auto action : {CaptionButton::Minimize, CaptionButton::Maximize, CaptionButton::Close}) {
            auto *button = new CaptionButton(action, this);
            row->addWidget(button);
            connect(button, &QAbstractButton::clicked, this, [this, action] {
                if (action == CaptionButton::Minimize) this->window()->showMinimized();
                else if (action == CaptionButton::Maximize) toggleMaximize(this->window());
                else this->window()->close();
            });
        }
    }
    void refresh()
    {
        setAccessibleName(window()->windowTitle());
        for (auto *child : findChildren<QAbstractButton *>()) static_cast<CaptionButton *>(child)->refresh();
        update();
    }
protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setLayoutDirection(Qt::LeftToRight);
        p.fillRect(rect(), color("titlebar.background"));
        window()->windowIcon().paint(&p, QRect(8,7,16,16));
        p.setPen(color(window()->isActiveWindow() ? "titlebar.text" : "titlebar.inactiveText", QPalette::WindowText));
        const QRect textRect(31,0,qMax(0,width()-31-3*46-8),height());
        p.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
                   fontMetrics().elidedText(window()->windowTitle(), Qt::ElideRight, textRect.width()));
    }
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && event->position().x() >= 28 && window()->windowHandle())
            window()->windowHandle()->startSystemMove();
        else if (event->button() == Qt::RightButton || (event->button() == Qt::LeftButton && event->position().x() < 28)) {
            QMenu menu; // The window may disappear during the nested popup loop.
            auto *restore = menu.addAction(i18nc("@action:inmenu", "Restore"), window(), &QWidget::showNormal);
            restore->setEnabled(window()->isMaximized());
            menu.addAction(i18nc("@action:inmenu", "Minimize"), window(), &QWidget::showMinimized);
            auto *maximize = menu.addAction(i18nc("@action:inmenu", "Maximize"), window(), &QWidget::showMaximized);
            maximize->setEnabled(!window()->isMaximized() && canMaximize(window()));
            menu.addSeparator();
            menu.addAction(i18nc("@action:inmenu", "Close"), window(), &QWidget::close);
            menu.exec(event->globalPosition().toPoint());
        }
    }
    void mouseDoubleClickEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) toggleMaximize(window());
    }
};

class Decoration final : public QObject
{
public:
    explicit Decoration(QMainWindow *window)
        : QObject(window), m_window(window), m_caption(new Caption(window)), m_margins(window->contentsMargins())
        , m_nativeDecorationFlags(window->windowFlags() & decorationFlags)
        , m_watcher(KConfigWatcher::create(KSharedConfig::openConfig(QStringLiteral("winixexplorerrc"))))
    {
        setObjectName(QStringLiteral("experienceWindowDecoration"));
        connect(m_watcher.data(), &KConfigWatcher::configChanged, this,
                [this](const KConfigGroup &group, const QByteArrayList &keys) {
                    if (group.name() == QLatin1String("ExplorerExperience") && keys.contains("WindowsStyleTitleBar")) apply();
                });
        qApp->installEventFilter(this);
        apply();
    }
private:
    void apply()
    {
        const bool enabled = KConfigGroup(KSharedConfig::openConfig(QStringLiteral("winixexplorerrc")),
                                          QStringLiteral("ExplorerExperience")).readEntry("WindowsStyleTitleBar", true);
        if (m_enabled != enabled || !m_initialized) {
            m_initialized = true;
            m_enabled = enabled;
            const bool visible = m_window->isVisible();
            const auto state = m_window->windowState();
            const auto geometry = m_window->geometry();
            // The host requests only a context-help hint on Linux. Native window
            // managers infer its normal controls; custom buttons need explicit hints.
            auto flags = m_window->windowFlags() & ~decorationFlags;
            flags |= enabled ? Qt::WindowFlags(Qt::FramelessWindowHint | Qt::WindowTitleHint
                | Qt::WindowSystemMenuHint | Qt::WindowMinimizeButtonHint | Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint)
                : m_nativeDecorationFlags;
            m_window->setWindowFlags(flags);
            m_window->setGeometry(geometry);
            m_window->setWindowState(state);
            if (visible) m_window->show();
        }
        refresh();
    }
    void refresh()
    {
        const bool show = m_enabled && !m_window->isFullScreen();
        const int edge = show && !m_window->isMaximized() ? 1 : 0;
        const auto margins = show ? m_margins + QMargins(edge,captionHeight,edge,edge) : m_margins;
        if (m_window->contentsMargins() != margins) m_window->setContentsMargins(margins);
        m_caption->setVisible(show);
        m_caption->setGeometry(m_margins.left(),m_margins.top(),
                               m_window->width()-m_margins.left()-m_margins.right(),captionHeight);
        m_caption->raise();
        m_caption->refresh();
    }
    bool eventFilter(QObject *object, QEvent *event) override
    {
        auto *widget = qobject_cast<QWidget *>(object);
        if (!widget || widget->window() != m_window) return false;
        if (object == m_window && (event->type() == QEvent::Resize || event->type() == QEvent::Show
            || event->type() == QEvent::WindowStateChange || event->type() == QEvent::WindowTitleChange
            || event->type() == QEvent::WindowIconChange || event->type() == QEvent::ActivationChange
            || event->type() == QEvent::PaletteChange || event->type() == QEvent::LayoutRequest)) refresh();
        if (!m_enabled || m_window->isMaximized() || m_window->isFullScreen()) return false;
        if (event->type() == QEvent::Show) widget->setMouseTracking(true);
        if (event->type() != QEvent::MouseMove && event->type() != QEvent::MouseButtonPress && event->type() != QEvent::Leave) return false;
        Qt::Edges edges;
        if (event->type() != QEvent::Leave) {
            const auto pos = m_window->mapFromGlobal(static_cast<QMouseEvent *>(event)->globalPosition().toPoint());
            if (m_window->rect().contains(pos)) {
                if (m_window->minimumWidth() < m_window->maximumWidth()) {
                    if (pos.x() < 5) edges |= Qt::LeftEdge;
                    else if (pos.x() >= m_window->width()-5) edges |= Qt::RightEdge;
                }
                if (m_window->minimumHeight() < m_window->maximumHeight()) {
                    if (pos.y() < 5) edges |= Qt::TopEdge;
                    else if (pos.y() >= m_window->height()-5) edges |= Qt::BottomEdge;
                }
            }
        }
        if (m_cursor && (!edges || m_cursor != widget)) { m_cursor->unsetCursor(); m_cursor.clear(); }
        if (edges && event->type() == QEvent::MouseMove) {
            const bool horizontal = edges & (Qt::LeftEdge | Qt::RightEdge);
            const bool vertical = edges & (Qt::TopEdge | Qt::BottomEdge);
            widget->setCursor(horizontal && vertical
                ? (edges == (Qt::LeftEdge|Qt::TopEdge) || edges == (Qt::RightEdge|Qt::BottomEdge) ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor)
                : horizontal ? Qt::SizeHorCursor : Qt::SizeVerCursor);
            m_cursor = widget;
        }
        if (edges && event->type() == QEvent::MouseButtonPress
            && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton && m_window->windowHandle())
            return m_window->windowHandle()->startSystemResize(edges);
        return false;
    }
    QMainWindow *m_window;
    Caption *m_caption;
    QMargins m_margins;
    Qt::WindowFlags m_nativeDecorationFlags;
    QSharedPointer<KConfigWatcher> m_watcher;
    QPointer<QWidget> m_cursor;
    bool m_enabled = false, m_initialized = false;
};
}

void ExplorerExperience::installWindowTitleBar(QMainWindow *window)
{
    if (!window->findChild<QObject *>(QStringLiteral("experienceWindowDecoration"), Qt::FindDirectChildrenOnly)) new Decoration(window);
}
