// Koma-San — undo history for artwork (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// A stroke is one undo entry, not one entry per dab and not a full-page
// snapshot: only the 64x64 tiles the stroke actually touched are kept, before
// and after. A blank-tile stroke therefore costs nothing, and undo cannot make
// a large page slow the longer the artist draws.
#pragma once

#include "doc/document.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace koma::doc {

struct TilePatch {
    TileCoord coord;
    std::optional<TileData> before;  //!< nullopt: the tile did not exist
    std::optional<TileData> after;   //!< nullopt: the tile was emptied
};

struct LayerEdit {
    std::string label;
    int pageIndex = 0;
    std::uint32_t layerId = 0;
    std::vector<TilePatch> tiles;                 //!< raster edits
    std::vector<VectorStroke> vectorsBefore;      //!< vector edits
    std::vector<VectorStroke> vectorsAfter;
    bool touchesVectors = false;

    std::size_t byteSize() const;
};

class History {
public:
    //! Budget in bytes: older entries are dropped first, so a long session
    //! cannot exhaust a tablet's memory through undo alone.
    explicit History(std::size_t byteBudget = 64u * 1024u * 1024u);

    void push(LayerEdit edit);
    bool undo(Document& document);
    bool redo(Document& document);
    bool canUndo() const { return !m_undo.empty(); }
    bool canRedo() const { return !m_redo.empty(); }
    std::string undoLabel() const;
    std::string redoLabel() const;
    std::size_t undoCount() const { return m_undo.size(); }
    std::size_t byteSize() const { return m_bytes; }
    void clear();

private:
    void apply(Document& document, const LayerEdit& edit, bool forward);
    void trim();

    std::vector<LayerEdit> m_undo;
    std::vector<LayerEdit> m_redo;
    std::size_t m_budget;
    std::size_t m_bytes = 0;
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
    LayerEdit finish(const RasterImage& image, int pageIndex, std::uint32_t layerId,
                     std::string label);

private:
    const RasterImage* m_image = nullptr;
    std::map<TileCoord, std::optional<TileData>> m_before;
};

}  // namespace koma::doc
