// SPDX-License-Identifier: GPL-2.0-or-later

#include "ribboncomputer.h"
#include "ribbonnavigation.h"
#include "ribbonpages.h"
#include "ribbonwindow.h"

#include <KActionCollection>
#include <KLocalizedString>

#include <QAction>
#include <QPointer>

#include <algorithm>

namespace
{
// The location plugin owns operations and their availability. Persistent proxies
// let XMLGUI save customization independently of tabs, split views and page lifetime.
class ComputerAction final : public QAction
{
public:
    ComputerAction(const Ribbon::Command &command, KActionCollection &actions, RibbonWindow &window)
        : QAction(&window)
        , m_window(window)
    {
        const auto id = QString::fromLatin1(command.id);
        setText(i18nc("@action:intoolbar computer command in toolbar editor", "Computer: %1",
                      QString(command.text).replace(QLatin1Char('\n'), QLatin1Char(' '))));
        setIcon(Ribbon::icon(command.icon));
        actions.addAction(id, this);
        connect(&window, &RibbonWindow::contextChanged, this, [this] { bind(); });
        connect(this, &QAction::triggered, this, [this] {
            // Resolve again at activation so a stale button cannot target another page.
            bind();
            if (m_source && m_source->isEnabled()) {
                m_source->trigger();
            }
        });
        bind();
    }

private:
    void sync()
    {
        setEnabled(m_source && m_source->isEnabled());
        setToolTip(m_source ? m_source->toolTip() : m_unavailableMessage);
    }

    void bind()
    {
        const auto state = m_window.context();
        m_unavailableMessage = state.location.scheme() == QLatin1String("thispc")
            ? i18nc("@info:tooltip", "This command is unavailable in the installed This PC plugin")
            : i18nc("@info:tooltip", "Available in This PC");
        QAction *source = nullptr;
        if (state.location.scheme() == QLatin1String("thispc")) {
            const auto found = std::find_if(state.locationActions.cbegin(), state.locationActions.cend(), [this](const QAction *entry) {
                return entry && entry->objectName() == objectName();
            });
            if (found != state.locationActions.cend()) {
                source = *found;
            }
        }
        if (m_source != source) {
            disconnect(m_changed);
            disconnect(m_destroyed);
            m_source = source;
            if (source) {
                m_changed = connect(source, &QAction::changed, this, [this] { sync(); });
                m_destroyed = connect(source, &QObject::destroyed, this, [this] {
                    m_source.clear();
                    sync();
                });
            }
        }
        sync();
    }

    RibbonWindow &m_window;
    QPointer<QAction> m_source;
    QString m_unavailableMessage;
    QMetaObject::Connection m_changed;
    QMetaObject::Connection m_destroyed;
};
}

void Ribbon::registerComputerActions(KActionCollection &actions, RibbonWindow &window)
{
    for (const auto &command : commands(Page::Computer)) {
        new ComputerAction(command, actions, window);
    }
}
