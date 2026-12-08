// Koma-San — canvas item implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "canvas_item.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QImage>
#include <QPainter>
#include <QTransform>

namespace koma::ui {

CanvasItem::CanvasItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setFlag(ItemHasContents, true);
    setAcceptedMouseButtons(Qt::NoButton);  // the QML input area handles input
    setAntialiasing(false);
    setOpaquePainting(false);
    setFillColor(Qt::transparent);
    setPerformanceHint(QQuickPaintedItem::FastFBOResizing, false);
    m_trace = qEnvironmentVariableIsSet("KOMA_CANVAS_TRACE");
}

CanvasItem::~CanvasItem() = default;

void CanvasItem::setController(CanvasController* controller) {
    if (controller == m_controller) return;
    disconnectController();
    m_controller = controller;
    connectController();
    emit controllerChanged();
    update();
}

void CanvasItem::connectController() {
    if (!m_controller) return;
    connect(m_controller, &CanvasController::canvasDirty, this, [this](const QRect& rect) {
        Q_UNUSED(rect);
        // Repaint the item. The expensive half of a stroke - deciding what the
        // tiles contain - is already incremental in the compositor, and paint()
        // is a handful of 64x64 blits; asking the painted item for a partial
        // repaint instead was measurably wrong here (the painter received a clip
        // far smaller than the dirty area, so ink the cache already held never
        // reached the screen). Correct and cheap beats clever and stale.
        update();
    });
    connect(m_controller, &CanvasController::cameraChanged, this, [this]() { update(); });
    connect(m_controller, &CanvasController::documentChanged, this, [this]() { update(); });
    connect(m_controller, &CanvasController::layersChanged, this, [this]() { update(); });
}

void CanvasItem::disconnectController() {
    if (!m_controller) return;
    disconnect(m_controller, nullptr, this, nullptr);
}

void CanvasItem::componentComplete() {
    QQuickPaintedItem::componentComplete();
    if (m_controller) {
        m_controller->setViewport(static_cast<int>(width()), static_cast<int>(height()));
        m_controller->zoomToFit();
    }
    update();
}

void CanvasItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (m_controller && !qFuzzyCompare(newGeometry.width(), oldGeometry.width())) {
        m_controller->setViewport(static_cast<int>(newGeometry.width()),
                                  static_cast<int>(newGeometry.height()));
    }
    update();
}

void CanvasItem::repaintAll() { update(); }

void CanvasItem::repaintCanvasRect(qreal x, qreal y, qreal w, qreal h) {
    Q_UNUSED(x);
    Q_UNUSED(y);
    Q_UNUSED(w);
    Q_UNUSED(h);
    update();
}

QPointF CanvasItem::mapCanvasToItem(qreal x, qreal y) const {
    return canvasRectToItem(koma::doc::Rect{x, y, 0, 0}).topLeft();
}

QRectF CanvasItem::canvasRectToItem(const koma::doc::Rect& rect) const {
    if (!m_controller) return {};
    // Corners, not a rect: under rotation the item-space bounding box of a
    // canvas rectangle is only correct if all four corners are considered.
    const QPointF corners[4] = {m_controller->mapCanvasToItem(QPointF(rect.x, rect.y)),
                                m_controller->mapCanvasToItem(QPointF(rect.right(), rect.y)),
                                m_controller->mapCanvasToItem(QPointF(rect.x, rect.bottom())),
                                m_controller->mapCanvasToItem(QPointF(rect.right(), rect.bottom()))};
    QRectF box(corners[0], corners[0]);
    for (const QPointF& corner : corners) {
        box = box.united(QRectF(corner, QSizeF(0, 0)));
    }
    return box;
}

void CanvasItem::paint(QPainter* painter) {
    QElapsedTimer timer;
    timer.start();
    m_tilesDrawn = 0;
    if (!m_controller || m_controller->pageCount() == 0) {
        m_lastPaintMs = 0.0;
        return;
    }

    const koma::canvas::Camera camera = m_controller->cameraCopy();
    QTransform transform;
    transform.translate(width() * 0.5, height() * 0.5);
    transform.rotate(camera.rotationDeg);
    transform.scale(camera.zoom, camera.zoom);
    transform.translate(-camera.centre.x, -camera.centre.y);
    painter->setWorldTransform(transform, true);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);

    // Paper. Without it the canvas would be ink floating on the window colour
    // and there would be no way - for a person or a test - to tell a stroke from
    // the background.
    const QRectF page(0.0, 0.0, m_controller->pageWidth(), m_controller->pageHeight());
    painter->fillRect(page, QColor(252, 251, 248));
    painter->setPen(QPen(QColor(120, 125, 135), 0.0));  // cosmetic: one screen pixel
    painter->drawRect(page);

    // What is on screen, in canvas coordinates, from the camera - not from
    // QPainter::clipBoundingRect(), which reports the clip in device pixels and
    // so cannot be compared with canvas rectangles (asking it for a clip gave an
    // empty rectangle and the item silently drew nothing).
    const koma::doc::Rect visibleBounds = camera.visibleCanvasBounds();
    const QRectF clip(visibleBounds.x, visibleBounds.y, visibleBounds.width,
                      visibleBounds.height);
    if (m_trace) {
        qInfo("paint: clip=(%.1f,%.1f %.1fx%.1f) transform zoom=%.3f rot=%.1f centre=(%.1f,%.1f)",
              clip.x(), clip.y(), clip.width(), clip.height(), camera.zoom, camera.rotationDeg,
              camera.centre.x, camera.centre.y);
    }

    // The tiles come from the composited cache; this pass only uploads and draws.
    m_controller->forEachRenderTile(
        [&](const koma::doc::TileCoord& coord, const std::vector<std::uint8_t>& pixels,
            std::uint64_t revision) {
            Q_UNUSED(revision);
            if (pixels.size() != 64u * 64u * 4u) return;
            const QRectF tileRect(static_cast<double>(coord.x) * 64.0,
                                  static_cast<double>(coord.y) * 64.0, 64.0, 64.0);
            if (!clip.intersects(tileRect)) return;
            // Straight-alpha RGBA8888 over the tile's bytes: no copy, the image
            // only lives for the duration of the draw call.
            const QImage image(pixels.data(), 64, 64, 64 * 4, QImage::Format_RGBA8888);
            painter->drawImage(tileRect, image);
            ++m_tilesDrawn;
            if (m_trace) {
                std::size_t opaque = 0;
                for (std::size_t i = 3; i < pixels.size(); i += 4) {
                    if (pixels[i] != 0) ++opaque;
                }
                qInfo("paint tile (%d,%d) opaque=%zu", coord.x, coord.y, opaque);
            }
        });

    m_lastPaintMs = static_cast<double>(timer.nsecsElapsed()) / 1.0e6;
    emit painted();
}

}  // namespace koma::ui
