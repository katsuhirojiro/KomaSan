// Koma-San — X-sheet controller (C++ ⇄ QML boundary).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// STATUS: this header is the pinned contract for the QML layer. It is **not
// compiled in the current environment** (no Qt development headers — see
// docs/architecture/17 §7). Its API is mirrored by
// `src/ui/qml/SheetBridge.qmltypes`, which `tools/lint-qml.sh` feeds to
// qmllint, so the QML is type-checked against this contract even though the
// implementation cannot be built yet. When the toolchain is available the only
// work left is the mechanical body: forward each call to `SheetEngine` and
// translate `ChangeSet` into the `changed()` signal.
//
// Rules this adapter must never break:
//   * no QML-visible setter may bypass `SheetEngine::edit()`;
//   * no cached document state may outlive a call (the engine is the truth);
//   * every edit emits `changed(span)` built from `changedRows(...)`.
#pragma once

#include "sheet_engine.h"
#include "view.h"

#include <QObject>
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

public:
    explicit SheetController(QObject* parent = nullptr);

    int rowCount() const;
    int levelCount() const;
    int frame() const;
    void setFrame(int frame);
    bool canUndo() const;
    bool canRedo() const;
    QString undoLabel() const;
    QVariantList levelNames() const;

    // --- virtualised window queries (docs 17 §2) ------------------------
    Q_INVOKABLE QVariantList rows(int firstRow, int rowCount, int onionBefore,
                                  int onionAfter) const;
    Q_INVOKABLE QVariantList cells(int firstRow, int rowCount, int firstLevel,
                                   int levelCount, int onionBefore,
                                   int onionAfter) const;
    Q_INVOKABLE QVariantMap hitTest(int x, int y) const;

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

signals:
    //! { firstRow, lastRow, needsFullReload } — QML repaints only this span.
    void changed(const QVariantMap& span);
    void documentChanged();
    void frameChanged(int frame);
    void selectionChanged();

private:
    koma::anim::SheetEngine m_engine;
};

}  // namespace koma::ui
