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
#include "canvas/thumbnail.h"
#include "canvas/renderer.h"
#include "canvas/tile_cache.h"
#include "doc/document.h"
#include "doc/history.h"
#include "doc/recovery.h"
#include "doc/vector.h"
#include "doc/vector_ops.h"
#include "latency.h"
#include "paint/live_stroke.h"
#include "paint/shape_tool.h"
#include "paint/tools.h"
#include "pointer_state.h"

#include <QAbstractListModel>
#include <QDateTime>
#include <QElapsedTimer>
#include <QImage>
#include <QMutex>
#include <QSizeF>
#include <QTransform>
#include <QObject>
#include <QPointF>
#include <QRect>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <atomic>
#include <map>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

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

public:
    //! What a press means. Freehand is the brush pipeline; Line/Curve generate a
    //! path through the same dabs; the vector modes edit strokes. Declared before
    //! the properties so `Q_PROPERTY(int toolMode ...)` can document it.
    enum class ToolMode : std::uint8_t {
        Freehand = 0,
        Line = 1,
        Curve = 2,
        VectorPen = 3,
        VectorSelect = 4,
        VectorErase = 5,
    };
    Q_ENUM(ToolMode)

    //! Vector edits that are one undoable operation each.
    enum class TransformOp : std::uint8_t { Move = 0, Scale = 1, Rotate = 2 };

private:
    // --- Animate drawing mode (D-7, D-8 in docs/design/07-decision-register) ---
    //! Which frame Animate is on. The sheet owns time; the canvas borrows it so a
    //! stroke can know which cell it is about to fill.
    Q_PROPERTY(int frame READ frame WRITE setFrame NOTIFY frameChanged)
    //! Which column a new drawing lands in, and which drawing columns show.
    Q_PROPERTY(int animateLevel READ animateLevel WRITE setAnimateLevel NOTIFY animateLevelChanged)
    //! How many columns the sheet has, and what the current one is called: the
    //! compact bar needs both to offer column navigation without opening the sheet.
    Q_PROPERTY(int animateLevelCount READ animateLevelCount NOTIFY animateLevelChanged)
    Q_PROPERTY(QString animateLevelName READ animateLevelName NOTIFY animateLevelChanged)
    //! True while the Animate workspace is in drawing mode: the first stroke on an
    //! empty frame creates the drawing, its page and its exposure as one edit.
    Q_PROPERTY(bool animateDrawing READ animateDrawing WRITE setAnimateDrawing NOTIFY animateDrawingChanged)
    //! "frame 12 / 48 · drawing 7 · level 1 · hold 2" — the one line that says
    //! which of the four identities (frame, exposure, drawing, artwork) is on screen.
    Q_PROPERTY(QString drawingIdentity READ drawingIdentity NOTIFY frameChanged)
    Q_PROPERTY(bool creatingDrawing READ creatingDrawing NOTIFY frameChanged)

    Q_PROPERTY(int pageCount READ pageCount NOTIFY documentChanged)
    Q_PROPERTY(int pageIndex READ pageIndex NOTIFY documentChanged)
    Q_PROPERTY(QString pageName READ pageName NOTIFY documentChanged)
    Q_PROPERTY(int layerIndex READ activeLayerRow NOTIFY layersChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    //! True from the press that opens a stroke until the release that closes it.
    //! The canvas uses it to stop paying for smooth sampling while the line is
    //! being laid down: nearest-neighbour tiles are indistinguishable under a
    //! pen tip, bilinear filtering on every tile at 60 Hz is not free.
    Q_PROPERTY(bool drawingActive READ drawingActive NOTIFY drawingActiveChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(QString undoLabel READ undoLabel NOTIFY historyChanged)
    Q_PROPERTY(QString redoLabel READ redoLabel NOTIFY historyChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY errorOccurred)
    //! True when the document has changes that a save would lose. The history
    //! decides: presentation work — zoom, selection, thumbnails — never enters it,
    //! so it can never make a clean document dirty (docs 22 §4).
    Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged)
    Q_PROPERTY(QString currentPath READ currentPath NOTIFY documentChanged)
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

    // --- tool modes (what a press means) --------------------------------
    //! Freehand draws with the brush pipeline; Line/Curve generate a path through
    //! the same dabs; the vector modes edit strokes. One enum, so the QML strip,
    //! the shortcuts and the tests cannot disagree about what mode 3 is.
    Q_PROPERTY(int toolMode READ toolMode WRITE setToolMode NOTIFY toolChanged)
    Q_PROPERTY(QStringList toolModeNames READ toolModeNames CONSTANT)
    Q_PROPERTY(QString toolName READ toolName NOTIFY toolChanged)

    // --- Brush Studio: the *current tool's* character --------------------
    //! These change the tool, not the document: a size and a taper belong to the
    //! pencil, not to the page, and switching tools must not carry them over
    //! (a shading tool that inherited the ink pen's 0.9 opacity would be a bug
    //! the artist could not see). Values are per tool and reset on demand.
    Q_PROPERTY(qreal toolSize READ toolSize WRITE setToolSize NOTIFY toolChanged)
    Q_PROPERTY(qreal toolOpacity READ toolOpacity WRITE setToolOpacity NOTIFY toolChanged)
    Q_PROPERTY(qreal toolHardness READ toolHardness WRITE setToolHardness NOTIFY toolChanged)
    Q_PROPERTY(qreal toolPressureWidth READ toolPressureWidth WRITE setToolPressureWidth NOTIFY toolChanged)
    Q_PROPERTY(qreal toolPressureAlpha READ toolPressureAlpha WRITE setToolPressureAlpha NOTIFY toolChanged)
    Q_PROPERTY(qreal toolSpacing READ toolSpacing WRITE setToolSpacing NOTIFY toolChanged)
    Q_PROPERTY(qreal toolStabilise READ toolStabilise WRITE setToolStabilise NOTIFY toolChanged)
    Q_PROPERTY(qreal toolPredictMs READ toolPredictMs WRITE setToolPredictMs NOTIFY toolChanged)
    Q_PROPERTY(qreal toolTaperPx READ toolTaperPx WRITE setToolTaperPx NOTIFY toolChanged)

    // --- pointer inspector (what the hand is actually reporting) ---------
    Q_PROPERTY(QString pointerKind READ pointerKind NOTIFY pointerStatsChanged)
    Q_PROPERTY(qreal pressure READ pressure NOTIFY pointerStatsChanged)
    Q_PROPERTY(qreal tiltX READ tiltX NOTIFY pointerStatsChanged)
    Q_PROPERTY(qreal tiltY READ tiltY NOTIFY pointerStatsChanged)
    Q_PROPERTY(qreal orientation READ orientation NOTIFY pointerStatsChanged)
    Q_PROPERTY(int capabilities READ capabilities NOTIFY pointerStatsChanged)
    Q_PROPERTY(QString capabilityNames READ capabilityNames NOTIFY pointerStatsChanged)
    Q_PROPERTY(int stylusSamples READ stylusSamples NOTIFY pointerStatsChanged)
    Q_PROPERTY(int fingerSamples READ fingerSamples NOTIFY pointerStatsChanged)
    Q_PROPERTY(int mouseSamples READ mouseSamples NOTIFY pointerStatsChanged)
    Q_PROPERTY(int rejectedSamples READ rejectedSamples NOTIFY pointerStatsChanged)
    Q_PROPERTY(qreal samplesPerSecond READ samplesPerSecond NOTIFY pointerStatsChanged)
    Q_PROPERTY(bool pressureActive READ pressureActive NOTIFY pointerStatsChanged)

    // --- latency, kept apart from processing time -----------------------
    Q_PROPERTY(qreal latencyLastMs READ latencyLastMs NOTIFY pointerStatsChanged)
    Q_PROPERTY(qreal latencyP50Ms READ latencyP50Ms NOTIFY pointerStatsChanged)
    Q_PROPERTY(qreal latencyP95Ms READ latencyP95Ms NOTIFY pointerStatsChanged)
    Q_PROPERTY(qreal latencyMaxMs READ latencyMaxMs NOTIFY pointerStatsChanged)
    Q_PROPERTY(int latencyCount READ latencyCount NOTIFY pointerStatsChanged)
    Q_PROPERTY(qreal processingLastMs READ processingLastMs NOTIFY pointerStatsChanged)
    Q_PROPERTY(qreal processingP50Ms READ processingP50Ms NOTIFY pointerStatsChanged)

    // --- vector artwork in the application ------------------------------
    Q_PROPERTY(bool vectorLayer READ isVectorLayer NOTIFY layersChanged)
    Q_PROPERTY(int vectorStrokes READ vectorStrokeCount NOTIFY layersChanged)
    // --- crash recovery ---------------------------------------------------
    //! Unsaved work from a previous session survived a process death: the shell
    //! shows the bar, the artist decides. `hasRecoverableWork` scans once, lazily.
    Q_PROPERTY(bool hasRecoverableWork READ hasRecoverableWork NOTIFY recoverableChanged)
    Q_PROPERTY(QString recoverableSummary READ recoverableSummary NOTIFY recoverableChanged)
    Q_PROPERTY(bool hasVectorSelection READ hasVectorSelection NOTIFY vectorSelectionChanged)
    Q_PROPERTY(QString vectorSelectionLabel READ vectorSelectionLabel NOTIFY vectorSelectionChanged)
    //! Recent projects, newest first: {path, title, kind}. Persisted in QSettings,
    //! so the project browser survives a restart without any account or cloud.
    Q_PROPERTY(QVariantList recentProjects READ recentProjects NOTIFY recentProjectsChanged)

public:
    explicit CanvasController(QObject* parent = nullptr);
    ~CanvasController() override;

    // --- recent projects -------------------------------------------------
    QVariantList recentProjects() const { return m_recent; }
    //! Record a project the artist opened or saved, newest first, at most eight
    //! entries, duplicates moved to the top. Persisted in QSettings.
    Q_INVOKABLE void rememberRecentProject(const QString& path);
    Q_INVOKABLE void clearRecentProjects();

    // --- document -------------------------------------------------------
    Q_INVOKABLE bool newIllustration(int width, int height, int dpi = 72);
    Q_INVOKABLE bool newStoryboard(int pages, int width, int height, int dpi = 72);
    //! A traditional animation project: one page, its X-sheet, the requested frame
    //! rate and an initial length in frames. The sheet's rows are blank: the first
    //! stroke still creates the first drawing (decision D-7).
    Q_INVOKABLE bool newAnimationProject(int width, int height, int fps, int frames,
                                         int dpi = 72);
    //! What the current project is, for the Project → Info dialog and the shell.
    Q_INVOKABLE QVariantMap projectSummary() const;
    //! A sane place to put a project that has never been saved: the document's own
    //! title in the platform's documents directory, with a .koma suffix.
    Q_INVOKABLE QString suggestedProjectPath() const;
    //! Every brush the pipeline can draw with: index, name, category, size,
    //! opacity, hardness and whether it erases or produces vector strokes. The
    //! brush menu is built from this, so it cannot drift from the renderer.
    Q_INVOKABLE QVariantList brushCatalog() const;
    //! Press a named brush into service (the menu's action). Returns false when the
    //! name is unknown, so a menu entry can never select nothing.
    Q_INVOKABLE bool selectBrushByName(const QString& name);
    //! The whole New-project sheet, in one call: type, size, dpi, page count, the
    //! layer template, fps/frames/levels, the template image and the title. The
    //! three constructors above stay (the command line and the tests use them);
    //! this is the only path the New project screen takes, so a setting the sheet
    //! offers and a setting the document receives cannot drift apart.
    //!
    //! Settings, all optional: `type` (0 illustration, 1 multi page, 2 animation),
    //! `title`, `width`, `height`, `dpi`, `pages`, `layers`, `layerTemplate`
    //! ("Single", "Line art", "Rough and ink", "Colour and line"), `fps`, `frames`,
    //! `levels`, `template` (path to an image copied onto every page).
    //! Returns false with `lastError` set, document untouched.
    Q_INVOKABLE bool createProject(const QVariantMap& settings);

    // --- page previews (the Pages screen) ---------------------------------
    //! Installed by the shell. The same shape as the X-sheet's sink, so the one
    //! image provider serves both and QML never learns a second URL scheme.
    using ThumbnailSink =
        std::function<void(const QString& key, int width, int height,
                           const std::vector<std::uint8_t>& rgba)>;
    void setThumbnailSink(ThumbnailSink sink) { m_thumbSink = std::move(sink); }
    //! URL of page `pageIndex`'s preview, or an empty string when there is no such
    //! page. Rendered by the same core thumbnail cache the X-sheet uses, so a page
    //! preview in the grid and a drawing preview in a cell cannot disagree about
    //! what a page looks like.
    Q_INVOKABLE QString pageThumbUrl(int pageIndex) const;
    //! One entry per page, in page order: `index`, `id`, `name`, `thumb`, `width`,
    //! `height`, `dpi`, `animated`, `current`. The Pages grid is built from this.
    Q_INVOKABLE QVariantList pageSummaries() const;
    //! Bumped whenever anything a page preview shows may have changed, so the grid
    //! knows to re-ask for its URLs.
    Q_INVOKABLE int pagePreviewRevision() const { return m_previewRevision; }

    //! The storyboard template workflow: import one image, generate `pages`
    //! independent pages, each with a locked template layer that references the
    //! *same* stored asset. The image is decoded once and stored once; nothing is
    //! copied per page. Replaces the current pages (the document's assets stay).
    Q_INVOKABLE bool importStoryboardTemplate(const QString& path, int pages,
                                              int width, int height, int dpi = 72);
    Q_INVOKABLE bool save(const QString& path);
    Q_INVOKABLE bool load(const QString& path);
    //! Saves to the current path, and marks the document clean only when the file
    //! was actually written. A failed save leaves it dirty, which is the point.
    Q_INVOKABLE bool saveToCurrentPath();
    //! Where `saveToCurrentPath` writes. Set by `load`, by `save`, or by the shell.
    Q_INVOKABLE void setCurrentPath(const QString& path);
    QString currentPath() const { return m_currentPath; }
    bool dirty() const { return !m_history.isClean(); }
    //! The user chose to lose the changes. Only the confirm dialog may call this.
    Q_INVOKABLE void discardChanges();

    // --- crash recovery -------------------------------------------------
    //! Where snapshots go. The shell leaves it alone; tests set it so a run cannot
    //! touch the developer's real recovery directory.
    Q_INVOKABLE void setRecoveryDirectory(const QString& directory);
    bool hasRecoverableWork();
    QString recoverableSummary() const;
    //! Adopt the snapshot as the current document. Refuses (and reports why) when
    //! the snapshot does not decode; never deletes a snapshot it could not read.
    Q_INVOKABLE bool recoverLastSnapshot();
    //! The artist declined. The snapshot is removed only here, or after a save.
    Q_INVOKABLE void discardRecoverableWork();
    //! Force a snapshot now (a flush before a risky operation; the tests' hook).
    Q_INVOKABLE bool captureRecoveryNow();
    //! A close was refused because the document is dirty; `QML` shows the dialog.
    //! Emitting from inside the class keeps the guard free of friend access.
    void notifyCloseRequested() { emit closeRequested(); }

    int pageCount() const;
    int pageIndex() const { return m_pageIndex; }
    QString pageName() const;
    qreal pageWidth() const;
    qreal pageHeight() const;

    //! The page whose X-sheet Animate is showing. In drawing mode the canvas may be
    //! open on a drawing's *artwork* page, which has no sheet of its own: the
    //! identity line, the frame queries and the sheet's own binding must read the
    //! sheet page, not the page the brush is on.
    const koma::doc::Page* animateSheetPage() const;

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
    //! Select the page with this id. Used by the animation → artwork navigation,
    //! which resolves a drawing to a page id and must not guess an index.
    Q_INVOKABLE bool selectPageById(int pageId);
    Q_INVOKABLE int pageId() const;
    //! Revision of a page's artwork: bumped whenever something that a thumbnail
    //! shows may have changed. Cheap by construction — no hashing of pixels.
    std::uint64_t pageArtworkRevision(std::uint32_t pageId) const;
    Q_INVOKABLE bool renamePage(const QString& name);

    // --- animation (the X-sheet of the page being drawn) ------------------
    //! True when the active page carries an X-sheet (docs 21: it lives in the
    //! document, so the sheet workspace and the canvas read the same object).
    Q_INVOKABLE bool pageHasAnimation() const;
    //! Gives the active page an X-sheet as one undoable step. Returns false when
    //! it already has one.
    Q_INVOKABLE bool ensureAnimationForPage();
    //! Creates a drawing (a new page with artwork, registered in the sheet's
    //! column `level`) and returns its drawing *number* — what
    //! `SheetController::setCell` takes — or 0 on failure.
    Q_INVOKABLE int newDrawingOnSheet(int level);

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
    //! The current tool's radius (the size slider); kept as the historical
    //! property name so existing QML and tests keep working.
    qreal brushSize() const;
    void setBrushSize(qreal size);

    // --- input (P1): the only path from a pointer to the document --------
    //! One sample, exactly as the platform reported it. Everything the canvas
    //! draws - freehand, shape, vector, selection - is dispatched from here, so
    //! there is one place where pressure, tilt, timestamps and pointer identity
    //! either survive or are lost.
    bool handlePointer(const PointerState& state);
    //! Called by the canvas item when a frame has finished painting, with the
    //! paint cost. Any thread. Never emits: the numbers are polled.
    void notePaint(double paintMs);

    //! A copy of the spec the next stroke will use (the Brush Studio's preview
    //! draws with it, so the sample and the stroke cannot disagree).
    koma::paint::BrushSpec previewSpec() const;

    // --- Brush Studio settings -------------------------------------------
    qreal toolSize() const;
    void setToolSize(qreal size);
    qreal toolOpacity() const;
    void setToolOpacity(qreal opacity);
    qreal toolHardness() const;
    void setToolHardness(qreal hardness);
    qreal toolPressureWidth() const;
    void setToolPressureWidth(qreal share);
    qreal toolPressureAlpha() const;
    void setToolPressureAlpha(qreal share);
    qreal toolSpacing() const;
    void setToolSpacing(qreal ratio);
    qreal toolStabilise() const;
    void setToolStabilise(qreal weight);
    qreal toolPredictMs() const;
    void setToolPredictMs(qreal ms);
    qreal toolTaperPx() const;
    void setToolTaperPx(qreal px);
    Q_INVOKABLE void resetToolDefaults();
    QString toolName() const;

    int toolMode() const { return m_toolMode; }
    void setToolMode(int mode);
    QStringList toolModeNames() const;

    // --- pointer inspector / latency --------------------------------------
    // The getter names match the QML property names exactly: a C++ test and a QML
    // binding should not have to remember two spellings of the same number.
    QString pointerKind() const { return koma::ui::pointerKindName(m_lastPointer.kind); }
    qreal pressure() const { return static_cast<qreal>(m_lastPointer.pressure); }
    qreal tiltX() const { return static_cast<qreal>(m_lastPointer.tiltX); }
    qreal tiltY() const { return static_cast<qreal>(m_lastPointer.tiltY); }
    qreal orientation() const { return static_cast<qreal>(m_lastPointer.orientation); }
    int capabilities() const { return static_cast<int>(m_lastPointer.capabilities); }
    QString capabilityNames() const {
        return koma::ui::capabilityNames(m_lastPointer.capabilities);
    }
    int stylusSamples() const { return m_stylusSamples; }
    int fingerSamples() const { return m_fingerSamples; }
    int mouseSamples() const { return m_mouseSamples; }
    int rejectedSamples() const { return m_rejectedSamples; }
    qreal samplesPerSecond() const { return m_samplesPerSecond; }
    //! True when the device that is drawing reports pressure: the difference
    //! between "the brush is pressure-sensitive" and "this tablet has pressure".
    bool pressureActive() const { return m_lastPointer.has(koma::paint::CapPressure); }
    qreal latencyLastMs() const;
    qreal latencyP50Ms() const;
    qreal latencyP95Ms() const;
    qreal latencyMaxMs() const;
    int latencyCount() const;
    qreal processingLastMs() const;
    qreal processingP50Ms() const;
    Q_INVOKABLE void resetLatency();

    // --- vector artwork ---------------------------------------------------
    bool isVectorLayer() const;
    int vectorStrokeCount() const;
    bool hasVectorSelection() const { return m_hasSelection; }
    QString vectorSelectionLabel() const;
    Q_INVOKABLE bool selectVectorAt(qreal x, qreal y);
    Q_INVOKABLE bool clearVectorSelection();
    Q_INVOKABLE bool moveSelectedVectorBy(qreal dx, qreal dy);
    Q_INVOKABLE bool nudgeSelectedVector(qreal dx, qreal dy);
    Q_INVOKABLE bool scaleSelectedVectorBy(qreal factor);
    Q_INVOKABLE bool rotateSelectedVectorBy(qreal degrees);
    Q_INVOKABLE bool deleteSelectedVector();
    Q_INVOKABLE bool eraseVectorAt(qreal x, qreal y);
    //! The stroke being drawn, in canvas space: the item draws it as a preview
    //! until the release commits it as a real, editable stroke.
    std::vector<koma::doc::VectorPoint> vectorPreview() const;
    koma::doc::Rect selectedVectorBounds() const;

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
    bool drawingActive() const { return m_drawingActive; }
    //! Emits `pointerStatsChanged` at most once per frame, and always when the phase
    //! changes (a press or a release must be seen immediately).
    void maybeEmitPointerStats();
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

public:
    int frame() const { return m_frame; }
    void setFrame(int frame);
    int animateLevel() const { return m_animateLevel; }
    int animateLevelCount() const;
    QString animateLevelName() const;
    //! Column navigation for the compact bar: clamped, never wrapped, and it keeps
    //! the frame (a column change is not a time change).
    Q_INVOKABLE void stepAnimateLevel(int delta);
    void setAnimateLevel(int level);
    bool animateDrawing() const { return m_animateDrawing; }
    void setAnimateDrawing(bool on);
    QString drawingIdentity() const;
    bool creatingDrawing() const { return m_pendingCreate.has_value(); }
    //! The cell (frame, level) is blank and a stroke would create a drawing.
    Q_INVOKABLE bool frameHasDrawing() const;
    //! The number of the drawing the current frame shows, 0 when blank.
    Q_INVOKABLE int currentDrawingNumber() const;
    //! D-3: how many frames the drawing on (frame, level) is held for.
    Q_INVOKABLE int currentHold() const;

signals:
    void drawingActiveChanged();
    void frameChanged();
    void animateLevelChanged();
    void animateDrawingChanged();

public:
    // --- C++ access (tests, and the QML item's render pass) --------------
    const koma::doc::Document& document() const { return m_document; }
    //! Non-const access for the sheet controller, which edits the document's own
    //! X-sheet in place. There is still exactly one document.
    koma::doc::Document& document() { return m_document; }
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
    //! pixels and the tile's cache revision. Kept for the C++ callers that want the
    //! raw bytes (the benchmark harness); the display layer uses `preparePaintFrame`.
    void forEachRenderTile(const std::function<void(const doc::TileCoord&,
                                                    const std::vector<std::uint8_t>&,
                                                    std::uint64_t revision)>& fn);

    //! One tile, ready to be drawn: an *owned* 64x64 RGBA8888 image and the canvas
    //! rectangle it covers. The image is implicitly shared, so passing the frame
    //! around costs a refcount, never a copy of pixels.
    struct DisplayTile {
        QRectF canvasRect;   //!< where to draw it: the part of the tile inside the page
        QRectF sourceRect;   //!< which part of `image` that is
        QImage image;        //!< the whole 64x64 tile, owned
        std::uint64_t revision = 0;
    };

    //! Everything the display layer needs to draw one frame, captured in a single
    //! pass with the document locked, on the calling (GUI) thread.
    //!
    //! Why a value and not a live view: `QQuickPaintedItem::paint()` runs on the
    //! scene graph's render thread. A painter that reaches back into the document
    //! there is a painter racing every edit the artist makes - the tile cache, the
    //! camera and the layer list can all be rewritten between two `drawImage`
    //! calls, and the previous implementation then drew from pointers into a
    //! `std::vector` that the GUI thread was free to reallocate. This frame is
    //! self-contained: after `preparePaintFrame()` returns, nothing it holds is
    //! shared with the document, and painting it cannot read a live model.
    struct PaintFrame {
        QTransform canvasToItem;      //!< canvas pixels -> item pixels
        QSizeF itemSize;              //!< the viewport the transform was built for
        QRectF page;                  //!< the paper, in canvas pixels (empty = no page)
        std::vector<DisplayTile> tiles;
        //! The vector tool's in-progress stroke, already in item pixels: an overlay
        //! is not a tile, and it must not be re-derived while painting either.
        std::vector<QPointF> overlayCentres;
        double overlayRadius = 0.0;
        QRectF selection;             //!< item pixels; null when nothing is selected
        bool smooth = true;           //!< false while a stroke is being laid down
        int tilesDrawn = 0;           //!< tiles that actually carry ink
    };

    //! Builds the frame the display layer draws. Locks the document, recomposites
    //! only the tiles the cache is missing, and copies a tile's bytes into an owned
    //! image only when that tile's revision changed - so a pinch (camera only, no
    //! new ink) costs no pixel copies at all.
    PaintFrame preparePaintFrame();
    //! Canvas→item and item→canvas, for the item's geometry and tests.
    QPointF mapCanvasToItem(QPointF canvasPoint) const;
    QPointF mapItemToCanvas(QPointF itemPoint) const;

signals:
    void documentChanged();
    //! A pointer sample was accepted or refused: the inspector reads the counts
    //! and the last sample's pressure/tilt through the properties above.
    void pointerStatsChanged();
    void vectorSelectionChanged();
    //! Something that is drawn as an overlay (selection box, in-progress vector
    //! stroke) changed, so the item must repaint even though no tile did.
    void overlayChanged();
    void layersChanged();
    void cameraChanged();
    void historyChanged();
    void toolChanged();
    void errorOccurred(const QString& message);
    void framePrepared();
    //! Canvas-space rectangle that must be repainted (one stroke sample).
    void canvasDirty(const QRect& canvasRect);
    //! The offer to recover changed state (appeared, was taken, was declined).
    void recoverableChanged();
    void dirtyChanged();
    //! A close was refused because the document is dirty: the workspace asks the
    //! artist what to do. Emitted from the window's close guard, never swallowed.
    void closeRequested();
    void recentProjectsChanged();

private:
    void reportError(const QString& message);
    // --- input dispatch (all of these are called with m_mutex held) -------
    koma::paint::InputSample toInputSample(const PointerState& state) const;
    bool ensureDrawable(koma::doc::Layer** layer, koma::doc::Page** page);
    bool beginStrokeSample(const PointerState& state);
    bool continueStrokeSample(const PointerState& state);
    bool shapePointer(const PointerState& state);
    bool vectorPenPointer(const PointerState& state);
    bool vectorSelectPointer(const PointerState& state);
    bool vectorErasePointer(const PointerState& state);
    bool beginShape(const PointerState& state);
    bool updateShape(const PointerState& state);
    bool finishShape();
    void cancelShape();
    bool commitVectorStroke();
    void cancelVectorStroke();
    koma::doc::Layer* vectorLayer();
    const koma::doc::Layer* vectorLayer() const;
    koma::doc::VectorStroke* selectedStroke();
    bool eraseStrokeAt(std::uint32_t strokeId);
    void noteSample(const PointerState& state);
    //! Ends the live stroke under the lock and reports what changed, so the caller
    //! can emit the dirty rectangle after unlocking.
    bool endStrokeLocked(doc::Rect* dirty, bool* pushed);
    //! D-7: make sure the current frame has an artwork page to draw into, creating
    //! the drawing, its page, its exposure and the single undoable edit that
    //! describes all three. Called with the lock held, before the stroke begins.
    bool ensureAnimateTargetLocked();
    //! Commit the pending creation edit (with the ink now in its page), or leave the
    //! document exactly as it was when the stroke was cancelled.
    bool commitPendingCreateLocked();
    void abandonPendingCreateLocked();
    bool selectAtLocked(float itemX, float itemY, bool* changed);
    bool transformSelected(TransformOp op, float amount);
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
    //! Page previews: keyed by page, bounded by bytes, re-rendered only when the
    //! page's artwork revision changes (the same cache the X-sheet uses).
    mutable koma::canvas::ThumbnailCache m_pageThumbs;
    ThumbnailSink m_thumbSink;
    int m_previewRevision = 0;
    koma::canvas::Camera m_camera;
    //! True once the person has zoomed or panned: then a resize must not refit.
    bool m_viewAdjusted = false;
    bool m_drawingActive = false;
    // The inspector's numbers change on every sample; the *signal* does not have to.
    // Coalescing it to one emission per frame keeps a 120 Hz stylus from re-evaluating
    // QML bindings 120 times a second while the artist is drawing.
    std::int64_t m_lastStatsEmitUs = 0;
    koma::paint::Phase m_lastStatsPhase = koma::paint::Phase::Release;
    koma::canvas::TileCache m_cache;
    //! Upload-ready copies of the cached tiles, keyed like the cache and replaced
    //! only when the tile's revision changes. `paint()` is handed these; it never
    //! sees a pointer into the cache, so an eviction cannot pull pixels out from
    //! under a frame that is being drawn.
    struct DisplayTileEntry {
        QImage image;
        std::uint64_t revision = 0;
        std::uint64_t stamp = 0;
    };
    std::map<koma::canvas::TileKey, DisplayTileEntry> m_displayTiles;
    std::uint64_t m_displayStamp = 0;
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

    // --- recovery -------------------------------------------------------
    void ensureRecoveryTarget();
    void refreshRecoverable();
    void captureRecoveryIfDue();
    koma::doc::RecoveryStore m_recovery;
    koma::doc::RecoveryInfo m_recoveryInfo;
    bool m_recoveryScanned = false;
    bool m_recoveryDeclined = false;
    bool m_recoveryAvailable = false;
    //! When this session began. A snapshot newer than this was written by *this*
    //! session's autosave, and offering it back as "unsaved work from an earlier
    //! session" is a lie the artist can see on the clock.
    qint64 m_sessionStartedAtMs = QDateTime::currentMSecsSinceEpoch();

    LayerListModel m_layerModel;
    mutable QMutex m_mutex;

    int m_lastFrameVisible = 0;
    int m_lastFrameRebuilt = 0;
    int m_lastFrameDrawn = 0;
    int m_pageIndex = 0;
    std::uint32_t m_activeLayerId = 0;
    QString m_currentPath;
    //! Per-page artwork revisions (docs 22 §3): thumbnail keys carry them, so a
    //! preview is re-rendered when its drawing changed and never otherwise.
    std::unordered_map<std::uint32_t, std::uint64_t> m_pageRevisions;
    std::uint64_t m_revisionClock = 0;
    bool m_lastDirty = false;
    int m_brushIndex = static_cast<int>(koma::paint::BrushId::Pencil);
    QString m_lastError;
    //! Why the last press was refused, set under the lock and reported after it.
    QString m_refusal;

    // --- tools: one spec per tool, so character never leaks between them ---
    std::vector<koma::paint::BrushSpec> m_specs;
    int m_toolMode = 0;  //!< ToolMode
    //! The eraser end of a stylus draws like the eraser whatever tool is picked.
    bool m_eraserOverride = false;

    // --- shapes -----------------------------------------------------------
    std::unique_ptr<koma::paint::ShapeTool> m_shape;
    //! What the current sample changed, collected under the lock and acted on
    //! after it: emitting a dirty rectangle while holding the document lock lets
    //! QML re-enter the controller and deadlock.
    doc::Rect m_lastStrokeDirty{};
    doc::Rect m_shapeDirty{};
    doc::Rect m_vectorDirty{};
    bool m_historyPushedThisUpdate = false;
    bool m_overlayThisUpdate = false;
    std::atomic<double> m_lastPaintMs{0.0};

    // --- vectors ----------------------------------------------------------
    std::vector<koma::doc::VectorPoint> m_vectorPoints;
    bool m_drawingVector = false;
    std::uint32_t m_selectedStroke = 0;
    bool m_hasSelection = false;
    //! Drag-to-move state: the stroke is transformed live (so the hand sees it
    //! move) and the *original* points are what the committed undo entry records.
    bool m_draggingVector = false;
    std::vector<koma::doc::VectorPoint> m_dragOriginal;
    float m_dragStartX = 0.0f;
    float m_dragStartY = 0.0f;
    float m_dragDx = 0.0f;
    float m_dragDy = 0.0f;
    koma::doc::Rect m_dragBounds{};

    // --- animate drawing mode (D-7) ----------------------------------------
    int m_frame = 0;
    int m_animateLevel = 0;
    bool m_animateDrawing = false;
    //! The creation edit, built at press and pushed at commit so it can carry the
    //! stroke's own ink and still be one undo step (decision D-7).
    std::optional<koma::doc::Edit> m_pendingCreate;
    //! Which page's X-sheet Animate reads (see `animateSheetPage`).
    std::uint32_t m_animateSheetPageId = 0;
    //! The pending edit's artwork page, kept so a cancelled stroke can be rolled
    //! back without guessing.
    std::uint32_t m_pendingArtworkId = 0;
    std::uint32_t m_pendingSheetPageId = 0;
    int m_pendingArtworkIndex = 0;
    //! True when a press switched the canvas to the frame's artwork page. The
    //! switch happens under the document lock, so the model refresh and the signals
    //! are deferred to after the unlock (emitting under the lock lets QML re-enter).
    bool m_animateTargetSwitched = false;

    // --- pointer statistics and latency -----------------------------------
    PointerState m_lastPointer;
    LatencyRecorder m_latency;
    int m_stylusSamples = 0;
    int m_fingerSamples = 0;
    int m_mouseSamples = 0;
    int m_rejectedSamples = 0;
    qreal m_samplesPerSecond = 0.0;
    std::int64_t m_rateWindowUs = 0;
    int m_rateCount = 0;
    std::int64_t m_lastSampleArrivalUs = 0;

    // --- recent projects ---------------------------------------------------
    QVariantList m_recent;
};

}  // namespace koma::ui
