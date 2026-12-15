// Koma-San — X-sheet view model (presentation-independent).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// What the QML layer is allowed to know (ADR-0011, docs 17). These are pure
// queries and plain value types: no Qt, no widgets, no retained state, so the
// presentation layer can be virtualised and still be tested headlessly.
//
// The contract the QML layer must obey:
//   1. ask for a *window* of cells (`visibleCells`), never the whole sheet;
//   2. rebuild nothing — map each `ChangeSet` through `changedRows` and update
//      only the rows it names;
//   3. never mutate the document: edits return through `SheetEngine::edit`.
#pragma once

#include "changes.h"
#include "model.h"
#include "onion_skin.h"

#include <cstdint>
#include <vector>

namespace koma::anim {

//! How a cell should be drawn. The distinction between a drawing's first frame
//! and the rest of its hold is *presentation*, not document data.
enum class CellVisual : std::uint8_t {
    Blank,       //!< no exposure
    Drawing,     //!< first frame of a drawing's exposure
    Hold,        //!< continuation of the same drawing (a hold)
    Missing      //!< exposure points at a drawing absent from the registry
};

struct CellView {
    int row = 0;
    int level = 0;
    CellVisual visual = CellVisual::Blank;
    DrawingId drawing = 0;
    std::uint16_t levelRef = 0;
    //! Row where this exposure begins (== row for a drawing's first frame).
    int runStart = 0;
    //! Run length in rows (1 for a single-frame exposure).
    int runLength = 1;
    //! Drawing number as text, e.g. "12" or "12a"; empty for blanks.
    std::string number;
    bool onPlayhead = false;
    int onionDistance = 0;  //!< <0 previous ghost, >0 following ghost, 0 none
};

//! One row header.
struct RowView {
    int row = 0;              //!< 0-based document row
    int displayedNumber = 1;  //!< 1-based number shown to the artist
    bool onPlayhead = false;
    int onionDistance = 0;
    bool hasDrawing = false;  //!< any level exposes something on this row
};

//! Geometry the view reports to the core; the core never guesses UI sizes.
struct ViewGeometry {
    int rowHeight = 24;    //!< device-independent pixels
    int levelWidth = 88;
    int headerWidth = 56;
    int rowCount = 0;      //!< document rows visible in the viewport
    int levelCount = 0;
    int firstRow = 0;      //!< top row in the viewport (scroll position)
    int firstLevel = 0;    //!< leftmost level
};

//! Virtualised window of cells. `rowCount * levelCount` entries at most; the
//! caller decides the window size, the core never enumerates the whole sheet.
std::vector<CellView> visibleCells(const Scene& scene, const ViewGeometry& geometry,
                                   int playhead, int onionBefore = 0,
                                   int onionAfter = 0);

//! Row headers for the same window.
std::vector<RowView> visibleRows(const Scene& scene, const ViewGeometry& geometry,
                                 int playhead, int onionBefore = 0,
                                 int onionAfter = 0);

//! Single-cell query used by hit testing and context menus.
CellView cellView(const Scene& scene, int row, int level, int playhead = 0);

//! Which document row/level a point falls on. Returns false when the point is
//! outside the sheet area (header, past the last row/level).
bool hitTest(const Scene& scene, const ViewGeometry& geometry, int x, int y,
             int& row, int& level);

//! Pixel rectangle of a cell, for drawing and for drag previews.
struct Rect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

Rect cellRect(const ViewGeometry& geometry, int row, int level);
Rect rowRect(const ViewGeometry& geometry, int row);

//! Rows the view must repaint after `changes`, expressed in viewport space.
//! `needsFullReload` is set when a change invalidates geometry (rows inserted,
//! removed or the length changed) and the view must re-query its window.
struct RowSpanView {
    int firstRow = 0;   //!< document rows, inclusive
    int lastRow = -1;   //!< < firstRow means "nothing to do"
    bool needsFullReload = false;

    bool empty() const { return lastRow < firstRow && !needsFullReload; }
};

RowSpanView changedRows(const ChangeSet& changes, int firstVisibleRow,
                        int visibleRowCount);

//! Total height of a sheet at this geometry (for scrollbars).
int contentHeight(const Scene& scene, const ViewGeometry& geometry);

//! Onion distances per row, so the view can tint row headers and cells.
std::vector<int> onionDistances(const Scene& scene, const ViewGeometry& geometry,
                                int playhead, int onionBefore, int onionAfter);

}  // namespace koma::anim
