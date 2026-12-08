// Koma-San — what the canvas actually has to draw (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// `Renderer::prepare` answers the only question the display layer needs answered:
// *which* tiles are visible, which of them had to be recomposited, and where they
// are on screen. The Qt item turns that list into textures and geometry; the
// benchmark measures the same call. Keeping it out of the item is what lets the
// "no full-canvas redraw" claim be tested without a GUI.
#pragma once

#include "canvas/camera.h"
#include "canvas/tile_cache.h"
#include "canvas/compositor.h"
#include "doc/document.h"

#include <cstdint>
#include <vector>

namespace koma::canvas {

struct VisibleTile {
    doc::TileCoord coord;
    doc::Rect canvasRect;  //!< clipped to the page
    doc::Rect screenRect;  //!< axis-aligned screen box (display uses the transform)
    bool rebuilt = false;  //!< recomposited during this call
    bool hasInk = false;   //!< nothing to draw when false
};

struct Frame {
    std::vector<VisibleTile> tiles;  //!< only tiles that need drawing
    std::size_t tilesVisible = 0;    //!< including empty ones
    std::size_t tilesRebuilt = 0;
    std::size_t tilesReused = 0;
    std::size_t tilesEmpty = 0;
    doc::Rect canvasBounds{};  //!< AABB of the visible page area
};

class Renderer {
public:
    //! Ensures every visible tile is present in `cache` and reports the frame.
    //! Reuses cached tiles; only missing (new/invalidated) tiles are composited.
    Frame prepare(const doc::Document& document, const doc::Page& page, const Camera& camera,
                  TileCache& cache) const;

    //! Drops the cached tiles covering a canvas-space rectangle (one stroke's
    //! dirty area). Call this when the document changed.
    static void invalidate(TileCache& cache, std::uint32_t pageId, const doc::Rect& canvasRect);
};

}  // namespace koma::canvas
