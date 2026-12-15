// Koma-San — document-level animation operations (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// These are the operations an animator needs on a *drawing* (docs 22 §5), as
// opposed to the cell operations the X-sheet engine already owns. They change
// the document — a page appears, a number changes — so each one records exactly
// one entry in the document's history and nothing here keeps its own.
//
// Rules:
//   * a drawing's identity (`anim::DrawingId`) never changes; only the artwork
//     page a link points at, or the number the sheet displays;
//   * copying a drawing copies artwork, never a reference: exposing one drawing in
//     ten cells stays ten cells, and copying it once is still one new page;
//   * every operation either changes the document completely or not at all.
#pragma once

#include "doc/document.h"
#include "doc/history.h"

#include <cstdint>
#include <string>

namespace koma::doc::ops {

//! Copy the drawing exposed at `(row, level)` of a page's X-sheet: a new artwork
//! page holding a copy of the source artwork, a new drawing registered in the same
//! column with the column's next number, linked to that page and exposed at
//! `row`. Returns the new drawing id, or 0 (document untouched) when the cell is
//! blank, the page has no sheet, the level is out of range, or the exposed
//! drawing has no artwork and none can be created.
//!
//! `width`/`height` size the copy only when the source drawing has no artwork yet.
anim::DrawingId copyDrawing(Document& document, History& history, int pageIndex, int row,
                           int level, int width, int height);

//! Give a drawing a different number in its column. Identity, exposures and
//! artwork are untouched, so holds and every cell pointing at the drawing follow
//! automatically. Refused (false, document untouched) when the number is taken by
//! another drawing in the same column, when it is not positive, or when the
//! drawing does not exist.
bool renumberDrawing(Document& document, History& history, int pageIndex, int level,
                     anim::DrawingId drawing, anim::DrawingNumber number);

//! True when `number` is free in `level` for `drawing` (which may already have it).
bool drawingNumberAvailable(const anim::Level& level, anim::DrawingId drawing,
                            const anim::DrawingNumber& number);

//! True when another drawing in `level` already uses `number`.
bool drawingNumberTaken(const anim::Level& level, const anim::DrawingNumber& number);

}  // namespace koma::doc::ops
