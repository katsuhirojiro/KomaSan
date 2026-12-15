// Koma-San — X-sheet cell coordinates.
//
// SPDX-FileCopyrightText: 2016-2026 DWANGO Co., Ltd. and the OpenToonz
//                          contributors
// SPDX-License-Identifier: BSD-3-Clause
//
// Adapted from OpenToonz
//   https://github.com/opentoonz/opentoonz
//   path:   toonz/sources/include/cellposition.h (57 lines)
//   commit: 9392ed5b81b4af2c389f24a93bf15246f6644e2c
//
// Modifications for Koma-San:
//   - renamed CellPosition -> CellPos, fields frame/layer -> row/level
//   - operators kept minimal; added normalisation, iteration and clamping
//   - no Qt, no Toonz types (upstream file was already Qt-free)
//
// BSD-3-Clause text and disclaimer: LICENSES/OpenToonz-LICENSE.txt
#pragma once

#include <algorithm>
#include <cstdint>

namespace koma::anim {

//! A single cell address: row (frame) and level (column).
struct CellPos {
    int row = 0;
    int level = 0;

    constexpr CellPos() = default;
    constexpr CellPos(int row_, int level_) : row(row_), level(level_) {}

    constexpr bool operator==(const CellPos&) const = default;

    friend constexpr CellPos operator+(const CellPos& a, const CellPos& b) {
        return {a.row + b.row, a.level + b.level};
    }
    friend constexpr CellPos operator*(const CellPos& a, int n) {
        return {a.row * n, a.level * n};
    }

    constexpr bool valid() const { return row >= 0 && level >= 0; }

    //! Clamp into a sheet of `rows` x `levels` cells. Never wraps.
    constexpr CellPos clamped(int rows, int levels) const {
        return {std::clamp(row, 0, rows > 0 ? rows - 1 : 0),
                std::clamp(level, 0, levels > 0 ? levels - 1 : 0)};
    }
};

//! A rectangular cell range, always normalised so from <= to on both axes.
//! OpenToonz's CellRange normalises in the constructor too; selection code
//! relies on it (`TCellSelection::selectCells`).
struct CellRange {
    CellPos from{};
    CellPos to{};

    constexpr CellRange() = default;

    constexpr CellRange(CellPos a, CellPos b)
        : from{std::min(a.row, b.row), std::min(a.level, b.level)},
          to{std::max(a.row, b.row), std::max(a.level, b.level)} {}

    static constexpr CellRange cell(int row, int level) {
        return CellRange{{row, level}, {row, level}};
    }

    //! The canonical empty range. Constructing `{{0,0},{-1,-1}}` would be
    //! normalised back into a one-cell range, so emptiness needs its own
    //! constructor (Koma-San addition; upstream returns an invalid CellPosition
    //! instead).
    static constexpr CellRange none() {
        CellRange r;
        r.from = CellPos{0, 0};
        r.to = CellPos{-1, -1};
        return r;
    }

    static constexpr CellRange rows(int rowBegin, int rowEnd, int level) {
        return CellRange{{rowBegin, level}, {rowEnd, level}};
    }

    constexpr bool empty() const { return rowCount() <= 0 || levelCount() <= 0; }
    constexpr int rowCount() const { return to.row - from.row + 1; }
    constexpr int levelCount() const { return to.level - from.level + 1; }

    constexpr bool contains(int row, int level) const {
        return row >= from.row && row <= to.row && level >= from.level &&
               level <= to.level;
    }

    //! Clip to a sheet of `rows` x `levels`. Returns an empty range when the
    //! intersection is empty (OpenToonz clamps per-operation; we do it once).
    constexpr CellRange clipped(int rows, int levels) const {
        if (rows <= 0 || levels <= 0) return none();
        CellPos a{std::clamp(from.row, 0, rows - 1),
                  std::clamp(from.level, 0, levels - 1)};
        CellPos b{std::clamp(to.row, 0, rows - 1),
                  std::clamp(to.level, 0, levels - 1)};
        return CellRange{a, b};
    }

    //! Grow to include another cell.
    CellRange& include(CellPos pos) {
        from = {std::min(from.row, pos.row), std::min(from.level, pos.level)};
        to = {std::max(to.row, pos.row), std::max(to.level, pos.level)};
        return *this;
    }

    constexpr bool operator==(const CellRange&) const = default;
};

}  // namespace koma::anim
