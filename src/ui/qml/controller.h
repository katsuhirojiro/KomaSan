// Koma-San — X-sheet controller (C++ ⇄ QML boundary).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Rules this adapter must never break (checked by tests/qml/controller_test.cpp):
//   * no QML-visible setter bypasses `SheetEngine::edit()`;
//   * no document state is cached here — every getter reads the engine;
//   * every edit emits `changed(span)` built from `changedRows(...)`;
//   * a rejected operation leaves the document untouched and reports why.
#pragma once

#include "canvas/thumbnail.h"
#include "doc/document.h"
#include "doc/history.h"
#include "doc/sheet_history.h"
#include "sheet_engine.h"
#include "view.h"

#include <QObject>
#include <functional>
#include <unordered_map>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

namespace koma::ui {

class SheetController : public QObject {
    Q_OBJECT
    Q_PROPERTY(int rowCount READ rowCount NOTIFY documentChanged)
    Q_PROPERTY(int levelCount READ levelCount NOTIFY documentChanged)
    Q_PROPERTY(int frame READ frame WRITE setFrame NOTIFY frameChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY documentChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY documentChanged)
    Q_PROPERTY(QString undoLabel READ undoLabel NOTIFY documentChanged)
    Q_PROPERTY(QVariantList levelNames READ levelNames NOTIFY documentChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    //! Frames per second of the scene, for the compact bar's playback line.
    Q_PROPERTY(int fps READ fps NOTIFY documentChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY errorOccurred)

public:
    explicit SheetController(QObject* parent = nullptr);

    // --- document ------------------------------------------------------
    //! Bind this controller to one page's X-sheet inside the shared document.
    //!
    //! After this call the sheet *is* the document's: the engine edits the
    //! page's own `anim::Scene`, every gesture is recorded in the document's
    //! history (the same stack the canvas uses), and undo/redo walk that one
    //! stack. A page without an X-sheet gets one when `createIfMissing` is true
    //! — that is the only place the animation side creates document structure.
    //! Returns false (and stays detached) when the page does not exist.
    bool attach(koma::doc::Document* document, koma::doc::History* history,
                std::uint32_t pageId, bool createIfMissing = true);
    //! Back to the standalone sheet (the `--xsheet` workspace, its own file).
    void detach();
    bool bound() const { return m_document != nullptr; }

    //! Bind to the active page of a canvas controller. Free-function glue lives in
    //! `workspace_binding.h`, so the sheet controller does not have to know the
    //! canvas controller and the two cannot disagree about who owns what.
    std::uint32_t boundPageId() const { return m_pageId; }

    Q_INVOKABLE bool newDocument(int levels, int drawingsPerLevel, int hold);

    //! Append a column (level) to the sheet. `name` may be empty, in which case the
    //! column is called "Level N". One undo step: the history records the sheet's
    //! shape, so undo restores the column count and the names together.
    Q_INVOKABLE bool addLevel(const QString& name = QString());

    //! Remove column `index`. Refused while the column still holds drawings (the
    //! artist clears it first, so no artwork link disappears behind their back) and
    //! when it is the last column: a sheet always has at least one.
    Q_INVOKABLE bool removeLevel(int index);
    Q_INVOKABLE bool saveSheet(const QString& path);
    Q_INVOKABLE bool loadSheet(const QString& path);

    //! Read-only document access for C++ callers (tests, future exporters).
    //! Not invokable: QML must go through the window queries above.
    const koma::anim::Scene& scene() const { return m_engine.scene(); }

    int rowCount() const;
    int levelCount() const;
    int frame() const;
    void setFrame(int frame);
    bool canUndo() const;
    bool canRedo() const;
    QString undoLabel() const;
    QVariantList levelNames() const;
    bool playing() const { return m_playTimer.isActive(); }
    int fps() const;
    QString lastError() const { return m_lastError; }

    // --- virtualised window queries (docs 17 §2) ------------------------
    Q_INVOKABLE QVariantList rows(int firstRow, int rowCount, int onionBefore,
                                  int onionAfter) const;
    Q_INVOKABLE QVariantList cells(int firstRow, int rowCount, int firstLevel,
                                   int levelCount, int onionBefore,
                                   int onionAfter) const;
    //! Pixel → cell using the window the QML last asked for. `valid` is false
    //! outside the sheet, never a guessed cell.
    Q_INVOKABLE QVariantMap hitTest(int x, int y) const;
    Q_INVOKABLE QVariantMap geometry() const { return m_geometryMap; }
    Q_INVOKABLE void setViewport(int firstRow, int rowCount, int firstLevel,
                                 int levelCount, int rowHeight, int levelWidth,
                                 int headerWidth);

    // --- selection (view state, never document state) --------------------
    Q_INVOKABLE void selectCell(int row, int level);
    Q_INVOKABLE void extendSelection(int row, int level);
    Q_INVOKABLE void selectRows(int firstRow, int lastRow);
    Q_INVOKABLE void selectLevel(int level);
    Q_INVOKABLE QVariantMap selection() const;

    // --- edits (all through SheetEngine::edit) ---------------------------
    Q_INVOKABLE bool setCell(int row, int level, int drawingNumber);
    Q_INVOKABLE bool eraseSelection();
    Q_INVOKABLE bool insertFrames(int level, int row, int count);
    Q_INVOKABLE bool removeFrames(int level, int row, int count);
    Q_INVOKABLE bool moveSelection(int toLevel, int toRow, bool insert);
    Q_INVOKABLE bool copySelection();
    Q_INVOKABLE bool cutSelection();
    Q_INVOKABLE bool paste(int level, int row, int mode);  // 0=insert 1=overwrite 2=numbers
    Q_INVOKABLE bool applyPattern(const QString& name, int arg, int arg2);

    // --- exposure (docs/design/07-decision-register, D-3) -------------------
    //! The hold that contains `row` on `level`: { valid, runStart, runLength,
    //! number, drawing }. A hold is a run of consecutive rows exposing one drawing.
    Q_INVOKABLE QVariantMap holdAt(int row, int level) const;
    //! Grow (or shrink) the hold by `frames`, *refusing* to overwrite frames that
    //! already expose another drawing. One validated operation, one undo step: the
    //! compact menu and an X-sheet drag both call it.
    Q_INVOKABLE bool extendExposure(int level, int row, int frames);
    //! The drag door: extend the hold that contains `row` so that it ends at
    //! `newEndRow`. Same validation, same label, same undo step.
    Q_INVOKABLE bool extendTo(int level, int row, int newEndRow);
    //! The explicit alternative to a ripple: insert `frames` blank frames at the
    //! end of the hold, pushing later timing down. Never automatic.
    Q_INVOKABLE bool insertInsteadOfExtend(int level, int row, int frames);
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();

    // --- animation → artwork (docs 22 §2) --------------------------------
    //! Everything the selected cell's exposure means, resolved through the
    //! document: `valid`, `row`, `level`, `drawing`, `number`, `state`
    //! (blank | drawn | held | undrawn | missing), `artworkPage`, `label`.
    //! A blank cell, a hold, a registered-but-undrawn drawing and a missing
    //! drawing are four different answers, never one guess.
    Q_INVOKABLE QVariantMap selectedDrawing() const;
    //! Move the caret to the previous/next *drawing* in the selected column,
    //! stepping over holds (they are the same drawing) and blanks.
    Q_INVOKABLE bool selectPreviousDrawing();
    Q_INVOKABLE bool selectNextDrawing();
    //! Copy the selected drawing: new artwork page, new drawing in the same
    //! column, exposed where the selection is. One undoable step. Returns the new
    //! drawing number, or 0 with `lastError` set.
    Q_INVOKABLE int copySelectedDrawing();
    //! Give the selected drawing a new number. Refused for a number another
    //! drawing in the column already uses.
    Q_INVOKABLE bool renumberSelectedDrawing(int number);
    //! The drawings registered in the selected cell's column, as
    //! `{ number, label, id, artworkPage, exposed }` — the choices an artist can
    //! put on an exposure. Empty when the sheet is unbound or nothing is selected.
    Q_INVOKABLE QVariantList drawingChoices() const;
    //! Put an *existing* drawing on the selected exposure. The drawing, its
    //! artwork page and its holds are untouched: only this cell changes what it
    //! exposes, as one undoable step. Refuses a number the column does not have,
    //! and a drawing the cell already exposes (nothing to undo, so nothing pushed).
    Q_INVOKABLE bool assignSelectedDrawing(int number);
    //! The X-sheet position an artwork visit must come back to.
    Q_INVOKABLE void rememberSheetPosition();
    Q_INVOKABLE bool returnToRememberedPosition();
    Q_INVOKABLE bool hasRememberedPosition() const { return m_hasRemembered; }

    // --- thumbnails (docs 22 §3) -----------------------------------------
    //! Installed by the shell: the artwork revision of a page, and where a
    //! rendered preview should go. Both stay out of this class so it keeps
    //! knowing nothing about the canvas controller or the image provider.
    using ArtworkRevisionFn = std::function<std::uint64_t(std::uint32_t)>;
    using ThumbnailSink =
        std::function<void(const QString& key, int width, int height,
                           const std::vector<std::uint8_t>& rgba)>;
    void setArtworkRevisionFn(ArtworkRevisionFn fn) { m_revision = std::move(fn); }
    void setThumbnailSink(ThumbnailSink sink) { m_sink = std::move(sink); }
    const koma::canvas::ThumbnailCache& thumbnailCache() const { return m_thumbnails; }

    // --- playback --------------------------------------------------------
    Q_INVOKABLE void stepFrame(int delta);
    Q_INVOKABLE void setPlayRange(int first, int last);
    Q_INVOKABLE void togglePlayback();
    Q_INVOKABLE void stopPlayback();

signals:
    //! { firstRow, lastRow, needsFullReload } — QML repaints only this span.
    void changed(const QVariantMap& span);
    void documentChanged();
    void frameChanged(int frame);
    void selectionChanged();
    void playingChanged();
    void errorOccurred(const QString& message);
    //! The view must scroll so `row` stays visible (drawing navigation).
    void scrollToRow(int row);

    //! Forwarded by the Q_PROPERTY `lastError` notify.
    //! (Kept as one signal so QML gets both a property and an event.)

private:
    //! Re-point the engine after the page's scene may have been replaced or
    //! destroyed (an undo of "enable animation", a page deletion). Detaches and
    //! reports when the sheet is gone, instead of editing freed memory.
    void resync();
    koma::anim::ViewGeometry viewGeometry() const;
    void reportError(const QString& message);
    //! Keep the selection inside the document after a structural edit. OpenToonz
    //! leaves a stale selection here (xsheetcmd.cpp doInsertSceneFrame never
    //! touches it); clamping is a deliberate, documented deviation.
    void clampSelection();
    bool commit(const koma::anim::ChangeSet& changes, const QString& label);
    bool commitEdit(const QString& label,
                    const std::function<koma::anim::ChangeSet(
                        koma::anim::Scene&, koma::anim::hist::Txn&)>& fn);
    void onPlaybackTick();
    void refreshPlayRange();

    //! The selected cell as a position, or `valid=false` when nothing is selected.
    struct Spot {
        bool valid = false;
        int row = 0;
        int level = 0;
    };
    Spot selectionSpot() const;
    //! Shared by `selectPreviousDrawing`/`selectNextDrawing`.
    bool selectAdjacentDrawing(int direction);
    //! Re-queries everything and tells the view to reload: used after the document
    //! structure changed under the engine (a copied drawing inserts a page).
    void reloadEverything();
    //! `resync` clears the engine's selection; these hand back the artist's spot
    //! and frame when the edit, undo or redo happened on the same page.
    void rebindKeepingSelection();
    void restoreSpot(const Spot& spot, int frame);

    koma::anim::SheetEngine m_engine;
    // Bound mode: the authoritative sheet lives in `m_document` at `m_pageId`,
    // and history lives in `m_history`. Both are null when standalone.
    koma::doc::Document* m_document = nullptr;
    koma::doc::History* m_history = nullptr;
    std::uint32_t m_pageId = 0;
    koma::anim::PlaybackState m_playback;
    koma::anim::CellClipboard m_clipboard;
    QTimer m_playTimer;
    QString m_lastError;
    QVariantMap m_geometryMap;
    ArtworkRevisionFn m_revision;
    ThumbnailSink m_sink;
    //! Previews live here, keyed by page and revision, bounded by bytes. A scroll
    //! re-uses them; it never re-renders a drawing that has not changed.
    mutable koma::canvas::ThumbnailCache m_thumbnails;
    bool m_hasRemembered = false;
    int m_rememberRow = 0;
    int m_rememberLevel = 0;
    int m_rememberFrame = 0;
    int m_rememberFirstRow = 0;
    bool m_rememberPlaying = false;
};

}  // namespace koma::ui
