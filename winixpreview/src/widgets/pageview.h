// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QAbstractScrollArea>
#include <QColor>
#include <QImage>
#include <QMap>
#include <QSet>
#include <QTimer>
#include <optional>

namespace WinixPreview {
class PageView final : public QAbstractScrollArea {
    Q_OBJECT
public:
    static constexpr double ZoomStep = 1.2;
    explicit PageView(QWidget *parent = nullptr);
    void setDocument(int pages, double ratio, double nativePixelWidth = 0, bool fitHeight = false,
        int initialPreviews = 0);
    void supply(int page, int requestedWidth, const QImage &image);
    void unavailable(int page, int requestedWidth);
    double zoom() const { return m_zoom; }
    void setZoom(double zoom, std::optional<QPointF> anchor = {});
    void setWheelZoomEnabled(bool enabled) { m_wheelZoomEnabled = enabled; }
    void setPanEnabled(bool enabled);
    void setPageBackground(const QColor &color);
    void setPaletteSensitiveRendering(bool enabled) { m_paletteSensitiveRendering = enabled; }
    int currentPage() const;
    bool hasVisibleResult() const;
Q_SIGNALS:
    void renderRequested(int page, int width);
    void positionChanged(int page, int count);
protected:
    bool event(QEvent *event) override;
    bool viewportEvent(QEvent *event) override;
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
private:
    void updateGeometry();
    bool canPan() const;
    void updatePanCursor();
    void requestVisiblePage();
    void requestPage(bool allowPrefetch);
    void clearCache();
    void updateCacheWidth();
    int lastVisiblePage() const;
    QSize displaySize() const;
    QPoint pageOrigin(const QSize &size) const;
    int rasterWidth() const;
    int m_pages = 0;
    double m_ratio = 1.414;
    double m_zoom = 1;
    double m_nativePixelWidth = 0;
    double m_dpr = 1;
    bool m_fitHeight = false;
    bool m_wheelZoomEnabled = false;
    bool m_panEnabled = false;
    bool m_paletteSensitiveRendering = false;
    std::optional<QPoint> m_panPosition;
    bool m_waiting = false;
    bool m_prefetchNeighbors = true;
    QColor m_pageBackground = Qt::white;
    int m_cacheWidth = 0;
    int m_cachePageLimit = 128;
    qint64 m_cacheBytes = 0;
    QSet<int> m_deferredPages;
    QSet<int> m_unavailablePages;
    QList<int> m_initialPreviews;
    QTimer m_prefetch;
    QMap<int, QImage> m_images;
};
}
