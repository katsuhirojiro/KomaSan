// Koma-San — the canvas item.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The item paints *one frame that someone else prepared*. It does not read the
// document, the camera or the tile cache while painting, and it does not hold a
// pointer into any of them: `CanvasController::preparePaintFrame()` builds a
// self-contained value on the GUI thread, and `paint()` draws that value.
//
// Why it is built this way (and not "ask the controller while painting"):
//
//   * `QQuickPaintedItem::paint()` is called on the scene graph's render thread.
//     Reaching into the document from there is a read of a structure the GUI
//     thread is free to rewrite — layer inserts, tile evictions, page switches —
//     and the pixels handed to `QPainter` used to be a pointer into a
//     `std::vector` owned by a cache that could evict that very entry.
//   * the frame owns its images, so an eviction, a stroke or a page change during
//     the paint cannot pull the bytes out from under `drawImage()`.
//   * the work that *is* expensive (compositing a tile) happens once per tile
//     revision on the GUI thread, not per frame on the render thread.
//
// This is the arrangement every drawing application with a separate composer
// uses, and the one Qt documents: the render thread draws a snapshot, it never
// queries the model.
#pragma once

#include "canvas_controller.h"

#include <QImage>
#include <QMutex>
#include <QPointF>
#include <QQuickPaintedItem>
#include <QRectF>
#include <QTimer>

#include <cstdint>
#include <memory>

namespace koma::ui {

class CanvasItem : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(koma::ui::CanvasController* controller READ controller WRITE setController
                   NOTIFY controllerChanged)
    //! Tiles drawn by the last paint (not visible tiles: this is the work done).
    Q_PROPERTY(int tilesDrawn READ tilesDrawn NOTIFY painted)
    Q_PROPERTY(double lastPaintMs READ lastPaintMs NOTIFY painted)
    //! Ask for a partial repaint (the dirty tiles) instead of the whole item.
    //! Off by default: measured earlier on this class, `update(rect)` produced a
    //! painter clip smaller than the dirty area, so ink the cache already held
    //! never reached the screen. Kept as a property because the profiling test
    //! needs to compare both - with a real number attached - rather than trust a
    //! comment.
    Q_PROPERTY(bool partialRepaint READ partialRepaint WRITE setPartialRepaint
                   NOTIFY partialRepaintChanged)
    //! The item-space rectangle the last repaint request asked for (empty = all).
    Q_PROPERTY(QRectF lastRepaintRequest READ lastRepaintRequest NOTIFY painted)
    //! Frames the item has drawn since it was created (the log's frame counter).
    Q_PROPERTY(int framesPainted READ framesPainted NOTIFY painted)
    //! Whether the frame on screen was drawn with smooth sampling. False while the
    //! view is moving - the same trade this item already makes for a stroke, applied
    //! to the gesture that runs at touch rate.
    Q_PROPERTY(bool smoothing READ smoothing NOTIFY painted)

public:
    explicit CanvasItem(QQuickItem* parent = nullptr);
    ~CanvasItem() override;

    CanvasController* controller() const { return m_controller; }
    void setController(CanvasController* controller);

    int tilesDrawn() const { return m_tilesDrawn; }
    double lastPaintMs() const { return m_lastPaintMs; }
    bool partialRepaint() const { return m_partialRepaint; }
    void setPartialRepaint(bool partial);
    QRectF lastRepaintRequest() const { return m_lastRepaintRequest; }
    int framesPainted() const { return m_framesPainted; }
    bool smoothing() const { return m_smoothing; }

    //! Rebuild the frame the painter will draw, now, on the calling thread. This
    //! is the only place the item talks to the controller, and it is public so a
    //! test can prove that painting afterwards needs the controller for nothing.
    Q_INVOKABLE void takeFrame();

    //! Repaint the whole item (camera change, layer visibility, page change).
    Q_INVOKABLE void repaintAll();
    //! Repaint a canvas-space rectangle (one stroke sample's dirty area).
    Q_INVOKABLE void repaintCanvasRect(qreal x, qreal y, qreal w, qreal h);

    //! Screen position of a canvas point, in item coordinates.
    Q_INVOKABLE QPointF mapCanvasToItem(qreal x, qreal y) const;

signals:
    void controllerChanged();
    void painted();
    void partialRepaintChanged();

protected:
    void paint(QPainter* painter) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void componentComplete() override;

private:
    //! Announced on the GUI thread, never from `paint()`: the render thread has no
    //! business running QML handlers (creating objects, starting timers), and the
    //! handlers attached to `painted` write properties of items.
    void announcePainted(double paintMs);
    //! Ask for a rebuild at the end of this event-loop turn. Coalesced: a pinch
    //! emits `cameraChanged` per touch sample, and rebuilding a frame per sample
    //! is work the painter cannot use.
    void requestFrame();
    void connectController();
    void disconnectController();

    CanvasController* m_controller = nullptr;
    //! The frame being painted, shared so a rebuild can replace it while an older
    //! one is still on the render thread. Immutable once published.
    std::shared_ptr<const CanvasController::PaintFrame> m_frame;
    mutable QMutex m_frameMutex;
    bool m_frameQueued = false;

    //! True from the first camera change of a gesture until 180 ms after the last
    //! one. While it is true the frame is drawn with smooth sampling off.
    bool m_viewMoving = false;
    QTimer m_viewSettle;

    int m_tilesDrawn = 0;
    int m_framesPainted = 0;
    bool m_smoothing = true;
    bool m_trace = false;  //!< KOMA_CANVAS_TRACE=1 prints what each paint draws
    double m_lastPaintMs = 0.0;
    bool m_partialRepaint = false;
    QRectF m_lastRepaintRequest;
    bool m_completed = false;
};

}  // namespace koma::ui
