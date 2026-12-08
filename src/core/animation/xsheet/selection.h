// Koma-San — X-sheet selection and navigation state.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// This is *view state*: it never owns document data and never mutates the
// sheet (ADR-0011). Rectangular range semantics follow OpenToonz's
// TCellSelection, but the type is plain data so it can be tested headlessly.
#pragma once

#include "cell_range.h"

#include <algorithm>

namespace koma::anim {

struct SelectionState {
    CellPos anchor{};             //!< where the selection started
    CellPos active{};             //!< caret / current cell
    bool hasSelection = false;

    bool empty() const { return !hasSelection; }

    CellRange range() const {
        if (!hasSelection) return CellRange::cell(active.row, active.level);
        return CellRange{anchor, active};
    }

    void clear() { hasSelection = false; }

    void begin(CellPos pos) {
        anchor = pos;
        active = pos;
        hasSelection = true;
    }

    void extendTo(CellPos pos) {
        if (!hasSelection) begin(pos);
        else active = pos;
    }

    void select(CellRange range) {
        anchor = range.from;
        active = range.to;
        hasSelection = true;
    }

    //! Move the caret, optionally extending the selection, clamped to a sheet
    //! of `rows` x `levels`. Never wraps.
    void moveBy(int deltaRow, int deltaLevel, int rows, int levels,
                bool extend) {
        const CellPos next = CellPos{active.row + deltaRow,
                                     active.level + deltaLevel}
                                 .clamped(rows, levels);
        if (extend) {
            extendTo(next);
        } else {
            active = next;
            anchor = next;
            hasSelection = true;
        }
    }

    void selectRows(int rowBegin, int rowEnd, int levels) {
        select(CellRange{{rowBegin, 0}, {rowEnd, std::max(0, levels - 1)}});
    }

    void selectLevel(int level, int rows) {
        select(CellRange{{0, level}, {std::max(0, rows - 1), level}});
    }
};

//! Keyboard/touch movement mapping kept in the core so it is testable.
enum class MoveIntent : std::uint8_t {
    Up, Down, Left, Right,
    PageUp, PageDown,
    Home,  //!< first row
    End    //!< last row
};

}  // namespace koma::anim
