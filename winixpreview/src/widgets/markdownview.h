// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../markdownmodel.h"
#include <QTextEdit>

namespace WinixPreview {
class Session;
class MarkdownView final : public QTextEdit {
    Q_OBJECT
public:
    explicit MarkdownView(Session &session, QWidget *parent = nullptr);
    void requestDocument();
    bool supply(const QByteArray &payload);
    void clearPreview();
    void changeZoom(double factor);
    void resetZoom();
    double zoom() const { return m_zoom; }
    bool hasDocument() const { return m_model.has_value(); }
Q_SIGNALS:
    void contentAvailable();
protected:
    void changeEvent(QEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
private:
    void rebuild();
    Session &m_session;
    std::optional<Markdown::Document> m_model;
    bool m_pending = false;
    bool m_rebuilding = false;
    double m_zoom = 1;
};
}
