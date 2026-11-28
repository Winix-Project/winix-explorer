// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QPoint>
#include <QTimer>
#include <QWidget>

class QJsonObject;
class QTableView;
class QTabBar;

namespace WinixPreview {
class Session;

class SpreadsheetView final : public QWidget {
    Q_OBJECT
public:
    explicit SpreadsheetView(Session &session, QWidget *parent = nullptr);
    bool open(const QJsonObject &metadata);
    bool reply(const QJsonObject &header, const QByteArray &payload);
    void setWhiteBackground(bool enabled);
    void clear();

Q_SIGNALS:
    void contentAvailable();

protected:
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    class Model;
    void requestVisible();
    void requestTile(int sheet, int row, int column);

    Session &m_session;
    QTableView *m_table;
    QTabBar *m_tabs;
    Model *m_model;
    QTimer m_update;
    int m_pendingSheet = -1;
    QPoint m_pendingTile;
};
}
