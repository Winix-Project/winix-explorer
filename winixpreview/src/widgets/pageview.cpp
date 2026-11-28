// SPDX-License-Identifier: GPL-3.0-or-later
#include "pageview.h"
#include <winixpreview/protocol.h>
#include <QEvent>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QTimer>
#include <QWheelEvent>
#include <cmath>
#include <utility>

namespace WinixPreview {
namespace {
constexpr int Gap = 18;
constexpr int MaxDisplayExtent = 16384;
constexpr qint64 MaxCacheBytes = 3 * MaxPayloadBytes;
constexpr int MaxCachePages = 128;
}
PageView::PageView(QWidget *parent) : QAbstractScrollArea(parent)
{
    setFrameShape(QFrame::NoFrame);
    setObjectName(QStringLiteral("pageView"));
    m_prefetch.setSingleShot(true);
    m_prefetch.setInterval(80);
    connect(&m_prefetch, &QTimer::timeout, this, [this] { requestPage(true); });
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this] {
        m_prefetch.stop();
        m_deferredPages.clear();
        viewport()->update();
        Q_EMIT positionChanged(currentPage() + 1, m_pages);
        requestVisiblePage();
    });
    connect(horizontalScrollBar(), &QScrollBar::valueChanged, viewport(), qOverload<>(&QWidget::update));
}
void PageView::setDocument(int pages, double ratio, double nativePixelWidth, bool fitHeight, int initialPreviews)
{
    m_panPosition.reset();
    m_pages = qBound(0, pages, 100000);
    m_initialPreviews.clear();
    const int initialCount = qBound(0, initialPreviews, m_pages);
    for (int page = 0; page < initialCount; ++page) {
        m_initialPreviews.append(page);
    }
    m_cachePageLimit = initialCount > 0 ? 8 : MaxCachePages;
    m_prefetchNeighbors = initialCount == 0;
    m_ratio = std::isfinite(ratio) ? qBound(0.001, ratio, 1000.0) : 1.414;
    m_nativePixelWidth = std::isfinite(nativePixelWidth) ? qMax(0.0, nativePixelWidth) : 0;
    m_fitHeight = fitHeight;
    m_dpr = viewport()->devicePixelRatioF();
    clearCache();
    m_waiting = false;
    horizontalScrollBar()->setValue(0);
    verticalScrollBar()->setValue(0);
    updateGeometry();
    viewport()->update();
    QTimer::singleShot(0, this, &PageView::requestVisiblePage);
}
QSize PageView::displaySize() const
{
    // Reserve the vertical scrollbar gutter independently of its visibility.
    // Otherwise fit width can toggle the scrollbar, changing fit width again
    // and producing an endless layout loop near a page-height threshold.
    const QSize available = maximumViewportSize() - QSize(verticalScrollBar()->sizeHint().width() + 2 * Gap, 2 * Gap);
    double fitWidth = qMax(1, available.width());
    if (m_nativePixelWidth > 0) {
        fitWidth = qMin(fitWidth, m_nativePixelWidth / viewport()->devicePixelRatioF());
    }
    if (m_fitHeight) {
        fitWidth = qMin(fitWidth, qMax(1, available.height()) / m_ratio);
    }
    const double scaledWidth = qMin(fitWidth * m_zoom, double(MaxDisplayExtent));
    const int width = qMax(1, qRound(scaledWidth));
    // Use the unrounded width for image height so even very narrow images fit.
    const int height = qBound(1, qRound((m_fitHeight ? scaledWidth : width) * m_ratio), MaxDisplayExtent);
    return {width, height};
}
QPoint PageView::pageOrigin(const QSize &size) const
{
    // Center the whole stack when it fits and keep the leading margin when it overflows.
    const int contentHeight = m_pages * (size.height() + Gap) + Gap;
    return {qMax(Gap, (viewport()->width() - size.width()) / 2),
        Gap + qMax(0, (viewport()->height() - contentHeight) / 2)};
}
int PageView::rasterWidth() const
{
    return qBound(1, static_cast<int>(std::ceil(displaySize().width() * viewport()->devicePixelRatioF())), MaxRenderDimension);
}
int PageView::currentPage() const
{
    return qBound(0, verticalScrollBar()->value() / (displaySize().height() + Gap), qMax(0, m_pages - 1));
}
int PageView::lastVisiblePage() const
{
    return qMin(m_pages - 1, (verticalScrollBar()->value() + viewport()->height()) / (displaySize().height() + Gap));
}
bool PageView::hasVisibleResult() const
{
    const int last = lastVisiblePage();
    for (int page = currentPage(); page <= last; ++page) {
        if (m_images.contains(page) || m_unavailablePages.contains(page)) {
            return true;
        }
    }
    return false;
}
void PageView::clearCache()
{
    m_prefetch.stop();
    m_images.clear();
    m_deferredPages.clear();
    m_unavailablePages.clear();
    m_cacheBytes = 0;
    m_cacheWidth = rasterWidth();
}
void PageView::updateCacheWidth()
{
    if (m_cacheWidth != rasterWidth()) {
        clearCache();
    }
}
void PageView::updateGeometry()
{
    const QFontMetrics metrics(font());
    const QSize size = displaySize();
    verticalScrollBar()->setSingleStep(qMax(1, metrics.lineSpacing()));
    horizontalScrollBar()->setSingleStep(qMax(1, metrics.horizontalAdvance(QLatin1Char('M'))));
    verticalScrollBar()->setRange(0, qMax(0, m_pages * (size.height() + Gap) + Gap - viewport()->height()));
    verticalScrollBar()->setPageStep(viewport()->height());
    horizontalScrollBar()->setRange(0, qMax(0, size.width() + 2 * Gap - viewport()->width()));
    horizontalScrollBar()->setPageStep(viewport()->width());
    updatePanCursor();
}
void PageView::setZoom(double zoom, std::optional<QPointF> anchor)
{
    zoom = qBound(0.25, zoom, 3.0);
    if (anchor && qFuzzyCompare(zoom, m_zoom)) {
        return;
    }
    const QSize oldSize = displaySize();
    const QPoint oldOrigin = pageOrigin(oldSize);
    const QPoint oldScroll(horizontalScrollBar()->value(), verticalScrollBar()->value());
    const int page = currentPage();
    m_zoom = zoom;
    clearCache();
    updateGeometry();
    const QSize size = displaySize();
    if (anchor) {
        const QPointF offset = *anchor + oldScroll - oldOrigin;
        const int oldStride = oldSize.height() + Gap;
        const int anchorPage = qBound(0, static_cast<int>(std::floor(offset.y() / oldStride)), qMax(0, m_pages - 1));
        const double x = qBound(0.0, offset.x() / oldSize.width(), 1.0);
        const double y = qBound(0.0, (offset.y() - anchorPage * oldStride) / oldSize.height(), 1.0);
        // Scale page content while keeping the space between pages fixed.
        const QPointF movement(x * (size.width() - oldSize.width()),
            (anchorPage + y) * (size.height() - oldSize.height()));
        const QPoint scroll = oldScroll + pageOrigin(size) - oldOrigin + movement.toPoint();
        horizontalScrollBar()->setValue(scroll.x());
        verticalScrollBar()->setValue(scroll.y());
    } else {
        verticalScrollBar()->setValue(page * (size.height() + Gap));
    }
    viewport()->update();
    requestVisiblePage();
}
void PageView::wheelEvent(QWheelEvent *event)
{
    const int angleDelta = event->angleDelta().y();
    const int delta = angleDelta ? angleDelta : event->pixelDelta().y();
    if (m_wheelZoomEnabled && m_pages > 0 && event->modifiers() == Qt::ControlModifier && delta) {
        const double steps = delta / static_cast<double>(QWheelEvent::DefaultDeltasPerStep);
        setZoom(m_zoom * std::pow(ZoomStep, steps), event->position());
        event->accept();
        return;
    }
    QAbstractScrollArea::wheelEvent(event);
}
void PageView::setPanEnabled(bool enabled)
{
    m_panEnabled = enabled;
    updatePanCursor();
}
bool PageView::canPan() const
{
    if (!m_panEnabled || m_pages == 0 || m_zoom <= 1) {
        return false;
    }
    // The stack of fitted pages can scroll even when each page fits by itself.
    const auto size = displaySize();
    return size.width() > viewport()->width() || size.height() > viewport()->height();
}
void PageView::updatePanCursor()
{
    if (canPan()) {
        viewport()->setCursor(m_panPosition ? Qt::ClosedHandCursor : Qt::OpenHandCursor);
    } else {
        m_panPosition.reset();
        viewport()->unsetCursor();
    }
}
void PageView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && canPan()) {
        m_panPosition = event->globalPosition().toPoint();
        updatePanCursor();
        event->accept();
        return;
    }
    QAbstractScrollArea::mousePressEvent(event);
}
void PageView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_panPosition) {
        if (event->buttons().testFlag(Qt::LeftButton)) {
            const auto position = event->globalPosition().toPoint();
            const auto delta = *m_panPosition - position;
            m_panPosition = position;
            horizontalScrollBar()->setValue(horizontalScrollBar()->value() + delta.x());
            verticalScrollBar()->setValue(verticalScrollBar()->value() + delta.y());
            event->accept();
            return;
        }
        m_panPosition.reset();
        updatePanCursor();
    }
    QAbstractScrollArea::mouseMoveEvent(event);
}
void PageView::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_panPosition && event->button() == Qt::LeftButton) {
        m_panPosition.reset();
        updatePanCursor();
        event->accept();
        return;
    }
    QAbstractScrollArea::mouseReleaseEvent(event);
}
void PageView::setPageBackground(const QColor &color)
{
    if (m_pageBackground != color) {
        m_pageBackground = color;
        viewport()->update();
    }
}
void PageView::supply(int page, int requestedWidth, const QImage &image)
{
    m_waiting = false;
    updateCacheWidth();
    // A null image releases an obsolete render without caching it.
    if (!image.isNull() && requestedWidth == rasterWidth() && page >= 0 && page < m_pages) {
        m_initialPreviews.removeOne(page);
        auto pixels = image;
        pixels.setDevicePixelRatio(viewport()->devicePixelRatioF());
        if (m_images.contains(page)) {
            m_cacheBytes -= m_images.value(page).sizeInBytes();
        }
        m_cacheBytes += pixels.sizeInBytes();
        m_images.insert(page, pixels);
        const int first = currentPage();
        const int last = lastVisiblePage();
        const auto distance = [first, last](int index) {
            // Evict offscreen pages first, then the edges of the visible span.
            const int outside = index < first ? first - index : qMax(0, index - last);
            return std::pair(outside, std::abs(2 * index - first - last));
        };
        while (m_cacheBytes > MaxCacheBytes || m_images.size() > m_cachePageLimit) {
            auto farthest = m_images.begin();
            for (auto it = m_images.begin(); it != m_images.end(); ++it) {
                if (distance(it.key()) > distance(farthest.key())) {
                    farthest = it;
                }
            }
            m_cacheBytes -= farthest.value().sizeInBytes();
            // Do not repeatedly decode a page the current viewport cannot
            // retain. Scrolling or changing render size permits a fresh try.
            m_deferredPages.insert(farthest.key());
            m_images.erase(farthest);
        }
    }
    viewport()->update();
    requestVisiblePage();
}
void PageView::unavailable(int page, int requestedWidth)
{
    m_waiting = false;
    updateCacheWidth();
    if (requestedWidth == rasterWidth() && page >= 0 && page < m_pages) {
        m_initialPreviews.removeOne(page);
        m_unavailablePages.insert(page);
    }
    viewport()->update();
    requestVisiblePage();
}
void PageView::requestVisiblePage()
{
    requestPage(false);
}
void PageView::requestPage(bool allowPrefetch)
{
    updateCacheWidth();
    if (m_waiting || m_pages == 0 || !isVisible()) {
        return;
    }
    const int first = currentPage();
    const int last = lastVisiblePage();
    const auto needed = [this](int page) {
        return page >= 0 && page < m_pages && !m_images.contains(page)
            && !m_deferredPages.contains(page) && !m_unavailablePages.contains(page);
    };
    for (int page = first; page <= last; ++page) {
        if (needed(page)) {
            m_waiting = true;
            Q_EMIT renderRequested(page, rasterWidth());
            return;
        }
    }
    int candidate = -1;
    for (const int page : m_initialPreviews) {
        if (needed(page)) {
            candidate = page;
            break;
        }
    }
    if (candidate < 0 && m_prefetchNeighbors) {
        for (const int page : {last + 1, first - 1}) {
            if (needed(page)) {
                candidate = page;
                break;
            }
        }
    }
    if (candidate >= 0 && allowPrefetch) {
        m_waiting = true;
        Q_EMIT renderRequested(candidate, rasterWidth());
    } else if (candidate >= 0 && !m_prefetch.isActive()) {
        m_prefetch.start();
    }
}
bool PageView::event(QEvent *event)
{
    const bool result = QAbstractScrollArea::event(event);
    if (event->type() == QEvent::DevicePixelRatioChange) {
        clearCache();
        m_dpr = viewport()->devicePixelRatioF();
        updateGeometry();
        QTimer::singleShot(0, this, &PageView::requestVisiblePage);
        viewport()->update();
    }
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange) {
        updateGeometry();
        updateCacheWidth();
    }
    if (event->type() == QEvent::PaletteChange) {
        if (m_paletteSensitiveRendering) {
            // Retain the outstanding request until its reply releases m_waiting.
            clearCache();
        }
        viewport()->update();
    }
    return result;
}
bool PageView::viewportEvent(QEvent *event)
{
    if (m_panPosition && (event->type() == QEvent::UngrabMouse || event->type() == QEvent::Hide
                             || event->type() == QEvent::WindowDeactivate)) {
        m_panPosition.reset();
        updatePanCursor();
    }
    return QAbstractScrollArea::viewportEvent(event);
}
void PageView::resizeEvent(QResizeEvent *event)
{
    QAbstractScrollArea::resizeEvent(event);
    updateGeometry();
    updateCacheWidth();
    QTimer::singleShot(0, this, &PageView::requestVisiblePage);
}
void PageView::paintEvent(QPaintEvent *)
{
    if (!qFuzzyCompare(m_dpr, viewport()->devicePixelRatioF())) {
        m_dpr = viewport()->devicePixelRatioF();
        clearCache();
        updateGeometry();
    }
    updateCacheWidth();
    QPainter painter(viewport());
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.fillRect(viewport()->rect(), palette().window());
    const int first = currentPage();
    const int last = lastVisiblePage();
    const QSize pageSize = displaySize();
    const QPoint origin = pageOrigin(pageSize) - QPoint(horizontalScrollBar()->value(), verticalScrollBar()->value());
    for (int page = first; page <= last; ++page) {
        const QRect area(origin + QPoint(0, page * (pageSize.height() + Gap)), pageSize);
        if (m_images.contains(page)) {
            painter.fillRect(area, m_pageBackground);
            const auto &image = m_images[page];
            const QSize size = image.size().scaled(area.size(), Qt::KeepAspectRatio).expandedTo(QSize(1, 1));
            const QRect target(area.x() + (area.width() - size.width()) / 2,
                area.y() + (area.height() - size.height()) / 2, size.width(), size.height());
            painter.drawImage(target, image);
        } else if (m_unavailablePages.contains(page)) {
            painter.setPen(palette().windowText().color());
            painter.drawText(area, Qt::AlignCenter, tr("Preview unavailable for this page."));
        }
    }
    QTimer::singleShot(0, this, &PageView::requestVisiblePage);
}
}
