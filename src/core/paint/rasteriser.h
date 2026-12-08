// Koma-San — stamping dabs into pixels (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Two entry points, for two different jobs:
//
//   * `rasteriseDab` burns a final dab straight into the layer (committed ink);
//   * `StrokeMask` + `compositeMask` render a *preview* that can be thrown away
//     and redrawn, which is how the unstable tail and the prediction are shown
//     without ever leaving a mark behind.
//
// Both write only inside the dab's bounding box and report it, so the caller
// can repaint a small rectangle instead of the page.
#pragma once

#include "doc/image.h"
#include "doc/history.h"
#include "paint/stroke.h"
#include "paint/tools.h"

#include <cstdint>
#include <map>
#include <vector>

namespace koma::paint {

//! Pixel rectangle a dab can touch, rounded out by one pixel for the soft edge.
doc::Rect dabBounds(const Dab& dab);

//! 8-bit coverage, tiled like the raster layer, allocated on demand.
class StrokeMask {
public:
    void resize(int width, int height, int tile = doc::RasterImage::kTile);
    void clear();
    void clearRect(const doc::Rect& rect);

    //! Stamps a dab keeping the *maximum* coverage. A stroke is one stroke:
    //! overlapping dabs must not darken each other, or a slow hand draws a
    //! darker line than a fast one for no reason.
    void stamp(const Dab& dab, float hardness);
    void addCoverage(int x, int y, std::uint8_t coverage);

    std::uint8_t at(int x, int y) const;
    doc::Rect bounds() const { return m_bounds; }
    int width() const { return m_width; }
    int height() const { return m_height; }

private:
    int m_width = 0;
    int m_height = 0;
    int m_tile = doc::RasterImage::kTile;
    std::map<doc::TileCoord, std::vector<std::uint8_t>> m_tiles;
    doc::Rect m_bounds;
};

//! Coverage of one pixel for a round dab, 0..1. `hardness` 1 is a hard edge,
//! 0 falls off over the whole radius.
float dabCoverage(float distancePx, float radiusPx, float hardness);

//! Burns one dab into the layer (or erases with it, per the spec).
void rasteriseDab(doc::RasterImage& target, const Dab& dab, const BrushSpec& spec,
                  doc::Rgba colour, doc::TileRecorder* recorder);

//! Composites the mask over `region` (clipped to the target). `colour` is a
//! straight-alpha paint colour; grain comes from `spec` and is keyed by
//! `grainSeed` so a preview uses the same pattern as the dab it previews.
void compositeMask(doc::RasterImage& target, const StrokeMask& mask,
                   const doc::Rect& region, doc::Rgba colour, const BrushSpec& spec,
                   std::uint32_t grainSeed, doc::TileRecorder* recorder);

//! Removes coverage where the mask is set (soft erase).
void eraseWithMask(doc::RasterImage& target, const StrokeMask& mask,
                   const doc::Rect& region, const BrushSpec& spec,
                   doc::TileRecorder* recorder);

}  // namespace koma::paint
