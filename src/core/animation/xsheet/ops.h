// Koma-San — X-sheet editing operations.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Every operation: mutates the scene in place, records undo primitives through
// `hist::Txn`, and returns a ChangeSet describing exactly what changed.
//
// Algorithms marked "ported" are adapted from OpenToonz (see docs/12 and the
// per-function provenance notes); behaviour notes and divergences are in
// docs/architecture/13-xsheet-fidelity-matrix.md.
#pragma once

#include "cell_range.h"
#include "changes.h"
#include "history.h"
#include "model.h"

#include <span>
#include <vector>

namespace koma::anim {

// ---------------------------------------------------------------- cell edits

//! Write one cell. Grows the level with blanks if `row` is past the end.
ChangeSet setCell(Scene& scene, hist::Txn& txn, int row, int level,
                  Exposure exposure);

//! Insert `count` blank frames, shifting later frames down (OpenToonz
//! `insertCells`).
ChangeSet insertFrames(Scene& scene, hist::Txn& txn, int row, int level,
                       int count);

//! Remove `count` frames, shifting later frames up (OpenToonz `removeCells`).
ChangeSet removeFrames(Scene& scene, hist::Txn& txn, int row, int level,
                       int count);

//! Clear cells leaving holes (OpenToonz `clearCells`) — *not* the same as
//! removing frames.
ChangeSet clearFrames(Scene& scene, hist::Txn& txn, int row, int level,
                      int count);

// ------------------------------------------------------------ range patterns

//! Reverse rows of each level in the range (ported `TXsheet::reverseCells`).
ChangeSet reverse(Scene& scene, hist::Txn& txn, CellRange range);

//! Mirror the range below itself: A B C D -> A B C D C B A
//! (ported `TXsheet::swingCells`).
ChangeSet swing(Scene& scene, hist::Txn& txn, CellRange range);

//! Repeat every run n times (ported `TXsheet::stepCells`).
ChangeSet step(Scene& scene, hist::Txn& txn, CellRange range, int n);

//! Keep every n-th row, dropping the rest (ported `TXsheet::eachCells`).
ChangeSet each(Scene& scene, hist::Txn& txn, CellRange range, int n);

//! Rotate each level's range up by one row (ported `TXsheet::rollupCells`).
ChangeSet rollUp(Scene& scene, hist::Txn& txn, CellRange range);

//! Rotate each level's range down by one row (ported `TXsheet::rolldownCells`).
ChangeSet rollDown(Scene& scene, hist::Txn& txn, CellRange range);

//! Repeat the range's pattern down to `upToRow` (ported `duplicateCells`).
ChangeSet duplicateTo(Scene& scene, hist::Txn& txn, CellRange range,
                      int upToRow);

//! Add one frame to every run (ported `increaseStepCells` pattern).
ChangeSet increaseStep(Scene& scene, hist::Txn& txn, CellRange range);

//! Remove one frame from every run longer than one (ported
//! `decreaseStepCells` pattern).
ChangeSet decreaseStep(Scene& scene, hist::Txn& txn, CellRange range);

//! Drag-move a rectangular block of `rows` cells from (fromLevel, fromRow) to
//! (toLevel, toRow) — the projection of the X-sheet drag tool.
//!
//! Same level: with `insert` the block is lifted and re-inserted (rows below
//! shift), otherwise it is copied over the destination and the source is
//! cleared (holes stay, as in OpenToonz's overwrite drag). Across levels: the
//! exposures are re-pointed at the target column and the artwork is copied
//! once per distinct drawing, then the source cells are cleared in place
//! (documented divergence: OpenToonz cells carry their own level).
ChangeSet moveCells(Scene& scene, hist::Txn& txn, int fromLevel, int fromRow,
                    int rows, int toLevel, int toRow, bool insert);

// --------------------------------------------------------------- hold edits

//! Grow or shrink a hold by dragging its last frame. Growing repeats the last
//! drawing; shrinking removes frames. (OpenToonz level-extender semantics.)
ChangeSet extendHold(Scene& scene, hist::Txn& txn, int level, int rowBegin,
                     int rowOldEnd, int rowNewEnd);

// -------------------------------------------------------------- timing ops

//! Re-expose distinct drawings at `step`, optionally separated by `blankStep`
//! empty frames (ported `TXsheet::reframeCells`).
ChangeSet reframe(Scene& scene, hist::Txn& txn, CellRange range, int step,
                  int blankStep = -1);

//! Integer rescale of a range (ported `TXsheet::timeStretch`).
ChangeSet timeStretch(Scene& scene, hist::Txn& txn, CellRange range,
                      int newRowCount);

//! Collapse each run to a single frame (ported `resetStepCells`).
ChangeSet resetStep(Scene& scene, hist::Txn& txn, CellRange range);

// ------------------------------------------------------------- drawings

//! Expose existing drawings sequentially, each held `params.step` frames,
//! skipping `params.increment - 1` drawings between exposures.
struct ExposeParams {
    int step = 1;       //!< frames per drawing (hold length)
    int increment = 1;  //!< drawing stride (1 = every drawing)
    int count = -1;     //!< -1 = all drawings
};
ChangeSet exposeDrawings(Scene& scene, hist::Txn& txn, int level, int row,
                         std::span<const DrawingId> drawings,
                         ExposeParams params);

//! Insert/remove frames so exposures line up with drawing numbers (ported
//! `TXsheet::incrementCells`, a.k.a. autoexpose).
ChangeSet autoExpose(Scene& scene, hist::Txn& txn, CellRange range);

//! Create a drawing with the next number and expose it (explicitly
//! drawing-creating — the only cell op allowed to add artwork identity).
ChangeSet createBlankDrawing(Scene& scene, hist::Txn& txn, int level, int row);

//! Rename a drawing. Identity is unchanged.
ChangeSet renameDrawing(Scene& scene, hist::Txn& txn, int level,
                        DrawingId drawing, std::string name);

// ---------------------------------------------------------------- levels

ChangeSet insertLevel(Scene& scene, hist::Txn& txn, int index, Level level);
ChangeSet removeLevel(Scene& scene, hist::Txn& txn, int index);
ChangeSet moveLevel(Scene& scene, hist::Txn& txn, int from, int to);

// ----------------------------------------------------------------- helpers

//! Distinct drawings in row order within a range (used by expose/duplicate).
std::vector<DrawingId> distinctDrawings(const Scene& scene, CellRange range,
                                        int level);

}  // namespace koma::anim
