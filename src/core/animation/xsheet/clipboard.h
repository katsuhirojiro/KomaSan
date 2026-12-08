// Koma-San — X-sheet clipboard.
//
// SPDX-FileCopyrightText: 2016-2026 DWANGO Co., Ltd. and the OpenToonz
//                          contributors
// SPDX-License-Identifier: BSD-3-Clause
//
// Clipboard rules follow OpenToonz's TCellData / TCellSelection behaviour
// (insert-vs-overwrite, numbers-only paste, per-column type checks); the
// implementation is Koma-San's own value type — no DvMimeData, no Qt.
#pragma once

#include "changes.h"
#include "history.h"
#include "model.h"

#include <cstdint>
#include <vector>

namespace koma::anim {

//! One copied cell: the exposure plus the drawing number it referred to (used
//! by numbers-only paste and for readable diagnostics).
struct ClipCell {
    Exposure exposure = Exposure::blank();
    DrawingNumber number{};
};

struct CellClipboard {
    int rows = 0;
    int levels = 0;
    std::vector<ClipCell> cells;  // row-major: rows * levels

    bool empty() const { return rows == 0 || levels == 0; }

    const ClipCell& at(int row, int level) const {
        static const ClipCell none{};
        if (row < 0 || row >= rows || level < 0 || level >= levels) return none;
        return cells[static_cast<std::size_t>(row) * static_cast<std::size_t>(levels) +
                     static_cast<std::size_t>(level)];
    }
};

enum class PasteMode {
    Insert,      //!< shift existing frames down (OpenToonz pasteCells)
    Overwrite,   //!< replace in place (overWritePasteCells)
    NumbersOnly  //!< match drawings by number in the target level
};

//! Copy a rectangular range. Empty cells are copied as blanks.
CellClipboard copy(const Scene& scene, CellRange range);

//! Paste at (level, row). Returns the affected range and change set.
ChangeSet paste(Scene& scene, hist::Txn& txn, int level, int row,
                const CellClipboard& clipboard, PasteMode mode);

}  // namespace koma::anim
