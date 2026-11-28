// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "ribbonpages.h"

#include <QPointer>
#include <QWidget>

class QAction;
class QBoxLayout;
class QWidgetAction;

class RibbonPage final : public QWidget
{
public:
    explicit RibbonPage(QWidget *parent = nullptr);
    ~RibbonPage() override;
    void rebuild(Ribbon::Page page, const QList<QAction *> &actions, QWidgetAction *searchTools = nullptr, bool largeTools = false);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void clearPage();
    void updateOverflow();

    QWidget *m_content;
    QBoxLayout *m_layout;
    QPointer<QWidgetAction> m_searchTools;
    QPointer<QWidget> m_searchToolsWidget;
};
