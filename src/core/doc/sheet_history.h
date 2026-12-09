// Koma-San — recording X-sheet edits in the document's own history (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The X-sheet engine mutates an `anim::Scene` through transactions of its own,
// because that is how the engine stays fast and how its 4 000 lines of tests were
// written. The *document* needs the same edit as a `doc::Edit` so that one undo
// stack covers drawing and animation.
//
// This recorder is the bridge, and it is deliberately dumb: it snapshots the
// scene before an edit and diffs it afterwards.
//
//   * value changes (a cell exposed, a hold added, a cell cleared) become one
//     `SheetCells` edit of the cells that actually differ — bounded by what the
//     artist touched, not by the length of the sheet;
//   * a change of *shape* (a level added or removed, a column resized) becomes
//     one `SheetScene` edit holding the two scenes, because a cell patch cannot
//     express a column appearing.
//
// The snapshot costs 8 bytes per cell for the duration of one operation. That is
// the same order as the engine's own transaction, and it buys an undo entry the
// two halves of the application can share.
#pragma once

#include "doc/document.h"
#include "doc/history.h"

#include <cstdint>
#include <string>

namespace koma::doc {

class SheetEditRecorder {
public:
    explicit SheetEditRecorder(const anim::Scene& scene);

    //! Diffs the scene against the snapshot. Returns an edit whose kind is
    //! `SheetCells` when only values changed and `SheetScene` when the sheet's
    //! shape did. `cells` is empty when nothing changed — the caller must not
    //! push an empty edit.
    Edit finish(const anim::Scene& scene, std::uint32_t pageId, std::string label) const;

    //! True when `finish()` would produce at least one patch (cheap check used by
    //! tests; `finish` is the authority).
    bool changed(const anim::Scene& scene) const;

    const anim::Scene& before() const { return m_before; }

private:
    anim::Scene m_before;
};

//! One drawing-to-page link change, as a document edit.
Edit makeSheetLinkEdit(std::uint32_t sheetPageId, anim::DrawingId drawing,
                       std::uint32_t before, std::uint32_t after, std::string label);

}  // namespace koma::doc
