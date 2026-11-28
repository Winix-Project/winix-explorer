// SPDX-License-Identifier: GPL-2.0-or-later

#include "ribbonpage.h"
#include "ribbonnavigation.h"

#include <KActionMenu>
#include <KLocalizedString>
#include <KSelectAction>
#include <KToolBarPopupAction>

#include <QAction>
#include <QCheckBox>
#include <QEvent>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QMenu>
#include <QResizeEvent>
#include <QStyle>
#include <QTextLayout>
#include <QToolButton>
#include <QWidgetAction>

#include <algorithm>

namespace
{
using Ribbon::Presentation;

bool isGallery(Presentation presentation)
{
    return presentation == Presentation::Gallery || presentation == Presentation::LayoutGallery;
}

QString largeCaption(const QString &source, const QFont &font)
{
    // Preserve deliberately authored one/two/three-line captions.
    if (source.contains(QLatin1Char('\n')) && source.count(QLatin1Char('\n')) < 3) {
        return source;
    }
    const auto text = source.simplified();
    const QFontMetrics metrics(font);
    const int width = metrics.size(Qt::TextShowMnemonic, text).width();
    if (width <= metrics.horizontalAdvance(QStringLiteral("MMMM"))) {
        return text;
    }
    const int preferredWidth = metrics.horizontalAdvance(QStringLiteral("MMMMMMMM"));
    const int preferredLines = width > 2 * preferredWidth ? 3 : 2;
    auto wrapMode = QTextOption::WordWrap;
    for (const auto &word : text.split(QLatin1Char(' '))) {
        if (metrics.size(Qt::TextShowMnemonic, word).width() > preferredWidth * 1.6) {
            wrapMode = QTextOption::WrapAtWordBoundaryOrAnywhere;
            break;
        }
    }
    const auto linesAt = [&](int lineWidth) {
        QTextLayout layout(text, font);
        QTextOption option;
        option.setWrapMode(wrapMode);
        layout.setTextOption(option);
        QStringList lines;
        layout.beginLayout();
        for (auto line = layout.createLine(); line.isValid(); line = layout.createLine()) {
            line.setLineWidth(lineWidth);
            lines.append(text.mid(line.textStart(), line.textLength()).trimmed());
            if (lines.size() > preferredLines) {
                break;
            }
        }
        layout.endLayout();
        return lines;
    };
    // The narrowest word-aware layout fitting the preferred line count balances
    // the caption. QTextLayout also keeps Arabic shaping and grapheme boundaries.
    int low = 1;
    int high = qMax(width, 1);
    while (low < high) {
        const int middle = low + (high - low) / 2;
        if (linesAt(middle).size() <= preferredLines) {
            high = middle;
        } else {
            low = middle + 1;
        }
    }
    return linesAt(low).join(QLatin1Char('\n'));
}

class LargeCaptionLabel final : public QLabel
{
public:
    using QLabel::QLabel;

    void setCaption(const QString &text)
    {
        m_caption = text;
        setText(largeCaption(text, font()));
    }

protected:
    bool event(QEvent *event) override
    {
        const bool handled = QLabel::event(event);
        if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange || event->type() == QEvent::Polish) {
            setText(largeCaption(m_caption, font()));
        }
        return handled;
    }

private:
    QString m_caption;
};

class CommandButton final : public QToolButton
{
public:
    explicit CommandButton(QWidget *parent) : QToolButton(parent) {}

    void setCaption(const QString &text, bool wrap)
    {
        m_caption = text;
        m_wrapCaption = wrap;
        setText(wrap ? largeCaption(text, font()) : text);
    }

    QSize sizeHint() const override
    {
        auto hint = QToolButton::sizeHint();
        const bool large = toolButtonStyle() == Qt::ToolButtonTextUnderIcon;
        const auto label = text();
        const auto metrics = fontMetrics();
        if (large) {
            const auto labelSize = metrics.size(Qt::TextShowMnemonic, label);
            hint.setWidth(qMax(hint.width(), qMax(labelSize.width(), iconSize().width()) + (menu() ? 18 : 10)));
            hint.setHeight(qMax(hint.height(), iconSize().height() + labelSize.height() + 8));
        } else {
            if (menu() && popupMode() == QToolButton::InstantPopup) {
                hint.rwidth() += 7;
            }
            const int verticalInset = property("ribbonLayoutButton").toBool() ? 6 : 2;
            hint.setHeight(qMax(metrics.size(Qt::TextShowMnemonic, label).height(), iconSize().height()) + verticalInset);
        }
        return hint;
    }

    QSize minimumSizeHint() const override
    {
        return sizeHint();
    }

    void refreshWidth()
    {
        if (m_wrapCaption) {
            setText(largeCaption(m_caption, font()));
        }
        if (toolButtonStyle() == Qt::ToolButtonTextUnderIcon) {
            setMinimumWidth(sizeHint().width());
        }
    }

protected:
    bool event(QEvent *event) override
    {
        const bool handled = QToolButton::event(event);
        if (event->type() == QEvent::Polish || event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
            refreshWidth();
        }
        return handled;
    }

private:
    QString m_caption;
    bool m_wrapCaption = false;
};

QMenu *actionMenu(QAction &action)
{
    if (auto *popup = qobject_cast<KToolBarPopupAction *>(&action)) {
        return popup->popupMenu();
    }
    if (auto *select = qobject_cast<KSelectAction *>(&action)) {
        return select->menu();
    }
    return action.menu();
}

// QWidgetActions (for example WinixExplorer's zoom controls) keep their native widgets.
// Release through the action before deleting the surrounding Ribbon group.
class WidgetActionControl final : public QWidget
{
public:
    WidgetActionControl(QWidgetAction &action, bool large, QWidget *parent)
        : QWidget(parent), m_action(&action), m_widget(action.requestWidget(this))
    {
        setObjectName(action.objectName());
        setProperty("ribbonNativeControl", true);
        setProperty("ribbonLarge", large);
        QBoxLayout *layout = large ? static_cast<QBoxLayout *>(new QVBoxLayout(this)) : new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        if (large) {
            setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
            layout->addStretch();
        }
        if (m_widget) {
            layout->addWidget(m_widget);
            m_widget->show();
        }
        if (large) {
            layout->addStretch();
            auto *label = new LargeCaptionLabel(this);
            label->setTextFormat(Qt::PlainText);
            label->setAlignment(Qt::AlignCenter);
            layout->addWidget(label);
            const auto sync = [this, label, &action] {
                label->setCaption(action.iconText());
                setEnabled(action.isEnabled());
                setToolTip(action.toolTip());
            };
            QObject::connect(&action, &QAction::changed, this, sync);
            QObject::connect(&action, &QObject::destroyed, this, &QWidget::hide);
            sync();
        }
    }

    ~WidgetActionControl() override
    {
        if (m_action && m_widget) {
            m_action->releaseWidget(m_widget);
        }
    }

private:
    QPointer<QWidgetAction> m_action;
    QPointer<QWidget> m_widget;
};

QWidget *makeControl(QAction &action, const Ribbon::Command &command, QWidget *parent)
{
    if (auto *widgetAction = qobject_cast<QWidgetAction *>(&action); widgetAction && !actionMenu(action)) {
        return new WidgetActionControl(*widgetAction, command.presentation == Presentation::Large, parent);
    }
    if (command.presentation == Presentation::Check) {
        auto *check = new QCheckBox(command.text, parent);
        check->setFocusPolicy(Qt::TabFocus);
        const auto sync = [check, &action] {
            check->setChecked(action.isChecked());
            check->setEnabled(action.isEnabled());
            check->setToolTip(action.toolTip());
        };
        QObject::connect(&action, &QAction::changed, check, sync);
        QObject::connect(&action, &QObject::destroyed, check, &QWidget::hide);
        QObject::connect(check, &QCheckBox::clicked, &action, &QAction::trigger);
        sync();
        check->setObjectName(action.objectName());
        check->setContextMenuPolicy(Qt::NoContextMenu);
        return check;
    }

    auto *button = new CommandButton(parent);
    button->setObjectName(action.objectName());
    button->setProperty("ribbonCommand", true);
    button->setProperty("ribbonLarge", command.presentation == Presentation::Large);
    button->setProperty("ribbonGallery", isGallery(command.presentation));
    button->setFocusPolicy(Qt::TabFocus);
    const bool large = command.presentation == Presentation::Large;
    button->setIconSize(large ? QSize(24, 24) : QSize(15, 15));
    button->setToolButtonStyle(large ? Qt::ToolButtonTextUnderIcon : Qt::ToolButtonTextBesideIcon);
    if (large) {
        button->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    }
    const auto artwork = Ribbon::icon(command.icon);
    const auto sync = [button, &action, command, artwork, large] {
        const auto text = command.text.isEmpty() ? action.iconText() : command.text;
        button->setCaption(text, large && command.text.isEmpty());
        button->setAccessibleName(QString(text).replace(QLatin1Char('\n'), QLatin1Char(' ')));
        button->setEnabled(action.isEnabled());
        button->setCheckable(action.isCheckable());
        button->setChecked(action.isChecked());
        button->setToolTip(action.toolTip());
        auto icon = artwork.isNull() ? action.icon() : artwork;
        if (large && icon.isNull()) {
            // Several standard WinixExplorer actions, such as Rating, have no icon.
            icon = QIcon::fromTheme(action.objectName().contains(QLatin1String("rating"))
                                       ? QStringLiteral("rating") : QStringLiteral("applications-other"));
            if (icon.isNull()) {
                icon = button->style()->standardIcon(QStyle::SP_FileIcon);
            }
        }
        button->setIcon(icon);

        QMenu *menu = actionMenu(action);
        button->setProperty("hasMenu", menu != nullptr);
        if (button->menu() != menu) {
            button->setMenu(menu);
            if (auto *actionWithMenu = qobject_cast<KActionMenu *>(&action)) {
                button->setPopupMode(actionWithMenu->popupMode());
            } else {
                button->setPopupMode(QToolButton::InstantPopup);
            }
        }
        button->refreshWidth();
        button->updateGeometry();
    };
    QObject::connect(&action, &QAction::changed, button, sync);
    QObject::connect(&action, &QObject::destroyed, button, &QWidget::hide);
    QObject::connect(button, &QToolButton::clicked, &action, &QAction::trigger);
    sync();
    return button;
}

struct Group {
    QString title;
    QList<QPair<QAction *, Ribbon::Command>> entries;
};

QWidget *makeGroup(Ribbon::Page page, const Group &group, QWidget *parent)
{
    auto *frame = new QFrame(parent);
    frame->setProperty("ribbonGroup", true);
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(3, 4, 3, 3);
    layout->setSpacing(1);

    auto *grid = new QGridLayout;
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(2);
    grid->setVerticalSpacing(0);
    layout->addLayout(grid, 1);
    for (int row = 0; row < 3; ++row) {
        grid->setRowMinimumHeight(row, 19);
        grid->setRowStretch(row, 1);
    }

    const bool viewGallery = page == Ribbon::Page::View;
    QGridLayout *gallery = nullptr;
    int column = 0;
    int row = 0;
    int galleryIndex = 0;
    for (const auto &[action, command] : group.entries) {
        if (action->property("ribbonSpacer").toBool()) {
            grid->setColumnStretch(column++, 1);
            row = 0;
            gallery = nullptr;
            continue;
        }
        if (action->isSeparator()) {
            gallery = nullptr;
            if (row > 0) {
                ++column;
                row = 0;
            }
            auto *separator = new QFrame(frame);
            separator->setFrameShape(QFrame::VLine);
            grid->addWidget(separator, 0, column++, 3, 1);
            continue;
        }

        auto *control = makeControl(*action, command, frame);
        control->setProperty("ribbonOverflowItem", true);
        if (isGallery(command.presentation)) {
            if (!gallery) {
                if (row > 0) {
                    ++column;
                    row = 0;
                }
                if (viewGallery) {
                    gallery = new QGridLayout;
                    // Make room for the wider button backgrounds without shifting their icons or labels.
                    gallery->setContentsMargins(2, 0, 2, 0);
                    gallery->setHorizontalSpacing(4);
                    gallery->setVerticalSpacing(command.presentation == Presentation::LayoutGallery ? 1 : 2);
                    grid->addLayout(gallery, 0, column++, 3, 1, Qt::AlignTop);
                } else {
                    auto *box = new QFrame(frame);
                    box->setObjectName(QStringLiteral("ribbonGallery"));
                    gallery = new QGridLayout(box);
                    gallery->setContentsMargins(2, 1, 2, 1);
                    gallery->setHorizontalSpacing(5);
                    gallery->setVerticalSpacing(0);
                    grid->addWidget(box, 0, column++, 3, 1, Qt::AlignVCenter);
                }
                galleryIndex = 0;
            }
            if (viewGallery) {
                control->setProperty("ribbonLayoutButton", true);
                control->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
            }
            gallery->addWidget(control, galleryIndex % 3, galleryIndex / 3);
            ++galleryIndex;
            continue;
        }

        gallery = nullptr;
        if (command.presentation == Presentation::Large) {
            if (row > 0) {
                ++column;
                row = 0;
            }
            grid->addWidget(control, 0, column++, 3, 1);
        } else {
            grid->addWidget(control, row++, column);
            if (row == 3) {
                ++column;
                row = 0;
            }
        }
    }

    // Reserve the caption line in groups without a title so all command rows align.
    auto *caption = new QLabel(group.title.isEmpty() ? QStringLiteral(" ") : group.title, frame);
    caption->setObjectName(QStringLiteral("ribbonGroupCaption"));
    caption->setProperty("ribbonOverflowItem", true);
    caption->setAlignment(Qt::AlignCenter);
    caption->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    layout->addWidget(caption);
    return frame;
}

}

RibbonPage::RibbonPage(QWidget *parent)
    : QWidget(parent)
    , m_content(new QWidget(this))
    , m_layout(new QHBoxLayout(m_content))
{
    setObjectName(QStringLiteral("ribbonPage"));
    setContextMenuPolicy(Qt::DefaultContextMenu);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_content->setObjectName(QStringLiteral("ribbonPageContent"));
    m_content->installEventFilter(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);
}

void RibbonPage::rebuild(Ribbon::Page page, const QList<QAction *> &actions, QWidgetAction *searchTools, bool largeTools)
{
    clearPage();
    setLayoutDirection(window()->layoutDirection());
    // Leave a visible inset before the first native Search command.
    const int leadingInset = page == Ribbon::Page::Search ? 8 : 0;
    const bool rtl = layoutDirection() == Qt::RightToLeft;
    m_layout->setContentsMargins(rtl ? 0 : leadingInset, 0, rtl ? leadingInset : 0, 0);
    const auto definitions = Ribbon::commands(page);
    QList<Group> groups;
    const auto flushGroups = [this, page, &groups] {
        for (const auto &group : groups) {
            m_layout->addWidget(makeGroup(page, group, m_content));
        }
        groups.clear();
    };
    for (auto *action : actions) {
        if (!action->isVisible()) {
            continue;
        }
        if (searchTools && action->objectName() == QLatin1String("ribbon_search_tools")) {
            flushGroups();
            m_searchTools = searchTools;
            m_searchToolsWidget = searchTools->requestWidget(m_content);
            if (m_searchToolsWidget) {
                m_searchToolsWidget->setLayoutDirection(window()->layoutDirection());
                // Native search commands overflow individually like other Ribbon tools.
                // The owner keeps the widgets, connections and search state intact.
                for (auto *button : m_searchToolsWidget->findChildren<QToolButton *>()) {
                    const auto artwork = button->property("ribbonIcon").toByteArray();
                    if (!artwork.isEmpty()) {
                        const auto icon = Ribbon::icon(artwork.constData());
                        if (auto *action = button->defaultAction()) {
                            action->setIcon(icon);
                        } else {
                            button->setIcon(icon);
                        }
                    }
                }
                m_layout->addWidget(m_searchToolsWidget);
                m_searchToolsWidget->show();
            }
            continue;
        }
        const auto it = std::find_if(definitions.cbegin(), definitions.cend(), [action](const auto &entry) {
            return action->objectName() == QString::fromLatin1(entry.id);
        });
        const Ribbon::Command command = it != definitions.cend()
            ? *it
            : Ribbon::Command{nullptr, i18nc("ribbon group", "Custom"), {}, nullptr, largeTools ? Presentation::Large : Presentation::Small};
        const bool customElement = action->isSeparator() || action->property("ribbonSpacer").toBool();
        if (groups.isEmpty() || (!customElement && groups.last().title != command.group)) {
            groups.append({command.group, {}});
        }
        groups.last().entries.append({action, command});
    }
    flushGroups();
    if (m_layout->count() == 0) {
        auto *hint = new QLabel(i18nc("ribbon empty tab", "Add tools using Configure Toolbars."), m_content);
        hint->setContentsMargins(12, 0, 12, 0);
        hint->setProperty("ribbonOverflowItem", true);
        m_layout->addWidget(hint);
    }
    m_layout->addStretch();
    for (auto *item : m_content->findChildren<QWidget *>()) {
        if (item->property("ribbonOverflowItem").toBool()) {
            auto policy = item->sizePolicy();
            policy.setRetainSizeWhenHidden(true);
            item->setSizePolicy(policy);
        }
    }
    updateOverflow();
    updateGeometry();
}

QSize RibbonPage::sizeHint() const
{
    auto hint = m_layout->sizeHint();
    hint.setHeight(qMax(88, m_layout->minimumSize().height()));
    return hint;
}

QSize RibbonPage::minimumSizeHint() const
{
    // The toolbar may shrink independently of the natural command width.
    return {0, sizeHint().height()};
}

void RibbonPage::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateOverflow();
}

bool RibbonPage::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_content && event->type() == QEvent::LayoutRequest) {
        updateOverflow();
        updateGeometry();
    }
    return QWidget::eventFilter(watched, event);
}

void RibbonPage::updateOverflow()
{
    // Lay out the entire page at its natural minimum width. Hidden commands
    // retain their slots, so resizing never squeezes labels or moves later tools
    // into the gaps. There is no scroll offset, including for wheel/focus input.
    const int contentWidth = qMax(width(), m_layout->minimumSize().width());
    const int left = layoutDirection() == Qt::RightToLeft ? width() - contentWidth : 0;
    m_content->setGeometry(left, 0, contentWidth, height());
    m_layout->activate();
    for (auto *item : m_content->findChildren<QWidget *>()) {
        if (!item->property("ribbonOverflowItem").toBool()) {
            continue;
        }
        const QRect bounds(item->mapTo(this, QPoint()), item->size());
        // Hide the whole interactive control, including its icon, text and menu
        // arrow. QWidgetAction widgets are treated as one indivisible control.
        const bool fits = rect().contains(bounds);
        if (item->isHidden() == fits) {
            item->setVisible(fits);
        }
    }
}

RibbonPage::~RibbonPage()
{
    clearPage();
}

void RibbonPage::clearPage()
{
    if (m_searchTools && m_searchToolsWidget) {
        m_layout->removeWidget(m_searchToolsWidget);
        m_searchTools->releaseWidget(m_searchToolsWidget);
    }
    m_searchTools.clear();
    m_searchToolsWidget.clear();
    while (auto *item = m_layout->takeAt(0)) {
        delete item->widget();
        delete item;
    }
}

