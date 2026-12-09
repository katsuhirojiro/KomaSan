// Koma-San — sheet engine facade implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "sheet_engine.h"
#include "ops.h"

#include <algorithm>
#include <utility>

namespace koma::anim {
namespace {

//! Qualify the free functions explicitly: several members share their names.
inline ChangeSet opSetCell(Scene& scene, hist::Txn& txn, int row, int level,
                           Exposure exposure) {
    return koma::anim::setCell(scene, txn, row, level, exposure);
}

}  // namespace

SheetEngine::SheetEngine(int levelCount) {
    for (int i = 0; i < levelCount; ++i) {
        Level level;
        level.id = m_owned.allocateLevelId();
        level.name = "Level " + std::to_string(i + 1);
        m_owned.levels.push_back(std::move(level));
    }
}

void SheetEngine::bindScene(Scene* scene) {
    m_scene = scene ? scene : &m_owned;
    m_undo.clear();
    m_selection = SelectionState{};
    m_playback = PlaybackState{};
    m_playing = false;
}

void SheetEngine::reset(Scene scene) {
    *m_scene = std::move(scene);
    m_undo.clear();
    m_selection = SelectionState{};
    m_playback = PlaybackState{};
    m_playing = false;
}

ChangeSet SheetEngine::edit(
    const std::string& label,
    const std::function<ChangeSet(Scene&, hist::Txn&)>& fn) {
    if (!fn) return ChangeSet{};
    hist::Txn txn(*m_scene);
    const int rowsBefore = m_scene->rowCount();
    const int levelsBefore = m_scene->levelCount();
    ChangeSet changes = fn(*m_scene, txn);

    // Operations flag LengthChanged/LevelsChanged conservatively (a cell write
    // may grow the sheet, a filter may add a level). Report those kinds only
    // when the document really changed shape: otherwise every cell edit would
    // force the view to reload the whole sheet (docs 17 §4).
    const bool lengthChanged = m_scene->rowCount() != rowsBefore;
    const bool levelsChanged = m_scene->levelCount() != levelsBefore;
    ChangeSet reported;
    changes.forEach([&](Change change) {
        if (change.kind == Change::Kind::LengthChanged && !lengthChanged) return;
        if (change.kind == Change::Kind::LevelsChanged && !levelsChanged) return;
        reported.add(change);
    });

    if (txn.empty()) return reported;  // nothing happened: keep the stack clean
    if (m_undoTracking) m_undo.push(txn.finish(label));
    return reported;
}

ChangeSet SheetEngine::undo() {
    ChangeSet changes;
    if (!m_undo.undo(*m_scene)) return changes;
    changes.addLevels();
    changes.addLength();
    m_playback.frame = std::clamp(m_playback.frame, 0,
                                  std::max(0, m_scene->rowCount() - 1));
    return changes;
}

ChangeSet SheetEngine::redo() {
    ChangeSet changes;
    if (!m_undo.redo(*m_scene)) return changes;
    changes.addLevels();
    changes.addLength();
    return changes;
}

void SheetEngine::setFrame(int frame) {
    m_playback.frame = std::clamp(frame, 0, std::max(0, m_scene->rowCount() - 1));
    m_selection.active.row = m_playback.frame;
}

void SheetEngine::stepPlayback() {
    m_playback.frame = advanceFrame(*m_scene, m_playback, m_playback.frame);
    m_selection.active.row = m_playback.frame;
}

ChangeSet SheetEngine::setCell(int level, int row, Exposure exposure) {
    return edit("Set Cell", [&](Scene& scene, hist::Txn& txn) {
        return opSetCell(scene, txn, row, level, exposure);
    });
}

ChangeSet SheetEngine::insertFrames(int level, int row, int count) {
    return edit("Insert Frames", [&](Scene& scene, hist::Txn& txn) {
        return koma::anim::insertFrames(scene, txn, row, level, count);
    });
}

ChangeSet SheetEngine::removeFrames(int level, int row, int count) {
    return edit("Remove Frames", [&](Scene& scene, hist::Txn& txn) {
        return koma::anim::removeFrames(scene, txn, row, level, count);
    });
}

ChangeSet SheetEngine::moveCells(int fromLevel, int fromRow, int rows,
                                int toLevel, int toRow, bool insert) {
    return edit("Move Cells", [&](Scene& scene, hist::Txn& txn) {
        return koma::anim::moveCells(scene, txn, fromLevel, fromRow, rows,
                                     toLevel, toRow, insert);
    });
}

ChangeSet SheetEngine::copySelection() {
    m_clipboard = koma::anim::copy(*m_scene, m_selection.range());
    return ChangeSet{};
}

ChangeSet SheetEngine::pasteAt(int level, int row, PasteMode mode) {
    return edit("Paste", [&](Scene& scene, hist::Txn& txn) {
        return koma::anim::paste(scene, txn, level, row, m_clipboard, mode);
    });
}

ChangeSet SheetEngine::undoableClearSelection() {
    const CellRange range = m_selection.range();
    return edit("Clear Cells", [&](Scene& scene, hist::Txn& txn) {
        ChangeSet changes;
        for (int level = range.from.level; level <= range.to.level; ++level) {
            const int rows = range.to.row - range.from.row + 1;
            const ChangeSet part =
                koma::anim::clearFrames(scene, txn, range.from.row, level, rows);
            part.forEach([&](Change change) {
                if (change.kind == Change::Kind::CellsChanged)
                    changes.addCells(change.level, change.rowBegin, change.rowEnd);
            });
        }
        return changes;
    });
}

}  // namespace koma::anim
