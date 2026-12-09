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

#include "doc/document.h"
#include "doc/history.h"
#include "doc/sheet_history.h"
#include "sheet_engine.h"
#include "view.h"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

namespace koma::ui {

class CanvasController;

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

    //! Follow a canvas controller: whenever its active page changes, re-bind to
    //! that page's X-sheet. This is what makes the Animate workspace mean "the
    //! X-sheet of the page I am drawing", not a second document (docs 21 §6).
    //! The controller does not take ownership and does not create a sheet; the
    //! page must already have one (the canvas controller adds it, undoably).
    void follow(CanvasController* canvas);
    std::uint32_t boundPageId() const { return m_pageId; }

    Q_INVOKABLE bool newDocument(int levels, int drawingsPerLevel, int hold);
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
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();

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
};

}  // namespace koma::ui
