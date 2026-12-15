// Koma-San — undo history for artwork and structure (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Everything undoable is one `Edit` in one history: stroke pixels, vector
// strokes, and structural changes (layer add/delete/duplicate/move/rename/
// visibility/lock/opacity, page add/delete/duplicate/move/rename).
//
// Two rules keep it compact and honest:
//   * a pixel edit keeps only the 64x64 tiles the operation touched, before and
//     after - never a page snapshot;
//   * a structural edit keeps the smallest thing it can undo with (a property
//     triple, two indices, or one copied layer/page) and addresses everything by
//     stable id, so an index shift elsewhere cannot corrupt undo.
#pragma once

#include "doc/document.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace koma::doc {

enum class EditKind : std::uint8_t {
    RasterTiles = 0,   //!< pixels of one layer
    VectorStrokes,     //!< whole stroke list of one vector layer
    LayerInsert,       //!< include the layer copy (undo = remove)
    LayerRemove,       //!< include the layer copy (undo = insert)
    LayerMove,         //!< two indices in one page
    LayerUpdate,       //!< name/visibility/lock/opacity/blend
    PageInsert,        //!< include the page copy
    PageRemove,        //!< include the page copy
    PageMove,          //!< two indices
    PageRename,        //!< two names
    SheetCells,        //!< exposure cells of one page's X-sheet (the common case)
    SheetScene,        //!< structural sheet change, kept as two serialised scenes
    SheetLink,         //!< the artwork page a sheet drawing points at
    DrawingCopy,       //!< a copied drawing: artwork page, registration, exposure
    DrawingCreate,     //!< a new drawing made by drawing on an empty frame: page,
                       //!< registration, exposure and link, as one undoable step
    DrawingNumber,     //!< a drawing's number (identity unchanged)
};

//! One exposure cell before and after. Addressed by level *id*, so a level that
//! moved cannot make an old edit write into the wrong column.
struct SheetCellPatch {
    std::uint32_t levelId = 0;
    int row = 0;
    anim::Exposure before;
    anim::Exposure after;
};

struct TilePatch {
    TileCoord coord;
    std::optional<TileData> before;  //!< nullopt: the tile did not exist
    std::optional<TileData> after;   //!< nullopt: the tile was emptied
};

//! The properties a layer panel can change, as one comparable value.
struct LayerProps {
    std::string name;
    bool visible = true;
    bool locked = false;
    float opacity = 1.0f;
    BlendMode blend = BlendMode::Normal;

    bool operator==(const LayerProps&) const = default;
    static LayerProps of(const Layer& layer);
    void applyTo(Layer& layer) const;
};

struct Edit {
    EditKind kind = EditKind::RasterTiles;
    std::string label;
    //! Assigned when the edit is pushed; it survives undo and redo, so "is this
    //! the state that was saved?" can be answered by identity rather than by a
    //! depth that a different edit could coincidentally match.
    std::uint64_t sequence = 0;

    // Addresses. Structural and content edits both use ids, never indices alone,
    // so inserting a page elsewhere cannot make an old edit hit the wrong object.
    std::uint32_t pageId = 0;
    std::uint32_t layerId = 0;
    int index = 0;    //!< insert/remove position, or move source
    int indexTo = 0;  //!< move destination

    // Content payloads.
    std::vector<TilePatch> tiles;
    std::vector<VectorStroke> vectorsBefore;
    std::vector<VectorStroke> vectorsAfter;

    // Sheet payloads. Cell edits stay O(edited cells); a structural sheet edit
    // (a level added or removed) keeps the two scenes instead, because the cell
    // form cannot express a column appearing.
    std::vector<SheetCellPatch> cells;
    std::vector<std::uint8_t> sheetBefore;
    std::vector<std::uint8_t> sheetAfter;
    anim::DrawingId drawing = 0;
    std::uint32_t linkBefore = 0;
    std::uint32_t linkAfter = 0;
    //! Numbers for `DrawingNumber`; a drawing keeps its id, only the label moves.
    anim::DrawingNumber numberBefore{};
    anim::DrawingNumber numberAfter{};

    // Structural payloads (only the variant actually needed is populated).
    Layer layer;
    Page page;
    LayerProps propsBefore;
    LayerProps propsAfter;
    std::string nameBefore;
    std::string nameAfter;

    std::size_t byteSize() const;
};

class History {
public:
    //! Budget in bytes: older entries are dropped first, so a long session
    //! cannot exhaust a tablet's memory through undo alone.
    explicit History(std::size_t byteBudget = 64u * 1024u * 1024u);

    void push(Edit edit);
    bool undo(Document& document);
    bool redo(Document& document);
    bool canUndo() const { return !m_undo.empty(); }
    bool canRedo() const { return !m_redo.empty(); }
    std::string undoLabel() const;
    std::string redoLabel() const;
    std::size_t undoCount() const { return m_undo.size(); }
    std::size_t redoCount() const { return m_redo.size(); }
    std::size_t byteSize() const { return m_bytes; }
    //! How many steps undo/redo can take. Exposed so tests can assert "exactly
    //! one entry per operation" directly instead of inferring it from a walk.
    std::size_t undoDepth() const { return m_undo.size(); }
    std::size_t redoDepth() const { return m_redo.size(); }
    std::size_t budget() const { return m_budget; }
    void setBudget(std::size_t bytes);
    void clear();

    // --- dirty tracking ---------------------------------------------------
    //! Marks the current state as the saved one. Only a *successful* save (or a
    //! fresh load) may call this: presentation state — the zoom, the selection,
    //! a thumbnail cache — never enters the history, so it can never make a
    //! clean document dirty.
    void markClean();
    //! Marks the document dirty without recording an edit. Used when a state that
    //! never passed through this stack is adopted — recovered-from-journal work is
    //! the artist's work, and it is not in a `.koma` file, so it must read as
    //! dirty. No sequence value any edit can carry equals the mark, so no later
    //! undo or redo accidentally makes it clean again.
    void markDirty();
    //! True when nothing has been recorded (or undone/redone) since `markClean`.
    //! An undo back to the saved point is clean again; a trim after the mark
    //! makes the comparison meaningless, so that case reports dirty.
    bool isClean() const;
    //! Number of entries dropped by the memory budget since construction. The
    //! clean comparison is only valid while this has not moved.
    std::size_t trimmedCount() const { return m_trimmed; }
    //! Bumped by every push, undo and redo. This is the document's own "something
    //! changed" counter, which is what a thumbnail cache needs: it must never
    //! depend on a caller remembering to invalidate.
    std::uint64_t stateRevision() const { return m_stateRevision; }

private:
    //! Applies `edit` forward (redo direction) or backward (undo direction).
    //! Returns false when its target no longer exists; the caller then keeps the
    //! edit untouched instead of pretending the step happened.
    bool apply(Document& document, const Edit& edit, bool forward);
    void trim();

    std::vector<Edit> m_undo;
    std::vector<Edit> m_redo;
    std::size_t m_budget;
    std::size_t m_bytes = 0;
    //! State recorded by `markClean`: the depth, the identity of the edit the
    //! saved state sits on, and how many entries had been dropped by then.
    std::size_t m_cleanUndo = 0;
    std::uint64_t m_cleanTop = 0;
    std::size_t m_cleanTrims = 0;
    std::size_t m_trimmed = 0;
    std::uint64_t m_nextSequence = 0;
    std::uint64_t m_stateRevision = 0;
    //! Why the last undo/redo could not be applied (empty when it could). The UI
    //! reports this instead of silently skipping a step.
    std::string m_lastApplyError;

public:
    const std::string& lastApplyError() const { return m_lastApplyError; }
};

//! Captures the "before" state of every tile a stroke is about to touch.
//! Usage: capture(rect) before writing, finish() after.
class TileRecorder {
public:
    TileRecorder() = default;
    explicit TileRecorder(const RasterImage& image) : m_image(&image) {}

    void capture(const Rect& rect);
    //! Writes the captured "before" state back into the image (pointer cancel:
    //! the stroke leaves no trace at all).
    void restore(RasterImage& image) const;

    //! Completes the edit with the layer's current content.
    Edit finish(const RasterImage& image, std::uint32_t pageId, std::uint32_t layerId,
                std::string label);

private:
    const RasterImage* m_image = nullptr;
    std::map<TileCoord, std::optional<TileData>> m_before;
};

}  // namespace koma::doc
