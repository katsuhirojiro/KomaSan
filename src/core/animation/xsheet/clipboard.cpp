// Koma-San — X-sheet clipboard implementation.
//
// SPDX-FileCopyrightText: 2016-2026 DWANGO Co., Ltd. and the OpenToonz
//                          contributors
// SPDX-License-Identifier: BSD-3-Clause
//
// Adapted from OpenToonz
//   toonz/sources/toonz/celldata.cpp (TCellData::setCells / getCells /
//   getNumbers, commit 9392ed5b)
// Modifications: Qt mime data replaced by a plain value type; level pointers
// replaced by per-level drawing ids; paste into a different column creates
// drawings in the target level (documented divergence — OpenToonz cells carry
// their own level).
#include "clipboard.h"
#include "ops.h"

#include <algorithm>
#include <unordered_map>

namespace koma::anim {
namespace {

int clampInt(int value, int low, int high) {
    if (high < low) return low;
    return std::clamp(value, low, high);
}

}  // namespace

CellClipboard copy(const Scene& scene, CellRange range) {
    CellClipboard clipboard;
    if (range.empty()) return clipboard;

    const int levels = scene.levelCount();
    if (levels == 0) return clipboard;

    const int l0 = clampInt(range.from.level, 0, levels - 1);
    const int l1 = clampInt(range.to.level, l0, levels - 1);
    const int r0 = std::max(0, range.from.row);
    const int r1 = std::max(r0, range.to.row);

    clipboard.rows = r1 - r0 + 1;
    clipboard.levels = l1 - l0 + 1;
    clipboard.cells.resize(static_cast<std::size_t>(clipboard.rows) *
                           static_cast<std::size_t>(clipboard.levels));

    for (int row = 0; row < clipboard.rows; ++row) {
        for (int level = 0; level < clipboard.levels; ++level) {
            const Level* lv = scene.levelAt(l0 + level);
            ClipCell& target = clipboard.cells[static_cast<std::size_t>(row) *
                                                   static_cast<std::size_t>(clipboard.levels) +
                                               static_cast<std::size_t>(level)];
            if (!lv) continue;
            const Exposure& cell = lv->cell(r0 + row);
            target.exposure = cell;
            if (!cell.empty()) {
                if (const Drawing* drawing = lv->findDrawing(cell.drawing))
                    target.number = drawing->number;
            }
        }
    }
    return clipboard;
}

ChangeSet paste(Scene& scene, hist::Txn& txn, int level, int row,
                const CellClipboard& clipboard, PasteMode mode) {
    ChangeSet changes;
    if (clipboard.empty()) return changes;
    if (level < 0 || level >= scene.levelCount()) return changes;

    Level* target = scene.levelAt(level);
    if (!target || target->locked || target->kind != LevelKind::Drawing)
        return changes;

    const int at = std::max(0, row);

    // Map source drawings into the target level. Same-level pastes keep
    // identity; cross-level pastes create copies (explicit, undoable).
    std::vector<Drawing> created;
    //! Source drawing -> created drawing in the target level, so a drawing that
    //! appears on several rows stays ONE drawing after a cross-level paste.
    std::unordered_map<DrawingId, DrawingId> copies;

    // (row, level) -> target DrawingId (0 = blank)
    std::vector<DrawingId> mapped(static_cast<std::size_t>(clipboard.rows) *
                                      static_cast<std::size_t>(clipboard.levels),
                                  0);

    int nextNumber = target->maxDrawingNumber();
    for (int r = 0; r < clipboard.rows; ++r) {
        for (int l = 0; l < clipboard.levels; ++l) {
            const ClipCell& cell = clipboard.at(r, l);
            if (cell.exposure.empty()) continue;

            const int sourceLevel = cell.exposure.level;
            if (mode == PasteMode::NumbersOnly) {
                const Drawing* match = target->findDrawingByNumber(cell.number);
                if (match)
                    mapped[static_cast<std::size_t>(r) * static_cast<std::size_t>(clipboard.levels) +
                           static_cast<std::size_t>(l)] = match->id;
                continue;
            }

            if (sourceLevel == level) {
                mapped[static_cast<std::size_t>(r) * static_cast<std::size_t>(clipboard.levels) +
                       static_cast<std::size_t>(l)] = cell.exposure.drawing;
                continue;
            }

            // Cross-level paste: create ONE drawing in the target level per
            // distinct source drawing (open question in docs 13 §5).
            auto found = copies.find(cell.exposure.drawing);
            DrawingId id = 0;
            if (found != copies.end()) {
                id = found->second;
            } else {
                Drawing drawing;
                drawing.id = scene.allocateDrawingId();
                drawing.number.value = ++nextNumber;
                id = drawing.id;
                copies.emplace(cell.exposure.drawing, id);
                created.push_back(std::move(drawing));
            }
            mapped[static_cast<std::size_t>(r) * static_cast<std::size_t>(clipboard.levels) +
                   static_cast<std::size_t>(l)] = id;
        }
    }

    if (!created.empty())
        txn.noteDrawingsAdded(static_cast<std::uint16_t>(level), created);
    for (const Drawing& drawing : created) target->addDrawing(drawing);

    // Build the pasted block for this column.
    std::vector<Exposure> block(static_cast<std::size_t>(clipboard.rows),
                                Exposure::blank());
    for (int r = 0; r < clipboard.rows; ++r) {
        const DrawingId id =
            mapped[static_cast<std::size_t>(r) * static_cast<std::size_t>(clipboard.levels)];
        if (id != 0)
            block[static_cast<std::size_t>(r)] =
                Exposure::ref(static_cast<std::uint16_t>(level), id);
    }

    const int rows = target->rowCount();
    if (mode == PasteMode::Insert) {
        // Shift the tail down, then write the block.
        const int shifted = clampInt(at, 0, rows);
        std::vector<Exposure> before(target->sheet.begin() + shifted,
                                     target->sheet.end());
        std::vector<Exposure> after = block;
        after.insert(after.end(), before.begin(), before.end());
        target->sheet.erase(target->sheet.begin() + shifted, target->sheet.end());
        target->sheet.insert(target->sheet.end(), after.begin(), after.end());
        txn.noteReplaceSpan(static_cast<std::uint16_t>(level),
                            static_cast<std::uint32_t>(shifted), std::move(before),
                            std::move(after));
        changes.addInsert(static_cast<std::uint16_t>(level),
                          static_cast<std::uint32_t>(shifted),
                          static_cast<std::uint32_t>(shifted + clipboard.rows - 1));
        changes.addLength();
        return changes;
    }

    // Overwrite / NumbersOnly: replace in place, growing the column if needed.
    // A paste past the end pads the column with blanks first, so the recorded
    // undo primitive always refers to rows that exist (ASan found this: the
    // append used an index beyond the sheet).
    if (at > rows) {
        const int pad = at - rows;
        target->sheet.insert(target->sheet.end(), static_cast<std::size_t>(pad),
                             Exposure::blank());
        txn.noteInsert(static_cast<std::uint16_t>(level),
                       static_cast<std::uint32_t>(rows),
                       static_cast<std::uint32_t>(pad));
        changes.addInsert(static_cast<std::uint16_t>(level),
                          static_cast<std::uint32_t>(rows),
                          static_cast<std::uint32_t>(at - 1));
        changes.addLength();
    }
    const int paddedRows = target->rowCount();
    const int existing = std::min(clipboard.rows, std::max(0, paddedRows - at));
    if (existing > 0) {
        std::vector<Exposure> before(target->sheet.begin() + at,
                                     target->sheet.begin() + at + existing);
        std::vector<Exposure> after(block.begin(), block.begin() + existing);
        std::copy(after.begin(), after.end(), target->sheet.begin() + at);
        txn.noteRewrite(static_cast<std::uint16_t>(level),
                        static_cast<std::uint32_t>(at), std::move(before));
        changes.addCells(static_cast<std::uint16_t>(level),
                         static_cast<std::uint32_t>(at),
                         static_cast<std::uint32_t>(at + existing - 1));
    }
    if (clipboard.rows > existing) {
        const std::vector<Exposure> tail(block.begin() + existing, block.end());
        target->sheet.insert(target->sheet.end(), tail.begin(), tail.end());
        txn.noteInsert(static_cast<std::uint16_t>(level),
                       static_cast<std::uint32_t>(at + existing),
                       static_cast<std::uint32_t>(tail.size()));
        changes.addInsert(static_cast<std::uint16_t>(level),
                          static_cast<std::uint32_t>(at + existing),
                          static_cast<std::uint32_t>(at + clipboard.rows - 1));
        changes.addLength();
    }
    return changes;
}

}  // namespace koma::anim
