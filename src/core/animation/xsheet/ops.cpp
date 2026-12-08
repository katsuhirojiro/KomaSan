// Koma-San — X-sheet editing operations.
//
// SPDX-FileCopyrightText: 2016-2026 DWANGO Co., Ltd. and the OpenToonz
//                          contributors
// SPDX-License-Identifier: BSD-3-Clause
//
// Ported algorithms (see docs/architecture/11 and 13 for provenance and the
// fidelity matrix):
//   OpenToonz  https://github.com/opentoonz/opentoonz
//   commit     9392ed5b81b4af2c389f24a93bf15246f6644e2c
//   files      toonz/sources/toonzlib/txsheet.cpp,
//              toonz/sources/toonz/cellselectioncommand.cpp (undo strategies)
//
// Modifications: TXshCell/QVector replaced by koma::anim::Exposure/std::vector;
// TFrameId replaced by DrawingNumber; no TApp/TUndo/stage-object coupling;
// operations are pure functions over a row span and return a ChangeSet.
// Koma-San's own additions are noted per function.
//
// BSD-3-Clause text and disclaimer: LICENSES/OpenToonz-LICENSE.txt
#include "ops.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace koma::anim {
namespace {

using RowSpan = std::vector<Exposure>;

int clampInt(int value, int low, int high) {
    if (high < low) return low;
    return std::clamp(value, low, high);
}


//! Rows available for editing in a level (0 for an invalid level).
int rowsOf(const Scene& scene, int index) {
    const Level* level = scene.levelAt(index);
    return level ? level->rowCount() : 0;
}

RowSpan snapshot(const Level& level, int row, int count) {
    RowSpan cells;
    if (count <= 0) return cells;
    const int begin = clampInt(row, 0, level.rowCount());
    const int end = clampInt(row + count, begin, level.rowCount());
    cells.assign(level.sheet.begin() + begin, level.sheet.begin() + end);
    return cells;
}

//! Grow a level with blanks so `row` is addressable. Recorded as an Insert.
void ensureRow(Scene& scene, hist::Txn& txn, int levelIndex, int row) {
    Level* level = scene.levelAt(levelIndex);
    if (!level || row < 0 || row < level->rowCount()) return;
    const auto oldSize = static_cast<std::uint32_t>(level->sheet.size());
    level->sheet.resize(static_cast<std::size_t>(row) + 1, Exposure::blank());
    txn.noteInsert(static_cast<std::uint16_t>(levelIndex), oldSize,
                   static_cast<std::uint32_t>(row) + 1 - oldSize);
}

//! Replace `before.size()` rows at `row` with `after`, recording undo.
//! Equal-length edits are written in place (Rewrite); resizes use ReplaceSpan.
void commitSpan(Scene& scene, hist::Txn& txn, int levelIndex, int row,
                RowSpan before, RowSpan after) {
    Level* level = scene.levelAt(levelIndex);
    if (!level) return;

    const auto at = static_cast<std::ptrdiff_t>(row);
    if (before.size() == after.size()) {
        std::copy(after.begin(), after.end(), level->sheet.begin() + at);
        txn.noteRewrite(static_cast<std::uint16_t>(levelIndex),
                        static_cast<std::uint32_t>(row), std::move(before));
        return;
    }

    level->sheet.erase(level->sheet.begin() + at,
                       level->sheet.begin() + at +
                           static_cast<std::ptrdiff_t>(before.size()));
    level->sheet.insert(level->sheet.begin() + at, after.begin(), after.end());
    txn.noteReplaceSpan(static_cast<std::uint16_t>(levelIndex),
                        static_cast<std::uint32_t>(row), std::move(before),
                        std::move(after));
}

bool isLocked(const Scene& scene, int levelIndex) {
    const Level* level = scene.levelAt(levelIndex);
    return !level || level->locked;
}

int levelCount(const Scene& scene) { return scene.levelCount(); }

//! Distinct consecutive runs of a span (OpenToonz compares cells by value,
//! which is what makes holds collapse correctly in reframe).
RowSpan distinctRuns(const RowSpan& span) {
    RowSpan runs;
    for (const Exposure& cell : span) {
        if (runs.empty() || !(runs.back() == cell)) runs.push_back(cell);
    }
    return runs;
}

}  // namespace

// ------------------------------------------------------------------ cell ops

ChangeSet setCell(Scene& scene, hist::Txn& txn, int row, int level,
                  Exposure exposure) {
    ChangeSet changes;
    if (row < 0 || level < 0 || level >= levelCount(scene)) return changes;
    Level* lv = scene.levelAt(level);
    if (!lv || lv->locked) return changes;
    if (lv->kind != LevelKind::Drawing) return changes;

    // The exposure must belong to this column.
    if (!exposure.empty()) {
        exposure.level = static_cast<std::uint16_t>(level);
        exposure.levelKind = static_cast<std::uint8_t>(LevelKind::Drawing);
        if (!lv->findDrawing(exposure.drawing)) return changes;
    }

    ensureRow(scene, txn, level, row);
    RowSpan before = snapshot(*lv, row, 1);
    commitSpan(scene, txn, level, row, std::move(before), RowSpan{exposure});
    changes.addCells(static_cast<std::uint16_t>(level), static_cast<std::uint32_t>(row),
                     static_cast<std::uint32_t>(row));
    changes.addLength();
    return changes;
}

ChangeSet insertFrames(Scene& scene, hist::Txn& txn, int row, int level,
                       int count) {
    ChangeSet changes;
    if (count <= 0 || level < 0 || level >= levelCount(scene)) return changes;
    Level* lv = scene.levelAt(level);
    if (!lv || lv->locked) return changes;

    const int at = clampInt(row, 0, lv->rowCount());
    lv->sheet.insert(lv->sheet.begin() + at, static_cast<std::size_t>(count),
                     Exposure::blank());
    txn.noteInsert(static_cast<std::uint16_t>(level),
                   static_cast<std::uint32_t>(at),
                   static_cast<std::uint32_t>(count));
    changes.addInsert(static_cast<std::uint16_t>(level),
                      static_cast<std::uint32_t>(at),
                      static_cast<std::uint32_t>(at + count - 1));
    changes.addLength();
    return changes;
}

ChangeSet removeFrames(Scene& scene, hist::Txn& txn, int row, int level,
                       int count) {
    ChangeSet changes;
    if (count <= 0 || level < 0 || level >= levelCount(scene)) return changes;
    Level* lv = scene.levelAt(level);
    if (!lv || lv->locked) return changes;

    const int rows = lv->rowCount();
    const int at = clampInt(row, 0, rows);
    const int removed = std::min(count, rows - at);
    if (removed <= 0) return changes;

    txn.noteRemove(static_cast<std::uint16_t>(level),
                   static_cast<std::uint32_t>(at),
                   static_cast<std::uint32_t>(removed));
    lv->sheet.erase(lv->sheet.begin() + at,
                    lv->sheet.begin() + at + removed);
    changes.addRemove(static_cast<std::uint16_t>(level),
                      static_cast<std::uint32_t>(at),
                      static_cast<std::uint32_t>(at + removed - 1));
    changes.addLength();
    return changes;
}

ChangeSet clearFrames(Scene& scene, hist::Txn& txn, int row, int level,
                      int count) {
    ChangeSet changes;
    if (count <= 0 || level < 0 || level >= levelCount(scene)) return changes;
    Level* lv = scene.levelAt(level);
    if (!lv || lv->locked) return changes;

    const int rows = lv->rowCount();
    const int at = clampInt(row, 0, rows);
    const int cleared = std::min(count, rows - at);
    if (cleared <= 0) return changes;

    RowSpan before = snapshot(*lv, at, cleared);
    RowSpan after(static_cast<std::size_t>(cleared), Exposure::blank());
    commitSpan(scene, txn, level, at, std::move(before), std::move(after));
    changes.addCells(static_cast<std::uint16_t>(level),
                     static_cast<std::uint32_t>(at),
                     static_cast<std::uint32_t>(at + cleared - 1));
    return changes;
}

// ------------------------------------------------------------ range patterns

ChangeSet reverse(Scene& scene, hist::Txn& txn, CellRange range) {
    ChangeSet changes;
    if (range.empty()) return changes;

    for (int level = range.from.level; level <= range.to.level; ++level) {
        if (isLocked(scene, level)) continue;
        const int rows = rowsOf(scene, level);
        if (rows == 0) continue;
        const int r0 = clampInt(range.from.row, 0, rows - 1);
        const int r1 = clampInt(range.to.row, r0, rows - 1);
        if (r1 <= r0) continue;

        // Ported TXsheet::reverseCells: per column, swap rows in place.
        RowSpan before = snapshot(*scene.levelAt(level), r0, r1 - r0 + 1);
        RowSpan after = before;
        std::reverse(after.begin(), after.end());
        commitSpan(scene, txn, level, r0, std::move(before), std::move(after));
        changes.addCells(static_cast<std::uint16_t>(level),
                         static_cast<std::uint32_t>(r0),
                         static_cast<std::uint32_t>(r1));
    }
    changes.addLength();
    return changes;
}

ChangeSet swing(Scene& scene, hist::Txn& txn, CellRange range) {
    ChangeSet changes;
    if (range.empty()) return changes;

    for (int level = range.from.level; level <= range.to.level; ++level) {
        if (isLocked(scene, level)) continue;
        const int rows = rowsOf(scene, level);
        if (rows == 0) continue;
        const int r0 = clampInt(range.from.row, 0, rows - 1);
        const int r1 = clampInt(range.to.row, r0, rows - 1);
        const int span = r1 - r0 + 1;
        if (span < 2) continue;

        Level* lv = scene.levelAt(level);
        RowSpan before = snapshot(*lv, r0, span);

        // Ported TXsheet::swingCells: append the mirrored block below the
        // selection (A B C D -> A B C D C B A).
        RowSpan after = before;
        for (int k = 0; k < span - 1; ++k)
            after.push_back(before[static_cast<std::size_t>(span - 2 - k)]);

        commitSpan(scene, txn, level, r0, std::move(before), std::move(after));
        changes.addInsert(static_cast<std::uint16_t>(level),
                          static_cast<std::uint32_t>(r1 + 1),
                          static_cast<std::uint32_t>(r1 + span - 1));
        changes.addLength();
    }
    return changes;
}

ChangeSet step(Scene& scene, hist::Txn& txn, CellRange range, int n) {
    ChangeSet changes;
    if (range.empty() || n <= 1) return changes;

    for (int level = range.from.level; level <= range.to.level; ++level) {
        if (isLocked(scene, level)) continue;
        const int rows = rowsOf(scene, level);
        if (rows == 0) continue;
        const int r0 = clampInt(range.from.row, 0, rows - 1);
        const int r1 = clampInt(range.to.row, r0, rows - 1);
        const int span = r1 - r0 + 1;

        Level* lv = scene.levelAt(level);
        RowSpan before = snapshot(*lv, r0, span);
        RowSpan after;
        after.reserve(before.size() + static_cast<std::size_t>(span) * (n - 1));

        // `before` starts at r0, so there are no rows before the selection.
        for (int i = 0; i < span; ++i) {
            const Exposure& cell = before[static_cast<std::size_t>(i)];
            for (int k = 0; k < n; ++k) after.push_back(cell);
        }
        // Tail after the selection shifts down.

        commitSpan(scene, txn, level, r0, std::move(before), std::move(after));
        changes.addInsert(static_cast<std::uint16_t>(level),
                          static_cast<std::uint32_t>(r0),
                          static_cast<std::uint32_t>(r1 + span * (n - 1)));
        changes.addLength();
    }
    return changes;
}

ChangeSet each(Scene& scene, hist::Txn& txn, CellRange range, int n) {
    ChangeSet changes;
    if (range.empty() || n <= 1) return changes;

    for (int level = range.from.level; level <= range.to.level; ++level) {
        if (isLocked(scene, level)) continue;
        const int rows = rowsOf(scene, level);
        if (rows == 0) continue;
        const int r0 = clampInt(range.from.row, 0, rows - 1);
        const int r1 = clampInt(range.to.row, r0, rows - 1);
        const int span = r1 - r0 + 1;
        if (span < n) continue;

        Level* lv = scene.levelAt(level);
        RowSpan before = snapshot(*lv, r0, span);

        // Ported TXsheet::eachCells: keep every n-th row, drop the rest.
        const int newRows = (span % n == 0) ? span / n : span / n + 1;
        RowSpan after;
        after.reserve(static_cast<std::size_t>(newRows));
        for (int i = 0; i < newRows; ++i)
            after.push_back(before[static_cast<std::size_t>(i * n)]);

        commitSpan(scene, txn, level, r0, std::move(before), std::move(after));
        changes.addRemove(static_cast<std::uint16_t>(level),
                          static_cast<std::uint32_t>(r0),
                          static_cast<std::uint32_t>(r1));
        changes.addLength();
    }
    return changes;
}

ChangeSet rollUp(Scene& scene, hist::Txn& txn, CellRange range) {
    ChangeSet changes;
    if (range.empty()) return changes;

    for (int level = range.from.level; level <= range.to.level; ++level) {
        if (isLocked(scene, level)) continue;
        const int rows = rowsOf(scene, level);
        if (rows == 0) continue;
        const int r0 = clampInt(range.from.row, 0, rows - 1);
        const int r1 = clampInt(range.to.row, r0, rows - 1);
        const int span = r1 - r0 + 1;
        if (span < 2) continue;

        Level* lv = scene.levelAt(level);
        RowSpan before = snapshot(*lv, r0, span);

        // Ported TXsheet::rollupCells: first row moves to the bottom.
        RowSpan after;
        after.reserve(before.size());
        after.insert(after.end(), before.begin() + 1, before.end());
        after.push_back(before.front());

        commitSpan(scene, txn, level, r0, std::move(before), std::move(after));
        changes.addCells(static_cast<std::uint16_t>(level),
                         static_cast<std::uint32_t>(r0),
                         static_cast<std::uint32_t>(r1));
    }
    return changes;
}

ChangeSet rollDown(Scene& scene, hist::Txn& txn, CellRange range) {
    ChangeSet changes;
    if (range.empty()) return changes;

    for (int level = range.from.level; level <= range.to.level; ++level) {
        if (isLocked(scene, level)) continue;
        const int rows = rowsOf(scene, level);
        if (rows == 0) continue;
        const int r0 = clampInt(range.from.row, 0, rows - 1);
        const int r1 = clampInt(range.to.row, r0, rows - 1);
        const int span = r1 - r0 + 1;
        if (span < 2) continue;

        Level* lv = scene.levelAt(level);
        RowSpan before = snapshot(*lv, r0, span);

        // Ported TXsheet::rolldownCells: last row moves to the top.
        RowSpan after;
        after.reserve(before.size());
        after.push_back(before.back());
        after.insert(after.end(), before.begin(), before.end() - 1);

        commitSpan(scene, txn, level, r0, std::move(before), std::move(after));
        changes.addCells(static_cast<std::uint16_t>(level),
                         static_cast<std::uint32_t>(r0),
                         static_cast<std::uint32_t>(r1));
    }
    return changes;
}

ChangeSet duplicateTo(Scene& scene, hist::Txn& txn, CellRange range,
                      int upToRow) {
    ChangeSet changes;
    if (range.empty()) return changes;

    for (int level = range.from.level; level <= range.to.level; ++level) {
        if (isLocked(scene, level)) continue;
        const int rows = rowsOf(scene, level);
        if (rows == 0) continue;
        const int r0 = clampInt(range.from.row, 0, rows - 1);
        const int r1 = clampInt(range.to.row, r0, rows - 1);
        const int chunk = r1 - r0 + 1;
        if (upToRow <= r1) continue;

        Level* lv = scene.levelAt(level);
        ensureRow(scene, txn, level, upToRow);
        RowSpan before = snapshot(*lv, r0, upToRow - r0 + 1);
        RowSpan after = before;

        // Ported TXsheet::duplicateCells: repeat the pattern down to upToRow.
        for (int row = r1 + 1; row <= upToRow; ++row) {
            const int source = r0 + ((row - (r1 + 1)) % chunk);
            after[static_cast<std::size_t>(row - r0)] =
                before[static_cast<std::size_t>(source - r0)];
        }

        commitSpan(scene, txn, level, r0, std::move(before), std::move(after));
        changes.addCells(static_cast<std::uint16_t>(level),
                         static_cast<std::uint32_t>(r1 + 1),
                         static_cast<std::uint32_t>(upToRow));
        changes.addLength();
    }
    return changes;
}

ChangeSet increaseStep(Scene& scene, hist::Txn& txn, CellRange range) {
    ChangeSet changes;
    if (range.empty()) return changes;

    for (int level = range.from.level; level <= range.to.level; ++level) {
        if (isLocked(scene, level)) continue;
        const int rows = rowsOf(scene, level);
        if (rows == 0) continue;
        const int r0 = clampInt(range.from.row, 0, rows - 1);
        const int r1 = clampInt(range.to.row, r0, rows - 1);
        const int span = r1 - r0 + 1;
        if (span < 1) continue;

        Level* lv = scene.levelAt(level);
        RowSpan before = snapshot(*lv, r0, span);

        // Ported TXsheet::increaseStepCells: give every non-empty run one more
        // frame, inserted at the start of the run.
        RowSpan after;
        after.reserve(before.size() * 2);
        for (std::size_t i = 0; i < static_cast<std::size_t>(span);) {
            const Exposure& cell = before[i];
            std::size_t j = i + 1;
            while (j < static_cast<std::size_t>(span) && before[j] == cell) ++j;
            const std::size_t run = j - i;
            const std::size_t copies = cell.empty() ? run : run + 1;
            for (std::size_t k = 0; k < copies; ++k) after.push_back(cell);
            i = j;
        }

        if (after.size() == before.size()) continue;
        const auto added = static_cast<std::uint32_t>(after.size() - before.size());
        commitSpan(scene, txn, level, r0, std::move(before), std::move(after));
        changes.addInsert(static_cast<std::uint16_t>(level),
                          static_cast<std::uint32_t>(r0), r0 + added - 1);
        changes.addLength();
    }
    return changes;
}

ChangeSet decreaseStep(Scene& scene, hist::Txn& txn, CellRange range) {
    ChangeSet changes;
    if (range.empty()) return changes;

    for (int level = range.from.level; level <= range.to.level; ++level) {
        if (isLocked(scene, level)) continue;
        const int rows = rowsOf(scene, level);
        if (rows == 0) continue;
        const int r0 = clampInt(range.from.row, 0, rows - 1);
        const int r1 = clampInt(range.to.row, r0, rows - 1);
        const int span = r1 - r0 + 1;
        if (span < 1) continue;

        Level* lv = scene.levelAt(level);
        RowSpan before = snapshot(*lv, r0, span);

        // Ported TXsheet::decreaseStepCells: runs longer than one lose a frame.
        RowSpan after;
        after.reserve(before.size());
        for (std::size_t i = 0; i < static_cast<std::size_t>(span);) {
            const Exposure& cell = before[i];
            std::size_t j = i + 1;
            while (j < static_cast<std::size_t>(span) && before[j] == cell) ++j;
            const std::size_t run = j - i;
            const std::size_t copies = cell.empty() ? run : (run > 1 ? run - 1 : 1);
            for (std::size_t k = 0; k < copies; ++k) after.push_back(cell);
            i = j;
        }

        if (after.size() == before.size()) continue;
        commitSpan(scene, txn, level, r0, std::move(before), std::move(after));
        changes.addRemove(static_cast<std::uint16_t>(level),
                          static_cast<std::uint32_t>(r0),
                          static_cast<std::uint32_t>(r1));
        changes.addLength();
    }
    return changes;
}

ChangeSet moveCells(Scene& scene, hist::Txn& txn, int fromLevel, int fromRow,
                    int rows, int toLevel, int toRow, bool insert) {
    ChangeSet changes;
    if (rows <= 0) return changes;
    if (fromLevel < 0 || toLevel < 0) return changes;
    if (fromLevel >= levelCount(scene) || toLevel >= levelCount(scene)) return changes;
    if (isLocked(scene, fromLevel) || isLocked(scene, toLevel)) return changes;
    if (fromRow < 0 || toRow < 0) return changes;

    const int sourceRows = rowsOf(scene, fromLevel);
    const int begin = clampInt(fromRow, 0, sourceRows);
    const int count = std::min(rows, sourceRows - begin);
    if (count <= 0) return changes;

    Level* source = scene.levelAt(fromLevel);
    RowSpan block = snapshot(*source, begin, count);
    if (std::all_of(block.begin(), block.end(),
                    [](const Exposure& cell) { return cell.empty(); }))
        return changes;  // dragging blanks is a no-op, not an edit

    if (fromLevel == toLevel) {
        // One span replacement covers lift, shift, insert and overwrite, so a
        // single undo primitive reverses the whole drag.
        Level* level = source;
        const int total = level->rowCount();
        const bool insertMove = insert && (toRow < begin || toRow > begin);
        int destination = clampInt(toRow, 0, total);

        RowSpan moved;
        int spanBegin = std::min(begin, destination);
        int spanEnd = std::max(begin + count, destination + count);
        if (insertMove) spanEnd = std::max(begin + count, destination + count);
        spanEnd = std::min(spanEnd, total);

        RowSpan before(level->sheet.begin() + spanBegin,
                       level->sheet.begin() + spanEnd);
        RowSpan region = before;

        if (insertMove) {
            // Lift the block, then re-insert it at the destination.
            region.erase(region.begin() + (begin - spanBegin),
                         region.begin() + (begin - spanBegin) + count);
            int insertAt = destination - spanBegin;
            if (destination > begin) insertAt -= count;
            insertAt = clampInt(insertAt, 0, static_cast<int>(region.size()));
            region.insert(region.begin() + insertAt, block.begin(), block.end());
        } else {
            // Overwrite: the sheet keeps its length; the destination receives
            // the block and the source is blanked except where they overlap.
            const int destOffset = destination - spanBegin;
            for (int i = 0; i < count; ++i) {
                const int target = destOffset + i;
                if (target >= 0 && target < static_cast<int>(region.size()))
                    region[static_cast<std::size_t>(target)] =
                        block[static_cast<std::size_t>(i)];
            }
            const int sourceOffset = begin - spanBegin;
            for (int i = 0; i < count; ++i) {
                const int index = sourceOffset + i;
                if (index < 0 || index >= static_cast<int>(region.size())) continue;
                if (index >= destOffset && index < destOffset + count) continue;
                region[static_cast<std::size_t>(index)] = Exposure::blank();
            }
        }

        if (region == before) return changes;
        commitSpan(scene, txn, fromLevel, spanBegin, std::move(before),
                   std::move(region));
        changes.addCells(static_cast<std::uint16_t>(fromLevel),
                         static_cast<std::uint32_t>(spanBegin),
                         static_cast<std::uint32_t>(spanEnd - 1));
        return changes;
    }

    // Cross-level move: re-point every exposure at the target column, creating
    // one drawing per distinct source drawing (never one per cell).
    Level* target = scene.levelAt(toLevel);
    if (target->kind != LevelKind::Drawing || source->kind != LevelKind::Drawing)
        return changes;

    const int targetRows = target->rowCount();
    const int at = clampInt(toRow, 0, targetRows);

    std::unordered_map<DrawingId, DrawingId> copies;
    std::vector<Drawing> created;
    RowSpan moved;
    moved.reserve(static_cast<std::size_t>(count));
    int nextNumber = target->maxDrawingNumber();
    for (const Exposure& cell : block) {
        if (cell.empty()) {
            moved.push_back(Exposure::blank());
            continue;
        }
        auto found = copies.find(cell.drawing);
        DrawingId id = 0;
        if (found != copies.end()) {
            id = found->second;
        } else {
            Drawing copy;
            copy.id = scene.allocateDrawingId();
            copy.number.value = ++nextNumber;
            const Drawing* original = source->findDrawing(cell.drawing);
            if (original) copy.number.suffix = original->number.suffix;
            id = copy.id;
            copies.emplace(cell.drawing, id);
            created.push_back(std::move(copy));
        }
        moved.push_back(Exposure::ref(static_cast<std::uint16_t>(toLevel), id));
    }

    txn.noteDrawingsAdded(static_cast<std::uint16_t>(toLevel), created);
    for (const Drawing& drawing : created) target->addDrawing(drawing);

    // Target: insert or overwrite.
    const int existing = std::min(count, std::max(0, targetRows - at));
    if (insert) {
        RowSpan before(target->sheet.begin() + at, target->sheet.end());
        RowSpan after = moved;
        after.insert(after.end(), before.begin(), before.end());
        target->sheet.erase(target->sheet.begin() + at, target->sheet.end());
        target->sheet.insert(target->sheet.end(), after.begin(), after.end());
        txn.noteReplaceSpan(static_cast<std::uint16_t>(toLevel),
                            static_cast<std::uint32_t>(at), before, after);
        changes.addInsert(static_cast<std::uint16_t>(toLevel),
                          static_cast<std::uint32_t>(at),
                          static_cast<std::uint32_t>(at + count - 1));
        changes.addLength();
    } else {
        if (existing > 0) {
            RowSpan before(target->sheet.begin() + at,
                           target->sheet.begin() + at + existing);
            RowSpan after(moved.begin(), moved.begin() + existing);
            std::copy(after.begin(), after.end(), target->sheet.begin() + at);
            txn.noteRewrite(static_cast<std::uint16_t>(toLevel),
                            static_cast<std::uint32_t>(at), std::move(before));
            changes.addCells(static_cast<std::uint16_t>(toLevel),
                             static_cast<std::uint32_t>(at),
                             static_cast<std::uint32_t>(at + existing - 1));
        }
        if (count > existing) {
            RowSpan tail(moved.begin() + existing, moved.end());
            target->sheet.insert(target->sheet.end(), tail.begin(), tail.end());
            txn.noteInsert(static_cast<std::uint16_t>(toLevel),
                           static_cast<std::uint32_t>(at + existing),
                           static_cast<std::uint32_t>(tail.size()));
            changes.addInsert(static_cast<std::uint16_t>(toLevel),
                              static_cast<std::uint32_t>(at + existing),
                              static_cast<std::uint32_t>(at + count - 1));
            changes.addLength();
        }
    }

    // Source: cleared in place (recorded after the target writes, so undo
    // restores the source cells before touching the target).
    RowSpan sourceBefore = snapshot(*source, begin, count);
    RowSpan cleared(static_cast<std::size_t>(count), Exposure::blank());
    commitSpan(scene, txn, fromLevel, begin, std::move(sourceBefore),
               std::move(cleared));
    changes.addCells(static_cast<std::uint16_t>(fromLevel),
                     static_cast<std::uint32_t>(begin),
                     static_cast<std::uint32_t>(begin + count - 1));
    return changes;
}

// --------------------------------------------------------------- hold edits

ChangeSet extendHold(Scene& scene, hist::Txn& txn, int level, int rowBegin,
                     int rowOldEnd, int rowNewEnd) {
    ChangeSet changes;
    if (level < 0 || level >= levelCount(scene)) return changes;
    Level* lv = scene.levelAt(level);
    if (!lv || lv->locked) return changes;

    const int rows = lv->rowCount();
    const int begin = clampInt(rowBegin, 0, rows);
    const int oldEnd = clampInt(rowOldEnd, begin, rows);
    // Growing is allowed past the current end (the sheet extends); shrinking is
    // bounded by the existing rows.
    const int newEnd = rowNewEnd < begin ? begin : rowNewEnd;
    if (oldEnd == newEnd) return changes;

    if (newEnd > oldEnd) {
        // Repeat the last drawing of the hold into the new frames.
        Exposure last = Exposure::blank();
        for (int row = oldEnd - 1; row >= begin; --row) {
            if (!lv->sheet[static_cast<std::size_t>(row)].empty()) {
                last = lv->sheet[static_cast<std::size_t>(row)];
                break;
            }
        }
        if (last.empty()) return changes;

        RowSpan before;  // pure insertion at oldEnd: nothing is replaced
        RowSpan after(static_cast<std::size_t>(newEnd - oldEnd), last);

        commitSpan(scene, txn, level, oldEnd, std::move(before),
                   std::move(after));
        changes.addInsert(static_cast<std::uint16_t>(level),
                          static_cast<std::uint32_t>(oldEnd),
                          static_cast<std::uint32_t>(newEnd - 1));
        changes.addLength();
        return changes;
    }

    return removeFrames(scene, txn, newEnd, level, oldEnd - newEnd);
}

// -------------------------------------------------------------- timing ops

ChangeSet reframe(Scene& scene, hist::Txn& txn, CellRange range, int step,
                  int blankStep) {
    ChangeSet changes;
    if (range.empty() || step < 1) return changes;

    for (int level = range.from.level; level <= range.to.level; ++level) {
        if (isLocked(scene, level)) continue;
        const int rows = rowsOf(scene, level);
        if (rows == 0) continue;
        const int r0 = clampInt(range.from.row, 0, rows - 1);
        const int r1 = clampInt(range.to.row, r0, rows - 1);
        const int span = r1 - r0 + 1;

        Level* lv = scene.levelAt(level);
        RowSpan before = snapshot(*lv, r0, span);

        // Ported TXsheet::reframeCells: collapse repeated cells first, drop
        // blanks from the order when blankStep >= 0, then re-expose.
        RowSpan cells = distinctRuns(before);
        if (blankStep >= 0)
            cells.erase(std::remove_if(cells.begin(), cells.end(),
                                       [](const Exposure& e) { return e.empty(); }),
                        cells.end());
        if (cells.empty()) continue;

        int nrows = static_cast<int>(cells.size()) * step;
        if (blankStep > 0) nrows += static_cast<int>(cells.size()) * blankStep * step;

        RowSpan after;
        after.reserve(static_cast<std::size_t>(std::max(0, nrows)));
        for (const Exposure& cell : cells) {
            for (int k = 0; k < step; ++k) after.push_back(cell);
            for (int k = 0; k < (blankStep > 0 ? blankStep * step : 0); ++k)
                after.push_back(Exposure::blank());
        }

        commitSpan(scene, txn, level, r0, std::move(before), std::move(after));
        if (nrows > span)
            changes.addInsert(static_cast<std::uint16_t>(level),
                              static_cast<std::uint32_t>(r1 + 1),
                              static_cast<std::uint32_t>(r0 + nrows - 1));
        else
            changes.addRemove(static_cast<std::uint16_t>(level),
                              static_cast<std::uint32_t>(r0),
                              static_cast<std::uint32_t>(r1));
        changes.addLength();
    }
    return changes;
}

ChangeSet timeStretch(Scene& scene, hist::Txn& txn, CellRange range,
                      int newRowCount) {
    ChangeSet changes;
    if (range.empty() || newRowCount < 1) return changes;

    for (int level = range.from.level; level <= range.to.level; ++level) {
        if (isLocked(scene, level)) continue;
        const int rows = rowsOf(scene, level);
        if (rows == 0) continue;
        const int r0 = clampInt(range.from.row, 0, rows - 1);
        const int r1 = clampInt(range.to.row, r0, rows - 1);
        const int span = r1 - r0 + 1;
        const int oldRows = span;
        if (newRowCount == oldRows) continue;

        Level* lv = scene.levelAt(level);
        RowSpan before = snapshot(*lv, r0, span);
        const RowSpan& source = before;

        // Ported TXsheet::timeStretch: nearest-frame resampling with rounding.
        RowSpan stretched(static_cast<std::size_t>(newRowCount));
        if (newRowCount > oldRows) {
            for (int i = newRowCount - 1; i >= 0; --i) {
                const int j = static_cast<int>(
                    std::lround(static_cast<double>(i) * oldRows / newRowCount));
                stretched[static_cast<std::size_t>(i)] =
                    source[static_cast<std::size_t>(std::clamp(j, 0, oldRows - 1))];
            }
        } else {
            for (int i = 0; i < newRowCount; ++i) {
                const int j = static_cast<int>(
                    std::lround(static_cast<double>(i) * oldRows / newRowCount));
                stretched[static_cast<std::size_t>(i)] =
                    source[static_cast<std::size_t>(std::clamp(j, 0, oldRows - 1))];
            }
        }

        RowSpan after = stretched;

        commitSpan(scene, txn, level, r0, std::move(before), std::move(after));
        if (newRowCount > oldRows)
            changes.addInsert(static_cast<std::uint16_t>(level),
                              static_cast<std::uint32_t>(r0),
                              static_cast<std::uint32_t>(r0 + newRowCount - 1));
        else
            changes.addRemove(static_cast<std::uint16_t>(level),
                              static_cast<std::uint32_t>(r0),
                              static_cast<std::uint32_t>(r1));
        changes.addLength();
    }
    return changes;
}

ChangeSet resetStep(Scene& scene, hist::Txn& txn, CellRange range) {
    ChangeSet changes;
    if (range.empty()) return changes;

    for (int level = range.from.level; level <= range.to.level; ++level) {
        if (isLocked(scene, level)) continue;
        const int rows = rowsOf(scene, level);
        if (rows == 0) continue;
        const int r0 = clampInt(range.from.row, 0, rows - 1);
        const int r1 = clampInt(range.to.row, r0, rows - 1);
        const int span = r1 - r0 + 1;

        Level* lv = scene.levelAt(level);
        RowSpan before = snapshot(*lv, r0, span);
        // Ported TXsheet::resetStepCells: collapse each run to one frame.
        RowSpan runs = distinctRuns(RowSpan(before.begin(), before.begin() + span));
        if (static_cast<int>(runs.size()) == span) continue;
        RowSpan after = runs;

        commitSpan(scene, txn, level, r0, std::move(before), std::move(after));
        changes.addRemove(static_cast<std::uint16_t>(level),
                          static_cast<std::uint32_t>(r0),
                          static_cast<std::uint32_t>(r1));
        changes.addLength();
    }
    return changes;
}

// -------------------------------------------------------------- drawings etc.

ChangeSet exposeDrawings(Scene& scene, hist::Txn& txn, int level, int row,
                         std::span<const DrawingId> drawings,
                         ExposeParams params) {
    ChangeSet changes;
    if (level < 0 || level >= levelCount(scene)) return changes;
    Level* lv = scene.levelAt(level);
    if (!lv || lv->locked || drawings.empty()) return changes;

    const int step = std::max(1, params.step);
    const int increment = std::max(1, params.increment);

    std::vector<DrawingId> chosen;
    for (std::size_t i = 0; i < drawings.size(); i += static_cast<std::size_t>(increment)) {
        if (params.count >= 0 && static_cast<int>(chosen.size()) >= params.count)
            break;
        if (lv->findDrawing(drawings[i])) chosen.push_back(drawings[i]);
    }
    if (chosen.empty()) return changes;

    const int total = static_cast<int>(chosen.size()) * step;
    const int at = std::max(0, row);
    ensureRow(scene, txn, level, at + total - 1);

    RowSpan before = snapshot(*lv, at, total);
    RowSpan after(static_cast<std::size_t>(total), Exposure::blank());
    for (std::size_t i = 0; i < chosen.size(); ++i) {
        for (int k = 0; k < step; ++k)
            after[i * static_cast<std::size_t>(step) + static_cast<std::size_t>(k)] =
                Exposure::ref(static_cast<std::uint16_t>(level), chosen[i]);
    }

    commitSpan(scene, txn, level, at, std::move(before), std::move(after));
    changes.addCells(static_cast<std::uint16_t>(level),
                     static_cast<std::uint32_t>(at),
                     static_cast<std::uint32_t>(at + total - 1));
    changes.addLength();
    return changes;
}

ChangeSet autoExpose(Scene& scene, hist::Txn& txn, CellRange range) {
    ChangeSet changes;
    if (range.empty()) return changes;

    for (int level = range.from.level; level <= range.to.level; ++level) {
        if (isLocked(scene, level)) continue;
        const int rows = rowsOf(scene, level);
        if (rows < 2) continue;
        const int r0 = clampInt(range.from.row, 0, rows - 1);
        const int r1 = clampInt(range.to.row, r0, rows - 1);
        const int span = r1 - r0 + 1;
        if (span < 2) continue;

        Level* lv = scene.levelAt(level);
        RowSpan before = snapshot(*lv, r0, span);

        auto numberAt = [&](int row) -> int {
            const Exposure& cell = before[static_cast<std::size_t>(row - r0)];
            if (cell.empty()) return -1;
            const Drawing* drawing = lv->findDrawing(cell.drawing);
            return drawing ? drawing->number.value : -1;
        };

        // Ported TXsheet::incrementCells precondition: drawing numbers must be
        // non-decreasing down the selection. Otherwise the operation is a no-op
        // (upstream returns false and the command aborts).
        bool ordered = true;
        for (int row = r0; row < r1; ++row) {
            if (before[static_cast<std::size_t>(row - r0)].empty() ||
                before[static_cast<std::size_t>(row + 1 - r0)].empty())
                continue;
            const int a = numberAt(row);
            const int b = numberAt(row + 1);
            if (a < 0 || b < 0 || b < a) {
                ordered = false;
                break;
            }
        }
        if (!ordered) continue;

        // Rebuilt form of the same alignment rule: a run of drawing N lasts
        // until drawing M starts, i.e. (M - N) frames. (Upstream performs the
        // equivalent insert/remove in place; the resulting sheet is the same
        // for ordered columns — see docs 13, "autoexpose" — Q.)
        RowSpan after;
        after.reserve(before.size() * 2);
        for (int row = r0; row <= r1;) {
            const Exposure& cell = before[static_cast<std::size_t>(row - r0)];
            if (cell.empty()) {
                after.push_back(cell);
                ++row;
                continue;
            }
            int runEnd = row;
            while (runEnd + 1 <= r1 &&
                   before[static_cast<std::size_t>(runEnd + 1 - r0)] == cell)
                ++runEnd;
            const int runLength = runEnd - row + 1;
            int wanted = runLength;
            if (runEnd + 1 <= r1) {
                const int number = numberAt(row);
                const int next = numberAt(runEnd + 1);
                if (number >= 0 && next > number) wanted = next - number;
            }
            if (wanted < 1) wanted = runLength;
            for (int k = 0; k < wanted; ++k) after.push_back(cell);
            row = runEnd + 1;
        }

        if (after == before) continue;
        commitSpan(scene, txn, level, r0, std::move(before), std::move(after));
        changes.addCells(static_cast<std::uint16_t>(level),
                         static_cast<std::uint32_t>(r0),
                         static_cast<std::uint32_t>(r1));
        changes.addLength();
    }
    return changes;
}

ChangeSet createBlankDrawing(Scene& scene, hist::Txn& txn, int level, int row) {
    ChangeSet changes;
    if (level < 0 || level >= levelCount(scene)) return changes;
    Level* lv = scene.levelAt(level);
    if (!lv || lv->locked) return changes;

    Drawing drawing;
    drawing.id = scene.allocateDrawingId();
    drawing.number.value = lv->maxDrawingNumber() + 1;

    txn.noteDrawingsAdded(static_cast<std::uint16_t>(level), {drawing});
    lv->addDrawing(drawing);

    ChangeSet cellChanges =
        setCell(scene, txn, row, level,
                Exposure::ref(static_cast<std::uint16_t>(level), drawing.id));
    return cellChanges;
}

ChangeSet renameDrawing(Scene& scene, hist::Txn& txn, int level,
                        DrawingId drawing, std::string name) {
    ChangeSet changes;
    Level* lv = scene.levelAt(level);
    if (!lv || lv->locked) return changes;
    if (!lv->findDrawing(drawing)) return changes;
    const std::string before = lv->drawingName(drawing);
    if (before == name) return changes;
    txn.noteDrawingRenamed(static_cast<std::uint16_t>(level), drawing, before, name);
    lv->setDrawingName(drawing, std::move(name));
    changes.addMetadata(static_cast<std::uint16_t>(level));
    return changes;
}

ChangeSet insertLevel(Scene& scene, hist::Txn& txn, int index, Level level) {
    ChangeSet changes;
    const int at = clampInt(index, 0, levelCount(scene));
    Level copy = level;
    if (copy.id == 0) copy.id = scene.allocateLevelId();
    if (copy.kind != LevelKind::Drawing) return changes;  // v1 restriction
    txn.noteLevelInserted(static_cast<std::uint16_t>(at), copy);
    scene.addLevel(std::move(copy), at);
    changes.addLevels();
    changes.addLength();
    return changes;
}

ChangeSet removeLevel(Scene& scene, hist::Txn& txn, int index) {
    ChangeSet changes;
    const Level* level = scene.levelAt(index);
    if (!level) return changes;
    txn.noteLevelRemoved(static_cast<std::uint16_t>(index), *level);
    scene.removeLevel(index);
    changes.addLevels();
    changes.addLength();
    return changes;
}

ChangeSet moveLevel(Scene& scene, hist::Txn& txn, int from, int to) {
    ChangeSet changes;
    if (from < 0 || from >= levelCount(scene) || to < 0 || to >= levelCount(scene) ||
        from == to)
        return changes;
    txn.noteLevelMoved(static_cast<std::uint16_t>(from),
                       static_cast<std::uint16_t>(to));
    scene.moveLevel(from, to);
    changes.addLevels();
    return changes;
}

std::vector<DrawingId> distinctDrawings(const Scene& scene, CellRange range,
                                        int level) {
    std::vector<DrawingId> result;
    const Level* lv = scene.levelAt(level);
    if (!lv || range.empty()) return result;
    const int r0 = clampInt(range.from.row, 0, std::max(0, lv->rowCount() - 1));
    const int r1 = clampInt(range.to.row, r0, std::max(0, lv->rowCount() - 1));
    for (int row = r0; row <= r1; ++row) {
        const Exposure& cell = lv->cell(row);
        if (cell.empty()) continue;
        if (std::find(result.begin(), result.end(), cell.drawing) == result.end())
            result.push_back(cell.drawing);
    }
    return result;
}

}  // namespace koma::anim
