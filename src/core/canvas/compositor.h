// Koma-San — layer compositing into canvas tiles (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The canvas shows a composite of the page's visible layers, bottom to top:
// template layers draw their shared asset, raster layers their tiles, vector
// layers their flattened strokes. Compositing happens per 64x64 tile so that a
// stroke only recomposites the tiles it touched.
#pragma once

#include "doc/document.h"

#include <cstdint>
#include <vector>

namespace koma::canvas {

//! One 64x64 RGBA tile of straight-alpha pixels, 16384 bytes, irrespective of
//! how much of the page tile exists. Tiles with no ink are reported as empty
//! rather than cached.
struct CompositeTile {
    std::vector<std::uint8_t> pixels;  //!< 64*64*4, row-major
    bool hasInk = false;
};

class Compositor {
public:
    static constexpr std::size_t kTileBytes =
        static_cast<std::size_t>(doc::RasterImage::kTile) * doc::RasterImage::kTile * 4;

    //! Composites every visible layer of `page` for one tile.
    static CompositeTile tile(const doc::Document& document, const doc::Page& page,
                              const doc::TileCoord& coord);

    //! Source-over of `source` (with `alphaScale` 0..255 applied) into `dst`.
    static void blend(std::vector<std::uint8_t>& dst, const std::vector<std::uint8_t>& source,
                      std::uint8_t alphaScale, doc::BlendMode mode);
};

}  // namespace koma::canvas
