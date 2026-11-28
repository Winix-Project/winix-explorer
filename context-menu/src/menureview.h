// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QPointer>
#include <QString>

class QAction;
class QMenu;

namespace ContextMenu
{
QString commandKey(const QAction &action);

struct Row {
    bool radioIndicator = false;
    bool showIcon = false;
    bool suppressIcon = false;
};

struct Layout {
    Layout() = default;
    Layout(const Layout &) = delete;
    Layout &operator=(const Layout &) = delete;
    ~Layout();
    QHash<const QAction *, Row> rows;
    QList<QPointer<QAction>> original;
    QList<QPointer<QAction>> inserted;

    struct ActionText {
        QPointer<QAction> action;
        QString text;
        QString toolTip;
        bool toolTipChanged = false;
        QString label;
        QMetaObject::Connection changed;
        bool updating = false;
        bool fileUndo = false;
    };
    QList<ActionText> actionTexts;

    void arrange(QMenu &menu, const QString &surface);
    void restore(QMenu &menu);

private:
    void saveText(QAction &action);
    void restoreTexts();
    void setLabel(QAction &action, const QString &label, bool fixed = false);
    void setToolTip(QAction &action, const QString &text);
};
}
