// Koma-San — canvas item implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The rule this file keeps, and the reason it was rewritten: `paint()` runs on the
// scene graph's render thread, and it touches *nothing* that another thread can
// change. It reads one immutable frame that `takeFrame()` built on the GUI thread,
// draws its owned images, and reports how long it took. No mutex beyond the one
// guarding that frame pointer, no document, no camera, no cache, no allocation.
#include "canvas_item.h"

#include "diag_phase.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QMetaObject>
#include <QPainter>
#include <QTransform>

#include <algorithm>
#include <cmath>

namespace koma::ui {

CanvasItem::CanvasItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setFlag(ItemHasContents, true);
    setAcceptedMouseButtons(Qt::NoButton);  // the QML input area handles input
    setAntialiasing(false);
    setOpaquePainting(false);
    setFillColor(Qt::transparent);
    setPerformanceHint(QQuickPaintedItem::FastFBOResizing, false);
    m_trace = qEnvironmentVariableIsSet("KOMA_CANVAS_TRACE");
    // The view has stopped moving when no camera change has arrived for this long.
    // Short enough that the page is sharp again the moment the fingers leave the
    // glass, long enough that a slow pinch does not flip the flag between samples.
    m_viewSettle.setSingleShot(true);
    m_viewSettle.setInterval(180);
    connect(&m_viewSettle, &QTimer::timeout, this, [this]() {
        if (!m_viewMoving) return;
        m_viewMoving = false;
        // One rebuild and one repaint: the frame that is on screen was drawn the
        // cheap way, so the sharp version has to be produced once the motion ends.
        takeFrame();
        update();
    });
}

CanvasItem::~CanvasItem() = default;

void CanvasItem::setController(CanvasController* controller) {
    if (controller == m_controller) return;
    disconnectController();
    m_controller = controller;
    connectController();
    emit controllerChanged();
    // The first frame is taken now, not whenever the render thread next asks: a
    // window that has been shown but has never painted is what a freeze looks like
    // from the outside.
    takeFrame();
    update();
}

void CanvasItem::connectController() {
    if (!m_controller) return;
    // The controller is a QObject owned by the window's root; this item is owned by
    // the QML tree. Whichever dies first, the other must stop pointing at it -
    // `paint()` and the input handlers both dereference this pointer.
    connect(m_controller, &QObject::destroyed, this, [this]() {
        m_controller = nullptr;
        {
            QMutexLocker lock(&m_frameMutex);
            m_frame.reset();
        }
        emit controllerChanged();
    });
    // Every one of these means "what should be on screen may have changed". They
    // all rebuild the frame, coalesced, on the GUI thread.
    connect(m_controller, &CanvasController::canvasDirty, this, [this](const QRect& rect) {
        // Default: repaint the whole item. The expensive half of a stroke -
        // deciding what the tiles contain - is already incremental in the
        // compositor, and paint() is a handful of 64x64 blits; asking the painted
        // item for a partial repaint was measurably wrong here (the painter
        // received a clip far smaller than the dirty area, so ink the cache
        // already held never reached the screen). Correct and cheap beats clever
        // and stale - but the number is re-measured by the canvas profiling test,
        // because "measured once" is not the same as "true for every workload".
        if (!m_partialRepaint) {
            m_lastRepaintRequest = QRectF();
            requestFrame();
            update();
            return;
        }
        // `QQuickPaintedItem::update` takes a QRect, and a rounded rect would clip
        // the last row of pixels of the dirty area, so the box is expanded.
        QTransform toItem;
        {
            QMutexLocker lock(&m_frameMutex);
            if (m_frame) toItem = m_frame->canvasToItem;
        }
        const QRectF itemRect = toItem.mapRect(QRectF(rect));
        const QRectF expanded = itemRect.adjusted(-1.0, -1.0, 1.0, 1.0);
        m_lastRepaintRequest = expanded;
        requestFrame();
        update(expanded.toAlignedRect());
    });
    // Overlays (the in-progress vector stroke, the selection box) are not tiles:
    // they live only in the frame, so they ask for a rebuild and a repaint.
    connect(m_controller, &CanvasController::overlayChanged, this, [this]() {
        m_lastRepaintRequest = QRectF();
        requestFrame();
        update();
    });
    connect(m_controller, &CanvasController::cameraChanged, this, [this]() {
        // Named for the watchdog: if the window stops answering inside a zoom, this is
        // the phrase the report will carry.
        diag::GuiPhase guardedBy("handling a camera change");
        // A camera change repaints the whole item, and on this path that is the
        // expensive thing: the surface is rasterised in software and uploaded whole
        // (QQuickPaintedItem's render target is a QImage), and every visible tile is
        // a smooth, rotated blit. During a gesture neither the sharpness nor the
        // old frame is worth anything, so:
        //
        //   * the frame is drawn without smooth sampling until the view settles;
        //   * `update()` is *not* called here. It used to be, and `requestFrame`
        //     then called it again after rebuilding - so one pinch event could
        //     rasterise and upload the full surface twice, the first time from the
        //     frame that was about to be replaced.
        m_viewMoving = true;
        m_viewSettle.start();
        requestFrame();
    });
    connect(m_controller, &CanvasController::documentChanged, this, [this]() {
        requestFrame();
        update();
    });
    connect(m_controller, &CanvasController::layersChanged, this, [this]() {
        requestFrame();
        update();
    });
}

void CanvasItem::disconnectController() {
    if (!m_controller) return;
    disconnect(m_controller, nullptr, this, nullptr);
}

void CanvasItem::componentComplete() {
    QQuickPaintedItem::componentComplete();
    m_completed = true;
    if (m_controller) {
        m_controller->setViewport(static_cast<int>(width()), static_cast<int>(height()));
        m_controller->zoomToFit();
    }
    takeFrame();
    update();
}

void CanvasItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    // Both axes: a tablet rotated from landscape to portrait changes the height
    // alone, and a viewport that only tracked widths kept the old height - so the
    // camera mapped the page for a window that no longer existed.
    if (m_controller && (!qFuzzyCompare(newGeometry.width(), oldGeometry.width()) ||
                         !qFuzzyCompare(newGeometry.height(), oldGeometry.height()))) {
        m_controller->setViewport(static_cast<int>(newGeometry.width()),
                                  static_cast<int>(newGeometry.height()));
        requestFrame();
    }
    update();
}

void CanvasItem::setPartialRepaint(bool partial) {
    if (partial == m_partialRepaint) return;
    m_partialRepaint = partial;
    emit partialRepaintChanged();
    update();
}

void CanvasItem::requestFrame() {
    if (!m_completed) return;  // componentComplete takes the first one itself
    if (!m_controller) return;
    if (m_frameQueued) return;
    m_frameQueued = true;
    // Queued, so a pinch that emits `cameraChanged` per touch sample rebuilds one
    // frame per event-loop turn instead of one per sample. The painter cannot use
    // more than that, and the work is done on the GUI thread, where the document
    // lives.
    QMetaObject::invokeMethod(
        this,
        [this]() {
            m_frameQueued = false;
            diag::GuiPhase guardedBy("building the frame");
            takeFrame();
            update();
        },
        Qt::QueuedConnection);
}

void CanvasItem::takeFrame() {
    std::shared_ptr<const CanvasController::PaintFrame> frame;
    if (m_controller) {
        // Built here, on the GUI thread, with the document locked inside the
        // controller. After this returns the frame owns everything it draws.
        auto prepared = std::make_shared<CanvasController::PaintFrame>();
        *prepared = m_controller->preparePaintFrame();
        // While the view is moving, the pixels are not being looked at: the same
        // trade the stroke path already makes, applied to the gesture that runs at
        // touch rate.
        prepared->smooth = prepared->smooth && !m_viewMoving;
        frame = std::move(prepared);
    }
    {
        QMutexLocker lock(&m_frameMutex);
        m_frame = std::move(frame);
    }
}

void CanvasItem::announcePainted(double paintMs) {
    // The latency was already recorded in `paint()` (an atomic store, safe from the
    // render thread). Recording it again here would count every frame twice.
    Q_UNUSED(paintMs);
    emit painted();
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
    if (!m_controller) return {};
    return m_controller->mapCanvasToItem(QPointF(x, y));
}

void CanvasItem::paint(QPainter* painter) {
    QElapsedTimer timer;
    timer.start();
    // The render thread's name for what it is doing. Written by the thread that has
    // to finish the work before the window can respond again.
    diag::RenderPhase painting("painting the canvas");

    // The only shared thing paint() touches: a refcounted pointer to an immutable
    // frame. Held for the duration of the paint, so a rebuild on the GUI thread
    // replaces the item's pointer without disturbing this draw.
    std::shared_ptr<const CanvasController::PaintFrame> frame;
    {
        QMutexLocker lock(&m_frameMutex);
        frame = m_frame;
    }

    m_tilesDrawn = 0;
    if (!frame || frame->page.isEmpty()) {
        m_lastPaintMs = 0.0;
        return;
    }

    painter->setWorldTransform(frame->canvasToItem, true);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, frame->smooth);
    m_smoothing = frame->smooth;

    // Paper. Without it the canvas would be ink floating on the window colour and
    // there would be no way - for a person or a test - to tell a stroke from the
    // background.
    {
        diag::RenderPhase phase("filling the page");
        painter->fillRect(frame->page, QColor(252, 251, 248));
        painter->setPen(QPen(QColor(120, 125, 135), 0.0));  // cosmetic: one screen pixel
        painter->drawRect(frame->page);
    }

    // Culling from the transform, not from `QPainter::clipBoundingRect()` (which
    // reports device pixels and so cannot be compared with canvas rectangles).
    bool invertible = false;
    const QTransform toCanvas = frame->canvasToItem.inverted(&invertible);
    const QRectF visibleCanvas =
        invertible ? toCanvas.mapRect(QRectF(QPointF(0, 0), frame->itemSize)) : QRectF();

    diag::RenderPhase blitting("blitting the tiles");
    for (const CanvasController::DisplayTile& tile : frame->tiles) {
        if (tile.image.isNull()) continue;
        if (!visibleCanvas.isEmpty() && !visibleCanvas.intersects(tile.canvasRect)) continue;
        // Source rectangle too: a tile at the page's edge draws its own pixels, not
        // a stretched copy of the whole 64x64 tile.
        painter->drawImage(tile.canvasRect, tile.image, tile.sourceRect);
        ++m_tilesDrawn;
        if (m_trace) {
            qInfo("paint tile at (%.1f,%.1f) %.0fx%.0f of %dx%d", tile.canvasRect.x(),
                  tile.canvasRect.y(), tile.canvasRect.width(), tile.canvasRect.height(),
                  tile.image.width(), tile.image.height());
        }
    }

    // Overlays, in item coordinates: already mapped by the frame's builder, because
    // mapping them here would mean reading the camera while the render thread is
    // painting.
    diag::setRender("drawing the overlays");
    painter->save();
    painter->resetTransform();
    if (!frame->overlayCentres.empty() && frame->overlayRadius > 0.0) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(30, 30, 34, 255));
        for (const QPointF& centre : frame->overlayCentres)
            painter->drawEllipse(centre, frame->overlayRadius, frame->overlayRadius);
    }
    if (!frame->selection.isEmpty()) {
        QPen pen(QColor(64, 160, 240), 0.0);
        pen.setStyle(Qt::DashLine);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(frame->selection);
        // Handles: the same positions a transform UI offers, drawn so the selection
        // is visibly a *thing* rather than a highlighted stroke.
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(64, 160, 240));
        const double handle = 3.5;
        const QRectF box = frame->selection;
        for (const QPointF& corner : {box.topLeft(), box.topRight(), box.bottomLeft(),
                                      box.bottomRight()}) {
            painter->drawRect(QRectF(corner.x() - handle, corner.y() - handle, handle * 2,
                                     handle * 2));
        }
    }
    painter->restore();

    m_lastPaintMs = static_cast<double>(timer.nsecsElapsed()) / 1.0e6;
    ++m_framesPainted;
    // The frame that contains a sample has now been produced. Note the latency here
    // (an atomic write, safe from any thread) and hand the *signal* to the GUI
    // thread's next turn: a QML handler runs on the thread that emits, and a
    // property write on a Quick item from the render thread is a crash.
    if (m_controller) m_controller->notePaint(m_lastPaintMs);
    QMetaObject::invokeMethod(this, [this, ms = m_lastPaintMs]() { announcePainted(ms); },
                              Qt::QueuedConnection);
}

}  // namespace koma::ui
