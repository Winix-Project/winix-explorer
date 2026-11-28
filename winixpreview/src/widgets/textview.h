// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QPlainTextEdit>
#include <KSyntaxHighlighting/Repository>

namespace KSyntaxHighlighting {
class SyntaxHighlighter;
}

class QWheelEvent;

namespace WinixPreview {
class TextView final : public QPlainTextEdit {
    Q_OBJECT
public:
    explicit TextView(QWidget *parent = nullptr);
    void setPreview(qint64 chunks, const QString &fileName, bool highlight);
    void clearPreview();
    void requestFirstChunk();
    void moveChunk(int direction);
    bool supply(qint64 chunk, const QByteArray &payload);
    qint64 currentChunk() const { return m_chunk; }
    qint64 chunkCount() const { return m_chunks; }
    void changeZoom(double factor);
    void resetZoom();

Q_SIGNALS:
    void chunkRequested(qint64 chunk);
    void positionChanged();

protected:
    void wheelEvent(QWheelEvent *event) override;

private:
    void requestChunk(qint64 chunk);

    KSyntaxHighlighting::Repository m_repository;
    KSyntaxHighlighting::SyntaxHighlighter *m_highlighter;
    QFont m_baseFont;
    QString m_fileName;
    qint64 m_chunks = 1;
    qint64 m_chunk = -1;
    qint64 m_pendingChunk = -1;
    double m_zoom = 1;
    bool m_highlight = false;
};
}
