// Koma-San — sheet engine facade.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The single entry point the QML layer is allowed to touch (ADR-0011). It owns
// the authoritative Scene and the undo stack, funnels every edit through one
// transaction path so undo can never be forgotten, and reports changes as
// fine-grained ChangeSets for the presentation layer to apply incrementally.
#pragma once

#include "changes.h"
#include "clipboard.h"
#include "history.h"
#include "model.h"
#include "playback.h"
#include "selection.h"

#include <functional>
#include <string>

namespace koma::anim {

class SheetEngine {
public:
    //! Undo depth (edits older than this are dropped). Exposed so tests can
    //! assert eviction behaviour without duplicating the constant.
    static constexpr std::size_t kHistoryLimitForTests =
        hist::UndoStack::kDefaultLimit;
    SheetEngine() = default;
    explicit SheetEngine(int levelCount);

    // --- document -----------------------------------------------------
    const Scene& scene() const { return m_scene; }
    void reset(Scene scene);

    // --- editing ------------------------------------------------------
    //! Run one edit. `fn` mutates the scene through a transaction; the result
    //! is pushed onto the undo stack only if the transaction did something.
    ChangeSet edit(const std::string& label,
                   const std::function<ChangeSet(Scene&, hist::Txn&)>& fn);

    bool canUndo() const { return m_undo.canUndo(); }
    bool canRedo() const { return m_undo.canRedo(); }
    std::string undoLabel() const { return m_undo.undoLabel(); }
    std::string redoLabel() const { return m_undo.redoLabel(); }
    ChangeSet undo();
    ChangeSet redo();
    void clearHistory() { m_undo.clear(); }

    // --- view state (never authoritative for document data) ------------
    SelectionState& selection() { return m_selection; }
    const SelectionState& selection() const { return m_selection; }
    PlaybackState& playback() { return m_playback; }
    const PlaybackState& playback() const { return m_playback; }
    CellClipboard& clipboard() { return m_clipboard; }
    const CellClipboard& clipboard() const { return m_clipboard; }

    void setFrame(int frame);
    int frame() const { return m_playback.frame; }
    void goToNextFrame() { setFrame(m_playback.frame + 1); }
    void goToPreviousFrame() { setFrame(m_playback.frame - 1); }
    void stepPlayback();

    // --- convenience edits (one-line wrappers, all undoable) ------------
    ChangeSet setCell(int level, int row, Exposure exposure);
    ChangeSet insertFrames(int level, int row, int count);
    ChangeSet removeFrames(int level, int row, int count);
    ChangeSet moveCells(int fromLevel, int fromRow, int rows, int toLevel,
                        int toRow, bool insert);
    ChangeSet copySelection();
    ChangeSet pasteAt(int level, int row, PasteMode mode);
    ChangeSet undoableClearSelection();

private:
    Scene m_scene;
    hist::UndoStack m_undo;
    SelectionState m_selection;
    PlaybackState m_playback;
    CellClipboard m_clipboard;
    bool m_playing = false;
};

}  // namespace koma::anim
