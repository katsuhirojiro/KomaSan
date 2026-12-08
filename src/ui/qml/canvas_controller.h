// Koma-San — canvas controller: the Qt boundary of the shared document.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Rules this adapter keeps (checked by tests/qml/canvas_test.cpp):
//   * document state lives in `doc::Document`, never in a QML copy;
//   * every structural change goes through `doc::ops::*`, which pushes exactly
//     one undo entry - so the layer panel and undo cannot disagree;
//   * the canvas is repainted from `canvas::Renderer` dirty rectangles, not by
//     repainting everything;
//   * a rejected operation reports why and changes nothing.
#pragma once

#include "canvas/camera.h"
#include "canvas/renderer.h"
#include "canvas/tile_cache.h"
#include "doc/document.h"
#include "doc/history.h"
#include "paint/live_stroke.h"
#include "paint/tools.h"

#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QPointF>
#include <QRect>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <functional>
#include <memory>

namespace koma::ui {

class CanvasController;

//! The layer panel's model: one row per layer of the active page, top layer
//! first (the order an artist sees), reading straight from the document.
class LayerListModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        KindRole,
        VisibleRole,
        LockedRole,
        OpacityRole,
        ActiveRole,
        LayerIdRole,
    };

    explicit LayerListModel(CanvasController* controller);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    //! Rebuilds the rows from the document (called after any change).
    void refresh();

private:
    CanvasController* m_controller = nullptr;
};

class CanvasController : public QObject {
    Q_OBJECT
    Q_PROPERTY(int pageCount READ pageCount NOTIFY documentChanged)
    Q_PROPERTY(int pageIndex READ pageIndex NOTIFY documentChanged)
    Q_PROPERTY(QString pageName READ pageName NOTIFY documentChanged)
    Q_PROPERTY(int layerIndex READ activeLayerRow NOTIFY layersChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(QString undoLabel READ undoLabel NOTIFY historyChanged)
    Q_PROPERTY(QString redoLabel READ redoLabel NOTIFY historyChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY errorOccurred)
    Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY cameraChanged)
    Q_PROPERTY(qreal rotation READ rotation WRITE setRotation NOTIFY cameraChanged)
    Q_PROPERTY(qreal pageWidth READ pageWidth NOTIFY documentChanged)
    Q_PROPERTY(qreal pageHeight READ pageHeight NOTIFY documentChanged)
    Q_PROPERTY(QObject* layerModel READ layerModel CONSTANT)
    Q_PROPERTY(QStringList brushNames READ brushNames CONSTANT)
    Q_PROPERTY(int lastFrameVisibleTiles READ lastFrameVisibleTiles NOTIFY framePrepared)
    Q_PROPERTY(int lastFrameRebuiltTiles READ lastFrameRebuiltTiles NOTIFY framePrepared)
    Q_PROPERTY(int lastFrameDrawnTiles READ lastFrameDrawnTiles NOTIFY framePrepared)
    Q_PROPERTY(int brushIndex READ brushIndex WRITE setBrushIndex NOTIFY toolChanged)
    Q_PROPERTY(qreal brushSize READ brushSize WRITE setBrushSize NOTIFY toolChanged)

public:
    explicit CanvasController(QObject* parent = nullptr);
    ~CanvasController() override;

    // --- document -------------------------------------------------------
    Q_INVOKABLE bool newIllustration(int width, int height);
    Q_INVOKABLE bool newStoryboard(int pages, int width, int height);
    Q_INVOKABLE bool save(const QString& path);
    Q_INVOKABLE bool load(const QString& path);

    int pageCount() const;
    int pageIndex() const { return m_pageIndex; }
    QString pageName() const;
    qreal pageWidth() const;
    qreal pageHeight() const;

    // --- layers ---------------------------------------------------------
    QObject* layerModel();
    int activeLayerRow() const;
    Q_INVOKABLE void selectLayerRow(int row);

    Q_INVOKABLE bool addRasterLayer();
    Q_INVOKABLE bool addVectorLayer();
    Q_INVOKABLE bool deleteActiveLayer();
    Q_INVOKABLE bool duplicateActiveLayer();
    Q_INVOKABLE bool renameLayerRow(int row, const QString& name);
    Q_INVOKABLE bool moveLayerRowUp(int row);
    Q_INVOKABLE bool moveLayerRowDown(int row);
    Q_INVOKABLE bool setLayerVisible(int row, bool visible);
    Q_INVOKABLE bool setLayerLocked(int row, bool locked);
    Q_INVOKABLE bool setLayerOpacity(int row, qreal opacity);

    // --- pages ----------------------------------------------------------
    Q_INVOKABLE bool addPage();
    Q_INVOKABLE bool deletePage();
    Q_INVOKABLE bool duplicatePage();
    Q_INVOKABLE bool movePageUp();
    Q_INVOKABLE bool movePageDown();
    Q_INVOKABLE void selectPage(int index);
    Q_INVOKABLE bool renamePage(const QString& name);

    // --- camera ---------------------------------------------------------
    qreal zoom() const;
    void setZoom(qreal zoom);
    qreal rotation() const;
    void setRotation(qreal degrees);
    Q_INVOKABLE void zoomAt(qreal x, qreal y, qreal zoom);
    Q_INVOKABLE void panBy(qreal dx, qreal dy);
    Q_INVOKABLE void rotateBy(qreal degrees);
    Q_INVOKABLE void zoomToFit();

    // --- tools ----------------------------------------------------------
    QStringList brushNames() const;
    int brushIndex() const { return m_brushIndex; }
    void setBrushIndex(int index);
    qreal brushSize() const { return m_brushSize; }
    void setBrushSize(qreal size);

    // --- strokes (item coordinates; the controller maps to canvas space) --
    Q_INVOKABLE void setViewport(int width, int height);
    Q_INVOKABLE bool beginStroke(qreal x, qreal y, qreal pressure);
    Q_INVOKABLE bool continueStroke(qreal x, qreal y, qreal pressure);
    Q_INVOKABLE bool endStroke();
    Q_INVOKABLE void cancelStroke();

    // --- history --------------------------------------------------------
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
    bool canUndo() const;
    bool canRedo() const;
    QString undoLabel() const;
    QString redoLabel() const;

    QString lastError() const { return m_lastError; }

    //! What the last render pass had to do: visible tiles, how many were
    //! recomposited, and how many are drawn. The UI's own answer to "did this
    //! stroke repaint the whole canvas?".
    int lastFrameVisibleTiles() const { return m_lastFrameVisible; }
    int lastFrameRebuiltTiles() const { return m_lastFrameRebuilt; }
    int lastFrameDrawnTiles() const { return m_lastFrameDrawn; }

    // --- C++ access (tests, and the QML item's render pass) --------------
    const koma::doc::Document& document() const { return m_document; }
    koma::doc::History& history() { return m_history; }
    //! A copy under the lock: the render thread must never read the live camera
    //! while the GUI thread is panning.
    koma::canvas::Camera cameraCopy() const;
    koma::canvas::Camera& camera() { return m_camera; }
    const koma::canvas::Camera& camera() const { return m_camera; }
    koma::canvas::TileCache& tileCache() { return m_cache; }
    koma::doc::Page* activePage();
    koma::doc::Layer* activeLayer();

    //! Runs `fn` for every visible tile that has pixels, with the composite
    //! pixels and the tile's cache revision. Used by the scene-graph item; the
    //! lock makes GUI-side edits and render-thread reading safe.
    void forEachRenderTile(const std::function<void(const doc::TileCoord&,
                                                    const std::vector<std::uint8_t>&,
                                                    std::uint64_t revision)>& fn);
    //! Canvas→item and item→canvas, for the item's geometry and tests.
    QPointF mapCanvasToItem(QPointF canvasPoint) const;
    QPointF mapItemToCanvas(QPointF itemPoint) const;

signals:
    void documentChanged();
    void layersChanged();
    void cameraChanged();
    void historyChanged();
    void toolChanged();
    void errorOccurred(const QString& message);
    void framePrepared();
    //! Canvas-space rectangle that must be repainted (one stroke sample).
    void canvasDirty(const QRect& canvasRect);

private:
    void reportError(const QString& message);
    void notifyDocumentChanged();
    koma::paint::BrushSpec currentSpec() const;
    void invalidate(const doc::Rect& canvasRect);
    void invalidateLocked(const doc::Rect& canvasRect);
    //! Repaint rectangle for a canvas-space dirty area, expanded to whole tiles:
    //! the composited unit is a tile, so repainting less than the tiles that were
    //! recomposited can leave ink that never reaches the screen.
    QRect repaintRectFor(const doc::Rect& canvasRect) const;
    void fitCamera();

    koma::doc::Document m_document;
    koma::doc::History m_history;
    koma::canvas::Camera m_camera;
    //! True once the person has zoomed or panned: then a resize must not refit.
    bool m_viewAdjusted = false;
    koma::canvas::TileCache m_cache;
    koma::canvas::Renderer m_renderer;
    std::unique_ptr<koma::paint::LiveStroke> m_stroke;
    std::unique_ptr<koma::doc::TileRecorder> m_recorder;
    std::uint32_t m_strokePageId = 0;
    std::uint32_t m_strokeLayerId = 0;
    std::int64_t m_strokeStartUs = 0;
    //! Union of every area this stroke has touched. `endStroke` repaints all of
    //! it: the incremental rectangles are a hint for the next frame, not a
    //! guarantee about which tiles changed, and a tile invalidated before the ink
    //! was committed would otherwise stay stale until something else touched it.
    doc::Rect m_strokeDirty{};
    QElapsedTimer m_clock;

    LayerListModel m_layerModel;
    mutable QMutex m_mutex;

    int m_lastFrameVisible = 0;
    int m_lastFrameRebuilt = 0;
    int m_lastFrameDrawn = 0;
    int m_pageIndex = 0;
    std::uint32_t m_activeLayerId = 0;
    int m_brushIndex = static_cast<int>(koma::paint::BrushId::Pencil);
    qreal m_brushSize = 6.0;
    QString m_lastError;
};

}  // namespace koma::ui
