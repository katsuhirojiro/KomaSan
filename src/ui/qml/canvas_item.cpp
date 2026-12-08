// Koma-San — canvas item implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "canvas_item.h"

#include <QImage>
#include <QMutexLocker>
#include <QSGSimpleTextureNode>
#include <QSGTransformNode>
#include <QQuickWindow>
#include <cmath>

namespace koma::ui {

CanvasItem::CanvasItem(QQuickItem* parent) : QQuickItem(parent) {
    setFlag(ItemHasContents, true);
    setAcceptedMouseButtons(Qt::NoButton);  // the QML InputArea handles input
    setAntialiasing(false);
}

CanvasItem::~CanvasItem() = default;

void CanvasItem::setController(CanvasController* controller) {
    if (controller == m_controller) return;
    disconnectController();
    m_controller = controller;
    connectController();
    emit controllerChanged();
    m_dirty = true;
    update();
}

void CanvasItem::connectController() {
    if (!m_controller) return;
    connect(m_controller, &CanvasController::canvasDirty, this,
            [this](const QRect&) {
                // A canvas-space rectangle changed; the item repaints as a whole
                // quad list but only re-uploads the textures whose tile was
                // invalidated (the cache revision decides that).
                m_dirty = true;
                update();
            });
    connect(m_controller, &CanvasController::cameraChanged, this, [this]() {
        m_dirty = true;
        update();
    });
    connect(m_controller, &CanvasController::documentChanged, this, [this]() {
        m_dirty = true;
        update();
    });
}

void CanvasItem::disconnectController() {
    if (!m_controller) return;
    disconnect(m_controller, nullptr, this, nullptr);
}

void CanvasItem::componentComplete() {
    QQuickItem::componentComplete();
    if (m_controller) {
        m_controller->setViewport(static_cast<int>(width()), static_cast<int>(height()));
        m_controller->zoomToFit();
    }
    m_dirty = true;
}

void CanvasItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (m_controller && !qFuzzyCompare(newGeometry.width(), oldGeometry.width())) {
        m_controller->setViewport(static_cast<int>(newGeometry.width()),
                                  static_cast<int>(newGeometry.height()));
    }
    m_dirty = true;
}

void CanvasItem::repaintAll() {
    m_dirty = true;
    update();
}

void CanvasItem::repaintCanvasRect(qreal x, qreal y, qreal w, qreal h) {
    Q_UNUSED(x);
    Q_UNUSED(y);
    Q_UNUSED(w);
    Q_UNUSED(h);
    m_dirty = true;
    update();
}

QPointF CanvasItem::mapCanvasToItem(qreal x, qreal y) const {
    if (!m_controller) return {};
    return m_controller->mapCanvasToItem(QPointF(x, y));
}

QSGNode* CanvasItem::updatePaintNode(QSGNode* node, UpdatePaintNodeData*) {
    // Root: a transform node carrying the camera. Its children are tile nodes in
    // canvas coordinates, so zoom/pan/rotation cost one matrix change.
    QSGTransformNode* root = static_cast<QSGTransformNode*>(node);
    if (!root) root = new QSGTransformNode();

    if (!m_controller) {
        // Nothing to draw: release every texture.
        root->removeAllChildNodes();
        m_tiles.clear();
        m_textureCount = 0;
        return root;
    }

    const koma::canvas::Camera camera = m_controller->cameraCopy();
    QMatrix4x4 matrix;
    matrix.translate(static_cast<float>(width()) * 0.5f, static_cast<float>(height()) * 0.5f);
    matrix.rotate(camera.rotationDeg, 0.0f, 0.0f, 1.0f);
    matrix.scale(camera.zoom, camera.zoom);
    matrix.translate(-camera.centre.x, -camera.centre.y);
    root->setMatrix(matrix);

    for (auto it = m_tiles.begin(); it != m_tiles.end(); ++it) it.value().seen = false;

    const double pageWidth = m_controller->pageWidth();
    const double pageHeight = m_controller->pageHeight();
    QHash<QPair<int, int>, TileNode> rebuilt;
    rebuilt.reserve(m_tiles.size());

    m_controller->forEachRenderTile(
        [this, &rebuilt, root, pageWidth, pageHeight](
            const koma::doc::TileCoord& coord, const std::vector<std::uint8_t>& pixels,
            std::uint64_t revision) {
            if (pixels.size() != 64u * 64u * 4u) return;
            const QPair<int, int> key{coord.x, coord.y};
            TileNode entry = m_tiles.value(key);
            const bool fresh = entry.node == nullptr || entry.revision != revision;
            if (fresh) {
                // Straight-alpha RGBA8888 → premultiplied ARGB32 for the GPU; the
                // conversion happens only when the tile actually changed.
                const QImage straight(pixels.data(), 64, 64, 64 * 4, QImage::Format_RGBA8888);
                const QImage premultiplied = straight.convertToFormat(
                    QImage::Format_ARGB32_Premultiplied);
                QSGTexture* texture =
                    window() ? window()->createTextureFromImage(premultiplied) : nullptr;
                if (!texture) return;
                if (entry.node == nullptr) {
                    entry.node = new QSGSimpleTextureNode();
                    root->appendChildNode(entry.node);
                }
                // Ownership stays here (setOwnsTexture(false), the default) and
                // the replaced texture is released with deleteLater(): the frame
                // that was just submitted may still reference it, and deleting a
                // QSGTexture out from under the renderer is a crash, not a leak.
                QSGTexture* previous = entry.node->texture();
                entry.node->setTexture(texture);
                if (previous && previous != texture) previous->deleteLater();
                entry.node->setFiltering(QSGTexture::Linear);
                entry.revision = revision;
            }
            // Geometry is in canvas pixels; a page-edge tile shows part of its
            // texture, hence the source rectangle.
            // A page narrower than its tile grid shows only part of the tile.
            const double tileX = static_cast<double>(coord.x) * 64.0;
            const double tileY = static_cast<double>(coord.y) * 64.0;
            const double w = std::min(64.0, pageWidth - tileX);
            const double h = std::min(64.0, pageHeight - tileY);
            if (w <= 0.0 || h <= 0.0) return;
            entry.rect = QRectF(tileX, tileY, w, h);
            entry.node->setRect(entry.rect);
            entry.node->setSourceRect(QRectF(0, 0, w, h));
            entry.seen = true;
            rebuilt.insert(key, entry);
        });

    // Drop nodes whose tiles are no longer visible.
    for (auto it = m_tiles.begin(); it != m_tiles.end(); ++it) {
        if (!it.value().seen) {
            root->removeChildNode(it.value().node);
            if (it.value().node->texture()) it.value().node->texture()->deleteLater();
            delete it.value().node;
        }
    }
    m_tiles = rebuilt;
    m_textureCount = m_tiles.size();
    m_tilesDrawn = m_tiles.size();
    m_dirty = false;
    return root;
}

}  // namespace koma::ui
