// Koma-San — raster artwork (Qt-free, tiled, sparse).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// A page is 64x64 tiles, allocated on demand. A blank 4000x4000 illustration
// costs nothing until something is drawn, which is what keeps a 6 GB tablet
// usable and what makes "clear the canvas" a map walk rather than a memset.
//
// Dirty tiles are the unit of incremental redraw and of undo: nothing else in
// the application is allowed to guess which pixels changed.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace koma::doc {

struct Rect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    bool empty() const { return width <= 0 || height <= 0; }
    int area() const { return empty() ? 0 : width * height; }
    int right() const { return x + width; }
    int bottom() const { return y + height; }
    bool contains(int px, int py) const {
        return px >= x && py >= y && px < right() && py < bottom();
    }
    bool operator==(const Rect&) const = default;
};

Rect unite(const Rect& a, const Rect& b);
Rect intersect(const Rect& a, const Rect& b);

struct Rgba {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 0;

    bool transparent() const { return a == 0; }
    bool operator==(const Rgba&) const = default;
};

struct TileCoord {
    int x = 0;  //!< tile column
    int y = 0;  //!< tile row
    bool operator<(const TileCoord& other) const {
        return y != other.y ? y < other.y : x < other.x;
    }
    bool operator==(const TileCoord&) const = default;
};

//! One tile's pixels, row-major RGBA8.
using TileData = std::vector<std::uint8_t>;

class RasterImage {
public:
    static constexpr int kTile = 64;

    RasterImage() = default;
    RasterImage(int width, int height) { resize(width, height); }

    int width() const { return m_width; }
    int height() const { return m_height; }
    bool empty() const { return m_width <= 0 || m_height <= 0; }
    Rect bounds() const { return {0, 0, m_width, m_height}; }
    std::size_t tileCount() const { return m_tiles.size(); }

    //! Allocates blank tiles for the new size; every pixel is cleared.
    void resize(int width, int height);
    void clear();

    bool contains(int x, int y) const {
        return x >= 0 && y >= 0 && x < m_width && y < m_height;
    }

    Rgba pixel(int x, int y) const;
    //! Writes straight (non-premultiplied) RGBA, replacing the pixel.
    void setPixel(int x, int y, Rgba value);
    //! Source-over composite of a straight-alpha colour.
    void blendPixel(int x, int y, Rgba source);
    void fill(Rgba value);
    //! Copies `source` pixels whose alpha is non-zero into this image.
    void blit(const RasterImage& source, int dx, int dy);

    //! Drops tiles inside `rect` that hold nothing but transparency, so an
    //! erased or restored area does not keep allocating blank tiles that would
    //! then be saved, counted and hashed as if they were ink.
    void pruneBlankTiles(const Rect& rect);

    // --- dirty tracking -------------------------------------------------
    void markDirty(const Rect& rect);
    //! Const so a loaded document can drop its load-time dirty marks without
    //! handing out a mutable image.
    void clearDirty() const;
    const std::vector<TileCoord>& dirtyTiles() const { return m_dirty; }
    Rect dirtyBounds() const;

    // --- tiles (serialisation and undo) ---------------------------------
    std::vector<TileCoord> tiles() const;
    bool hasTile(const TileCoord& coord) const { return m_tiles.count(coord) != 0; }
    const TileData& tile(const TileCoord& coord) const;
    void setTile(const TileCoord& coord, TileData data);
    void eraseTile(const TileCoord& coord) { m_tiles.erase(coord); }

    static int tilesAcross(int width);
    static int tilesDown(int height);
    static TileCoord tileOf(int x, int y) { return {x / kTile, y / kTile}; }
    //! Pixel rectangle covered by a tile, clipped to the image.
    Rect tileRect(const TileCoord& coord) const;

    //! Content hash over the tile map, for persistence round-trip tests.
    std::uint64_t contentHash() const;

private:
    TileData& tileForWrite(int x, int y);

    int m_width = 0;
    int m_height = 0;
    std::map<TileCoord, TileData> m_tiles;
    mutable std::vector<TileCoord> m_dirty;
};

//! Straight-alpha source-over of a single pixel value, exposed for tests.
Rgba composite(Rgba dst, Rgba src);

}  // namespace koma::doc
