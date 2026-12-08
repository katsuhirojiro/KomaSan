// Koma-San — X-sheet view model implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "view.h"

#include <algorithm>
#include <limits>

namespace koma::anim {
namespace {

int clampInt(int value, int low, int high) {
    if (high < low) return low;
    return std::clamp(value, low, high);
}

//! Start and length of the run of identical exposures containing `row`.
void runBounds(const Level& level, int row, int& start, int& length) {
    const Exposure& cell = level.cell(row);
    start = row;
    if (cell.empty()) {
        length = 1;
        return;
    }
    while (start > 0 && level.cell(start - 1) == cell) --start;
    int end = row;
    while (end + 1 < level.rowCount() && level.cell(end + 1) == cell) ++end;
    length = end - start + 1;
}

int onionDistanceFor(int row, int playhead, int before, int after) {
    if (row == playhead) return 0;
    const int delta = row - playhead;
    if (delta < 0 && -delta <= before) return delta;
    if (delta > 0 && delta <= after) return delta;
    return 0;
}

}  // namespace

CellView cellView(const Scene& scene, int row, int level, int playhead) {
    CellView view;
    if (row < 0 || level < 0) return view;
    const Level* lv = scene.levelAt(level);
    if (!lv || row >= lv->rowCount()) return view;

    view.row = row;
    view.level = level;
    view.onPlayhead = row == playhead;

    const Exposure& cell = lv->cell(row);
    if (cell.empty()) return view;

    view.drawing = cell.drawing;
    view.levelRef = cell.level;
    const Drawing* drawing = lv->findDrawing(cell.drawing);
    if (!drawing) {
        view.visual = CellVisual::Missing;
        return view;
    }

    view.number = drawing->number.str();
    int start = row;
    int length = 1;
    runBounds(*lv, row, start, length);
    view.runStart = start;
    view.runLength = length;
    view.visual = (start == row) ? CellVisual::Drawing : CellVisual::Hold;
    return view;
}

std::vector<CellView> visibleCells(const Scene& scene, const ViewGeometry& geometry,
                                   int playhead, int onionBefore, int onionAfter) {
    std::vector<CellView> cells;
    const int rows = std::min(geometry.rowCount, std::max(0, scene.rowCount()));
    const int levels = std::min(geometry.levelCount, scene.levelCount());
    if (rows <= 0 || levels <= 0) return cells;

    cells.reserve(static_cast<std::size_t>(rows) * static_cast<std::size_t>(levels));
    for (int rowOffset = 0; rowOffset < rows; ++rowOffset) {
        const int row = geometry.firstRow + rowOffset;
        for (int levelOffset = 0; levelOffset < levels; ++levelOffset) {
            const int level = geometry.firstLevel + levelOffset;
            CellView view = cellView(scene, row, level, playhead);
            if (onionBefore > 0 || onionAfter > 0)
                view.onionDistance = onionDistanceFor(row, playhead, onionBefore,
                                                      onionAfter);
            cells.push_back(std::move(view));
        }
    }
    return cells;
}

std::vector<RowView> visibleRows(const Scene& scene, const ViewGeometry& geometry,
                                 int playhead, int onionBefore, int onionAfter) {
    std::vector<RowView> rows;
    const int count = std::min(geometry.rowCount, std::max(0, scene.rowCount()));
    if (count <= 0) return rows;

    rows.reserve(static_cast<std::size_t>(count));
    for (int offset = 0; offset < count; ++offset) {
        const int row = geometry.firstRow + offset;
        RowView view;
        view.row = row;
        view.displayedNumber = row + 1;
        view.onPlayhead = row == playhead;
        if (onionBefore > 0 || onionAfter > 0)
            view.onionDistance = onionDistanceFor(row, playhead, onionBefore, onionAfter);
        for (int level = 0; level < scene.levelCount() && !view.hasDrawing; ++level) {
            const Level* lv = scene.levelAt(level);
            if (lv && row < lv->rowCount() && !lv->cell(row).empty())
                view.hasDrawing = true;
        }
        rows.push_back(view);
    }
    return rows;
}

bool hitTest(const Scene& scene, const ViewGeometry& geometry, int x, int y,
             int& row, int& level) {
    if (geometry.rowHeight <= 0 || geometry.levelWidth <= 0) return false;
    if (x < geometry.headerWidth) return false;
    if (y < 0) return false;

    const int levelOffset = (x - geometry.headerWidth) / geometry.levelWidth;
    const int rowOffset = y / geometry.rowHeight;
    level = geometry.firstLevel + levelOffset;
    row = geometry.firstRow + rowOffset;
    if (levelOffset >= geometry.levelCount || rowOffset >= geometry.rowCount)
        return false;
    if (level >= scene.levelCount() || row >= scene.rowCount()) return false;
    return true;
}

Rect cellRect(const ViewGeometry& geometry, int row, int level) {
    Rect rect;
    rect.width = geometry.levelWidth;
    rect.height = geometry.rowHeight;
    rect.x = geometry.headerWidth + (level - geometry.firstLevel) * geometry.levelWidth;
    rect.y = (row - geometry.firstRow) * geometry.rowHeight;
    return rect;
}

Rect rowRect(const ViewGeometry& geometry, int row) {
    Rect rect;
    rect.x = 0;
    rect.y = (row - geometry.firstRow) * geometry.rowHeight;
    rect.width = geometry.headerWidth;
    rect.height = geometry.rowHeight;
    return rect;
}

RowSpanView changedRows(const ChangeSet& changes, int firstVisibleRow,
                        int visibleRowCount) {
    RowSpanView span;
    span.firstRow = std::numeric_limits<int>::max();
    span.lastRow = -1;

    const int visibleLast = firstVisibleRow + std::max(0, visibleRowCount) - 1;
    changes.forEach([&](Change change) {
        switch (change.kind) {
        case Change::Kind::LevelsChanged:
        case Change::Kind::LengthChanged:
            span.needsFullReload = true;
            return;
        case Change::Kind::Metadata:
            span.needsFullReload = true;
            return;
        case Change::Kind::CellsChanged:
        case Change::Kind::RowsInserted:
        case Change::Kind::RowsRemoved: {
            // Rows inserted/removed shift every row below them: geometry moved.
            if (change.kind != Change::Kind::CellsChanged) span.needsFullReload = true;
            const int begin = static_cast<int>(change.rowBegin);
            const int end = static_cast<int>(change.rowEnd);
            // Intersect with the viewport.
            const int clippedBegin = std::max(begin, firstVisibleRow);
            const int clippedEnd = std::min(end, visibleLast);
            if (clippedBegin > clippedEnd) return;
            span.firstRow = std::min(span.firstRow, clippedBegin);
            span.lastRow = std::max(span.lastRow, clippedEnd);
            return;
        }
        }
    });

    if (span.lastRow < span.firstRow) span.firstRow = 0;
    return span;
}

int contentHeight(const Scene& scene, const ViewGeometry& geometry) {
    return std::max(0, scene.rowCount()) * std::max(0, geometry.rowHeight);
}

std::vector<int> onionDistances(const Scene& scene, const ViewGeometry& geometry,
                                int playhead, int onionBefore, int onionAfter) {
    std::vector<int> distances;
    const int count = std::min(geometry.rowCount, std::max(0, scene.rowCount()));
    if (count <= 0) return distances;
    distances.reserve(static_cast<std::size_t>(count));
    for (int offset = 0; offset < count; ++offset)
        distances.push_back(
            onionDistanceFor(geometry.firstRow + offset, playhead, onionBefore,
                             onionAfter));
    return distances;
}

}  // namespace koma::anim
