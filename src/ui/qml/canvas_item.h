// Koma-San — the canvas item.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The item paints the *visible composited tiles* and nothing else. Everything
// about what to draw (camera, visible tiles, compositing, caching) comes from
// CanvasController; this class turns that list into QPainter calls and keeps a
// record of how much work a frame actually was.
//
// Why QQuickPaintedItem rather than a hand-built scene-graph node: it owns its
// pixels, so there is no texture whose lifetime we can get wrong, and it behaves
// identically on the raster and the GPU backends. The tile/camera/cache design
// is what makes it cheap — a stroke repaints the tiles it touched, and a paint
// clipped to that rectangle draws only tiles intersecting the clip.
#pragma once

#include "canvas_controller.h"

#include <QQuickPaintedItem>
#include <cstdint>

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
    //! Announced on the GUI thread, never from `paint()`: `QQuickPaintedItem::paint`
    //! runs on the render thread, and a signal emitted there runs its QML handler
    //! there too — a property write on a Quick item off the GUI thread is a crash,
    //! and it is the one that arrives as soon as the canvas has to repaint often
    //! (during a pinch, which is when the artist met it).
    void announcePainted(double paintMs);
    void connectController();
    void disconnectController();
    QRectF canvasRectToItem(const koma::doc::Rect& rect) const;

    CanvasController* m_controller = nullptr;
    int m_tilesDrawn = 0;
    bool m_trace = false;  //!< KOMA_CANVAS_TRACE=1 prints what each paint draws
    double m_lastPaintMs = 0.0;
    bool m_partialRepaint = false;
    QRectF m_lastRepaintRequest;
};

}  // namespace koma::ui
