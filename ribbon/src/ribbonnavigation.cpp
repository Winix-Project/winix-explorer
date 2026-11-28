// SPDX-License-Identifier: GPL-2.0-or-later

#include "ribbonnavigation.h"
#include "ribbontheme.h"
#include "ribbonwindow.h"

#include <KActionCollection>
#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>
#include <KUrlComboBox>
#include <KUrlNavigator>

#include <QAbstractButton>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QShortcut>
#include <QToolBar>
#include <QToolButton>
#include <QWidgetAction>

#include <algorithm>

namespace
{
using namespace Qt::StringLiterals;

struct NavigationButton {
    QLatin1StringView action;
    const char *artwork;
    int width;
};

constexpr NavigationButton navigationButtons[] = {
    {QLatin1StringView("go_back"), "back", 35},
    {QLatin1StringView("go_forward"), "forward", 35},
    {QLatin1StringView("ribbon_history"), "nav-chevron", 26},
    {QLatin1StringView("go_up"), "up", 36},
    {QLatin1StringView("ribbon_address_history"), "nav-chevron", 30},
    {QLatin1StringView("view_redisplay"), "refresh", 32},
    {QLatin1StringView("ribbon_copy_folder_path"), "copy", 32},
};

constexpr int minimumSearchWidth = 120;
constexpr int defaultSearchWidth = 202;
constexpr int maximumSearchWidth = 480;
constexpr int searchGapWidth = 10;
constexpr int searchHandleEdgeWidth = 3;

class NavigationFrames final : public QWidget
{
    Q_OBJECT

public:
    explicit NavigationFrames(QToolBar &toolbar)
        : QWidget(&toolbar)
        , m_toolbar(toolbar)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setGeometry(toolbar.rect());
        toolbar.installEventFilter(this);
        connect(qApp, &QApplication::focusChanged, this, [this] { update(); });
        show();
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::Resize:
            if (watched == &m_toolbar) {
                setGeometry(m_toolbar.rect());
            }
            [[fallthrough]];
        case QEvent::Move:
        case QEvent::Show:
        case QEvent::Hide:
        case QEvent::PaletteChange:
            update();
            break;
        default:
            break;
        }
        return QWidget::eventFilter(watched, event);
    }

    void paintEvent(QPaintEvent *) override
    {
        const auto &palette = window()->palette();
        const QColor normal = Ribbon::fieldBorderColor(palette);
        const QColor accent = Ribbon::accentColor(palette);
        const auto *focus = QApplication::focusWidget();
        const auto *address = m_toolbar.findChild<QWidget *>(u"ribbonLocationBar"_s, Qt::FindDirectChildrenOnly);
        const auto *search = m_toolbar.findChild<QLineEdit *>(u"ribbonSearchBox"_s);
        const bool editingAddress = address && focus && address->isAncestorOf(focus)
            && (qobject_cast<const QLineEdit *>(focus) || qobject_cast<const QComboBox *>(focus));

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRect addressRect = addressBounds(address);
        if (!addressRect.isEmpty()) {
            drawFrame(painter, addressRect, editingAddress ? accent : normal);
        }
        if (search && search->isVisible() && search->window() == window()) {
            const QRect searchRect(search->mapTo(&m_toolbar, QPoint()), search->size());
            drawFrame(painter, searchRect, search == focus ? accent : normal);
        }
    }

private:
    static void drawFrame(QPainter &painter, const QRect &bounds, const QColor &color)
    {
        // Align the outer and inner edges of one continuous stroke to whole device pixels.
        const QTransform toDevice = painter.deviceTransform();
        const QRectF deviceBounds = toDevice.mapRect(QRectF(bounds));
        const qreal scale = toDevice.m11();
        const int width = qMax(1, qRound(scale));
        const qreal inset = width / 2.0;
        const QRectF stroke(QPointF(qRound(deviceBounds.left()) + inset, qRound(deviceBounds.top()) + inset),
                            QPointF(qRound(deviceBounds.right()) - inset, qRound(deviceBounds.bottom()) - inset));
        const qreal radius = (qRound(4 * scale) - inset) / scale;

        painter.setPen(QPen(color, width / scale));
        painter.drawRoundedRect(toDevice.inverted().mapRect(stroke), radius, radius);
    }

    QRect addressBounds(const QWidget *address) const
    {
        QRect bounds;
        for (auto *action : m_toolbar.actions()) {
            const auto *widget = m_toolbar.widgetForAction(action);
            if (widget && widget->isVisible() && (widget == address || widget->property("ribbonLocationControl").toBool())) {
                bounds |= widget->geometry();
            }
        }
        return bounds;
    }

    QToolBar &m_toolbar;
};

class SearchField final : public QWidget
{
public:
    explicit SearchField(QWidget *parent)
        : QWidget(parent)
        , m_layout(new QHBoxLayout(this))
        , m_handle(new QWidget(parent))
        , m_edit(new QLineEdit(this))
    {
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        const auto settings = KSharedConfig::openConfig()->group("Ribbon");
        const int width = std::clamp(settings.readEntry("SearchBoxWidth", defaultSearchWidth), minimumSearchWidth, maximumSearchWidth);
        setMaximumWidth(width + searchGapWidth);
        setFocusProxy(m_edit);
        // KXMLGUI gives unfocusable toolbar widgets TabFocus, which would also replace the editor's policy.
        setFocusPolicy(Qt::StrongFocus);
        m_edit->setMinimumWidth(minimumSearchWidth);
        m_handle->setObjectName(u"ribbonSearchResizeHandle"_s);
        m_handle->setCursor(Qt::SizeHorCursor);
        m_handle->setToolTip(i18nc("ribbon search box resize handle", "Drag to resize the search box"));
        m_handle->installEventFilter(this);
        m_layout->setSpacing(0);
        m_layout->addWidget(m_edit, 1);
        setHandleLeading(true);
    }

    ~SearchField() override
    {
        delete m_handle.data();
    }

    QLineEdit *lineEdit() const
    {
        return m_edit;
    }

    void setHandleLeading(bool leading)
    {
        m_handleLeading = leading;
        const bool left = handleOnLeft();
        m_layout->setContentsMargins(left ? searchGapWidth : 0, 0, left ? 0 : searchGapWidth, 0);
        QMetaObject::invokeMethod(this, &SearchField::updateHandleGeometry, Qt::QueuedConnection);
    }

    QSize sizeHint() const override
    {
        return {maximumWidth(), QWidget::sizeHint().height()};
    }

protected:
    bool event(QEvent *event) override
    {
        const bool handled = QWidget::event(event);
        switch (event->type()) {
        case QEvent::LayoutDirectionChange:
            setHandleLeading(m_handleLeading);
            break;
        case QEvent::Show:
        case QEvent::Move:
        case QEvent::Resize:
            QMetaObject::invokeMethod(this, &SearchField::updateHandleGeometry, Qt::QueuedConnection);
            break;
        case QEvent::Hide:
            if (m_handle) {
                m_handle->hide();
            }
            m_dragStartWidth = 0;
            break;
        case QEvent::EnabledChange:
            if (m_handle) {
                m_handle->setEnabled(isEnabled());
            }
            break;
        default:
            break;
        }
        return handled;
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == m_handle) {
            switch (event->type()) {
            case QEvent::MouseButtonDblClick:
            case QEvent::MouseButtonPress: {
                const auto *mouse = static_cast<QMouseEvent *>(event);
                if (mouse->button() == Qt::LeftButton) {
                    m_dragStartX = mouse->globalPosition().x();
                    m_dragStartWidth = m_edit->width();
                    m_dragStartMaximumWidth = maximumWidth();
                    return true;
                }
                break;
            }
            case QEvent::MouseMove: {
                const auto *mouse = static_cast<QMouseEvent *>(event);
                if (m_dragStartWidth && mouse->buttons().testFlag(Qt::LeftButton)) {
                    // A handle on the left grows the field when dragged left.
                    const int direction = handleOnLeft() ? -1 : 1;
                    const int delta = qRound(mouse->globalPosition().x() - m_dragStartX) * direction;
                    const int width = std::clamp(m_dragStartWidth + delta, minimumSearchWidth, maximumSearchWidth);
                    setMaximumWidth(delta == 0 ? m_dragStartMaximumWidth : width + searchGapWidth);
                    return true;
                }
                break;
            }
            case QEvent::MouseButtonRelease:
                if (static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton) {
                    if (m_dragStartWidth && maximumWidth() != m_dragStartMaximumWidth) {
                        auto settings = KSharedConfig::openConfig()->group("Ribbon");
                        settings.writeEntry("SearchBoxWidth", maximumWidth() - searchGapWidth);
                        settings.sync();
                    }
                    m_dragStartWidth = 0;
                    return true;
                }
                break;
            default:
                break;
            }
        }
        return QWidget::eventFilter(watched, event);
    }

private:
    bool handleOnLeft() const
    {
        return m_handleLeading != isRightToLeft();
    }

    void updateHandleGeometry()
    {
        if (!m_handle || !isVisible()) {
            return;
        }

        const bool left = handleOnLeft();
        QRect hitArea(left ? x() : x() + width() - searchGapWidth, y(), searchGapWidth, height());
        const QPoint adjacentEdge(left ? hitArea.left() - 1 : hitArea.right() + 1, hitArea.center().y());
        const auto *toolbar = qobject_cast<QToolBar *>(parentWidget());
        const bool bordersAddress = toolbar && std::ranges::any_of(toolbar->actions(), [toolbar, adjacentEdge](QAction *action) {
            const auto *widget = toolbar->widgetForAction(action);
            return widget && widget->isVisible() && widget->geometry().contains(adjacentEdge)
                && (widget->objectName() == u"ribbonLocationBar" || widget->property("ribbonLocationControl").toBool());
        });
        const int addressOverlap = bordersAddress ? searchHandleEdgeWidth : 0;
        hitArea.adjust(left ? -addressOverlap : -searchHandleEdgeWidth, 0, left ? searchHandleEdgeWidth : addressOverlap, 0);

        // A toolbar child can receive mouse events over the adjacent address control.
        m_handle->setGeometry(hitArea);
        m_handle->raise();
        m_handle->show();
    }

    QHBoxLayout *const m_layout;
    const QPointer<QWidget> m_handle;
    QLineEdit *const m_edit;
    bool m_handleLeading = true;
    int m_dragStartWidth = 0;
    int m_dragStartMaximumWidth = 0;
    qreal m_dragStartX = 0;
};

class SearchAction final : public QWidgetAction
{
public:
    SearchAction(RibbonWindow &ribbon, QAction *find, QObject *parent)
        : QWidgetAction(parent)
        , m_ribbon(ribbon)
        , m_find(find)
    {
        setText(i18nc("ribbon toolbar action", "Search Box"));
        setIcon(Ribbon::icon("search"));
        setEnabled(find->isEnabled());
        connect(find, &QAction::changed, this, [this] { setEnabled(m_find->isEnabled()); });
        connect(this, &QAction::triggered, find, &QAction::trigger);
    }

protected:
    QWidget *createWidget(QWidget *parent) override
    {
        auto *field = new SearchField(parent);
        auto *edit = field->lineEdit();
        edit->setObjectName(QStringLiteral("ribbonSearchBox"));
        edit->setAccessibleName(i18nc("ribbon search box", "Search"));
        edit->setClearButtonEnabled(true);
        auto *searchIcon = edit->addAction(Ribbon::icon("search"), QLineEdit::TrailingPosition);
        connect(this, &QAction::changed, searchIcon, [this, searchIcon] { searchIcon->setIcon(icon()); });
        auto sync = [edit, this, previousQuery = QString()]() mutable {
            const auto state = m_ribbon.context();
            const auto hint = state.locationName.isEmpty() ? i18nc("ribbon search box", "Search")
                                                           : i18nc("ribbon search box", "Search %1", state.locationName);
            edit->setPlaceholderText(hint);
            if ((!edit->hasFocus() || previousQuery != state.searchText) && edit->text() != state.searchText) {
                edit->setText(state.searchText);
            }
            previousQuery = state.searchText;
        };
        connect(&m_ribbon, &RibbonWindow::contextChanged, edit, sync);
        connect(edit, &QLineEdit::editingFinished, edit, [edit, this] {
            const auto query = edit->text().trimmed();
            if (query != m_ribbon.context().searchText) {
                edit->setText(m_ribbon.context().searchText);
            }
        });
        connect(edit, &QLineEdit::returnPressed, edit, [edit, this] {
            const auto query = edit->text().trimmed();
            if (!query.isEmpty()) {
                m_ribbon.submitSearch(query);
            }
        });
        connect(edit, &QLineEdit::textEdited, edit, [this](const QString &text) {
            if (text.isEmpty() && !m_ribbon.context().searchText.isEmpty()) {
                m_ribbon.submitSearch({});
            }
        });
        auto *escape = new QShortcut(QKeySequence(Qt::Key_Escape), edit);
        escape->setContext(Qt::WidgetShortcut);
        connect(escape, &QShortcut::activated, edit, [edit, this] {
            m_ribbon.submitSearch({});
            edit->clear();
        });
        sync();
        return field;
    }

private:
    RibbonWindow &m_ribbon;
    QAction *m_find;
};
}

QIcon Ribbon::icon(const char *name)
{
    if (!name || !*name) {
        return {};
    }
    const auto scheme = qApp->palette().color(QPalette::Window).lightness() < 128 ? QStringLiteral("dark") : QStringLiteral("light");
    return QIcon(QStringLiteral(":/winixexplorer/ribbon/icons/%1/%2.svg").arg(scheme, QString::fromLatin1(name)));
}

void Ribbon::registerNavigation(KActionCollection &actions, RibbonWindow &ribbon)
{
    auto *find = actions.action(u"edit_find"_s);
    actions.addAction(u"ribbon_search_box"_s, new SearchAction(ribbon, find, &actions));

    auto *history = actions.action(u"ribbon_history"_s);
    auto *addressHistory = actions.addAction(u"ribbon_address_history"_s);
    addressHistory->setText(i18nc("ribbon toolbar action", "Recent Locations"));
    addressHistory->setMenu(history->menu());
    addressHistory->setEnabled(history->isEnabled());
    QObject::connect(history, &QAction::changed, addressHistory, [history, addressHistory] {
        addressHistory->setEnabled(history->isEnabled());
    });

    auto *copyFolderPath = actions.addAction(u"ribbon_copy_folder_path"_s);
    copyFolderPath->setText(i18nc("@action:intoolbar", "Copy Folder Path"));
    copyFolderPath->setIcon(Ribbon::icon("copy"));
    QObject::connect(copyFolderPath, &QAction::triggered, &ribbon, [&ribbon] {
        const auto location = ribbon.context().location;
        if (location.isValid()) {
            const auto path = location.isLocalFile() ? location.toLocalFile() : location.toDisplayString(QUrl::RemovePassword);
            QApplication::clipboard()->setText(path);
        }
    });
}

void Ribbon::styleNavigation(QToolBar &toolbar)
{
    toolbar.setProperty("ribbonNavigation", true);
    toolbar.setAllowedAreas(Qt::TopToolBarArea);
    toolbar.setMovable(false);
    toolbar.setFloatable(false);
    toolbar.setMinimumHeight(54);
    const QSize iconSize(16, 16);
    toolbar.setIconSize(iconSize);
    const bool rtl = toolbar.layoutDirection() == Qt::RightToLeft;
    toolbar.setProperty("ribbonRtl", rtl);
    const auto *joinLeading = rtl ? "ribbonJoinRight" : "ribbonJoinLeft";
    const auto *joinTrailing = rtl ? "ribbonJoinLeft" : "ribbonJoinRight";
    auto *frames = toolbar.findChild<NavigationFrames *>(Qt::FindDirectChildrenOnly);
    if (!frames) {
        frames = new NavigationFrames(toolbar);
    }
    QWidget *previousAddressPart = nullptr;
    bool addressBeforeSearch = false;
    for (auto *entry : toolbar.actions()) {
        auto *widget = toolbar.widgetForAction(entry);
        const auto name = entry->objectName();
        const bool breadcrumbs = name == u"url_navigators";
        const bool addressHistory = name == u"ribbon_address_history";
        const bool addressControl = addressHistory || name == u"view_redisplay" || name == u"ribbon_copy_folder_path";
        if (breadcrumbs && widget) {
            addressBeforeSearch = entry->isVisible();
            widget->setObjectName(u"ribbonLocationBar"_s);
            widget->setMinimumHeight(36);
            widget->setSizePolicy(widget->sizePolicy().horizontalPolicy(), QSizePolicy::Fixed);
        }
        for (const auto &[action, artwork, width] : navigationButtons) {
            if (name != action) {
                continue;
            }
            const char *directionalArtwork = artwork;
            if (rtl && action == QLatin1StringView("go_back")) {
                directionalArtwork = "forward";
            } else if (rtl && action == QLatin1StringView("go_forward")) {
                directionalArtwork = "back";
            }
            // KDE syncs the button from its action whenever history or tooltips change.
            entry->setIcon(Ribbon::icon(directionalArtwork));
            if (auto *button = qobject_cast<QToolButton *>(widget)) {
                button->setProperty("ribbonNavIcon", true);
                button->setFixedSize(width, 36);
                button->setIcon(entry->icon());
                button->setIconSize(iconSize);
                button->setToolButtonStyle(Qt::ToolButtonIconOnly);
                if (addressHistory) {
                    button->setPopupMode(QToolButton::InstantPopup);
                }
            }
            break;
        }
        if (name == u"ribbon_search_box") {
            entry->setIcon(Ribbon::icon("search"));
            if (widget) {
                auto *field = static_cast<SearchField *>(widget);
                field->setHandleLeading(addressBeforeSearch);
                field->lineEdit()->installEventFilter(frames);
                field->installEventFilter(frames);
            }
        }
        // Keep custom action order and join only visible adjacent address controls.
        const bool joins = widget && entry->isVisible() && previousAddressPart && addressControl;
        if (widget && (breadcrumbs || addressControl)) {
            widget->installEventFilter(frames);
            widget->setProperty("ribbonJoinLeft", false);
            widget->setProperty("ribbonJoinRight", false);
            widget->setProperty(joinLeading, joins);
            widget->setProperty("ribbonLocationControl", joins);
        }
        if (joins) {
            previousAddressPart->setProperty(joinTrailing, true);
        }
        if (entry->isVisible()) {
            previousAddressPart = breadcrumbs || joins ? widget : nullptr;
        }
    }
    frames->raise();
    frames->update();
}

void Ribbon::styleAddressFields(QWidget &window, QObject &paintFilter)
{
    auto *address = window.findChild<QWidget *>(u"ribbonLocationBar"_s);
    if (!address) {
        return;
    }
    const auto *toolbar = qobject_cast<QToolBar *>(address->parentWidget());
    const bool inRibbon = toolbar && toolbar->property("ribbonNavigation").toBool();
    for (auto *editor : address->findChildren<QLineEdit *>()) {
        editor->setClearButtonEnabled(!inRibbon);
    }
    for (auto *navigator : address->findChildren<KUrlNavigator *>()) {
        auto *editor = navigator->editor();
        if (inRibbon) {
            navigator->installEventFilter(&paintFilter);
            editor->installEventFilter(&paintFilter);
        } else {
            navigator->removeEventFilter(&paintFilter);
            editor->removeEventFilter(&paintFilter);
        }
        // In breadcrumb mode this button fills the space that opens the editor on click.
        for (auto *button : navigator->findChildren<QAbstractButton *>(Qt::FindDirectChildrenOnly)) {
            if (button->inherits("KDEPrivate::KUrlNavigatorToggleButton")) {
                if (inRibbon) {
                    button->installEventFilter(&paintFilter);
                    QObject::connect(navigator, &KUrlNavigator::editableStateChanged, button, &QWidget::setHidden, Qt::UniqueConnection);
                } else {
                    button->removeEventFilter(&paintFilter);
                    QObject::disconnect(navigator, &KUrlNavigator::editableStateChanged, button, &QWidget::setHidden);
                }
                button->setHidden(inRibbon && navigator->isUrlEditable());
                break;
            }
        }
    }
}

#include "ribbonnavigation.moc"
