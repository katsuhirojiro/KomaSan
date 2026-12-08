// Koma-San — canvas frame preparation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "canvas/renderer.h"

namespace koma::canvas {

Frame Renderer::prepare(const doc::Document& document, const doc::Page& page,
                        const Camera& camera, TileCache& cache) const {
    Frame frame;
    frame.canvasBounds = doc::intersect(camera.visibleCanvasBounds(),
                                       doc::Rect{0, 0, page.width, page.height});
    const std::vector<doc::TileCoord> visible = camera.visibleTiles(page.width, page.height);
    frame.tilesVisible = visible.size();
    frame.tiles.reserve(visible.size());
    for (const doc::TileCoord& coord : visible) {
        VisibleTile tile;
        tile.coord = coord;
        tile.canvasRect = doc::intersect(
            {coord.x * doc::RasterImage::kTile, coord.y * doc::RasterImage::kTile,
             doc::RasterImage::kTile, doc::RasterImage::kTile},
            {0, 0, page.width, page.height});
        if (tile.canvasRect.empty()) continue;
        tile.screenRect = camera.tileScreenBounds(coord, page.width, page.height);
        const TileKey key{page.id, coord.x, coord.y};
        if (cache.get(key) != nullptr) {
            tile.hasInk = true;
            tile.rebuilt = false;
            ++frame.tilesReused;
        } else {
            CompositeTile composite = Compositor::tile(document, page, coord);
            tile.rebuilt = true;
            tile.hasInk = composite.hasInk;
            ++frame.tilesRebuilt;
            // Empty tiles are cached as empty: recompositing a blank page every
            // frame is exactly the full-canvas redraw this design exists to
            // avoid, and an empty entry costs a few dozen bytes.
            cache.put(key, composite.hasInk ? std::move(composite.pixels) : std::vector<std::uint8_t>{});
        }
        if (!tile.hasInk) {
            ++frame.tilesEmpty;
            continue;  // nothing to draw, nothing to keep
        }
        frame.tiles.push_back(tile);
    }
    return frame;
}

void Renderer::invalidate(TileCache& cache, std::uint32_t pageId, const doc::Rect& canvasRect) {
    cache.invalidateRect(pageId, canvasRect);
}

}  // namespace koma::canvas
