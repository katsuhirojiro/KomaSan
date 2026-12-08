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

#include "sheet_engine.h"
#include "view.h"

#include <QObject>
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
    Q_PROPERTY(QString lastError READ lastError NOTIFY errorOccurred)

public:
    explicit SheetController(QObject* parent = nullptr);

    // --- document ------------------------------------------------------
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
    koma::anim::PlaybackState m_playback;
    koma::anim::CellClipboard m_clipboard;
    QTimer m_playTimer;
    QString m_lastError;
    QVariantMap m_geometryMap;
};

}  // namespace koma::ui
