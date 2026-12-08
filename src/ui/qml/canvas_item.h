// Koma-San — the canvas item (Qt Quick scene graph).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// One texture per *visible tile that has ink*, positioned in canvas coordinates
// and transformed to the screen by a single scene-graph transform node. That is
// what makes zoom/pan/rotation a transform change instead of a recomposite, and
// what keeps a stroke's update to the tiles it touched.
//
// Everything about *what* to draw comes from `CanvasController`, which owns the
// document, the camera and the tile cache. This class owns exactly two things:
// GPU textures and their revisions.
#pragma once

#include "canvas_controller.h"

#include <QHash>
#include <QQuickItem>
#include <QSGNode>

class QSGSimpleTextureNode;

namespace koma::ui {

class CanvasItem : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(koma::ui::CanvasController* controller READ controller WRITE setController
                   NOTIFY controllerChanged)
    Q_PROPERTY(int textureCount READ textureCount NOTIFY texturesChanged)
    Q_PROPERTY(int tilesDrawn READ tilesDrawn NOTIFY texturesChanged)

public:
    explicit CanvasItem(QQuickItem* parent = nullptr);
    ~CanvasItem() override;

    CanvasController* controller() const { return m_controller; }
    void setController(CanvasController* controller);

    int textureCount() const { return m_textureCount; }
    int tilesDrawn() const { return m_tilesDrawn; }

    //! Forces a repaint of the whole item (camera change, layer visibility).
    Q_INVOKABLE void repaintAll();
    //! Repaint only a canvas-space rectangle (one stroke sample).
    Q_INVOKABLE void repaintCanvasRect(qreal x, qreal y, qreal w, qreal h);

    //! Screen position of a canvas point (tests and hit tests).
    Q_INVOKABLE QPointF mapCanvasToItem(qreal x, qreal y) const;

signals:
    void controllerChanged();
    //! Emitted from the GUI thread when a frame changed the texture set, never
    //! from the render thread.
    void texturesChanged();

protected:
    QSGNode* updatePaintNode(QSGNode* node, UpdatePaintNodeData* data) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    void componentComplete() override;

private:
    void connectController();
    void disconnectController();

    struct TileNode {
        QSGSimpleTextureNode* node = nullptr;
        std::uint64_t revision = 0;
        QRectF rect;  // canvas-space rectangle
        bool seen = false;
    };

    CanvasController* m_controller = nullptr;
    QHash<QPair<int, int>, TileNode> m_tiles;
    int m_textureCount = 0;
    int m_tilesDrawn = 0;
    bool m_dirty = true;
};

}  // namespace koma::ui
