// Koma-San — raster artwork implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "doc/image.h"

#include <algorithm>
#include <cstring>

namespace koma::doc {

Rect unite(const Rect& a, const Rect& b) {
    if (a.empty()) return b;
    if (b.empty()) return a;
    const int x = std::min(a.x, b.x);
    const int y = std::min(a.y, b.y);
    const int r = std::max(a.right(), b.right());
    const int bt = std::max(a.bottom(), b.bottom());
    return {x, y, r - x, bt - y};
}

Rect intersect(const Rect& a, const Rect& b) {
    const int x = std::max(a.x, b.x);
    const int y = std::max(a.y, b.y);
    const int r = std::min(a.right(), b.right());
    const int bt = std::min(a.bottom(), b.bottom());
    if (r <= x || bt <= y) return {};
    return {x, y, r - x, bt - y};
}

Rgba composite(Rgba dst, Rgba src) {
    if (src.a == 255) return src;
    if (src.a == 0) return dst;
    const int sa = src.a;
    const int da = dst.a;
    const int outA = sa + da * (255 - sa) / 255;
    if (outA == 0) return Rgba{};
    const auto mix = [&](int s, int d) {
        return static_cast<std::uint8_t>((s * sa + d * da * (255 - sa) / 255) / outA);
    };
    return Rgba{mix(src.r, dst.r), mix(src.g, dst.g), mix(src.b, dst.b),
                static_cast<std::uint8_t>(outA)};
}

int RasterImage::tilesAcross(int width) {
    return width <= 0 ? 0 : (width + kTile - 1) / kTile;
}

int RasterImage::tilesDown(int height) {
    return height <= 0 ? 0 : (height + kTile - 1) / kTile;
}

Rect RasterImage::tileRect(const TileCoord& coord) const {
    const int x = coord.x * kTile;
    const int y = coord.y * kTile;
    return intersect({x, y, kTile, kTile}, bounds());
}

void RasterImage::resize(int width, int height) {
    m_width = std::max(0, width);
    m_height = std::max(0, height);
    m_tiles.clear();
    m_dirty.clear();
}

void RasterImage::clear() {
    m_tiles.clear();
    m_dirty.clear();
}

TileData& RasterImage::tileForWrite(int x, int y) {
    const TileCoord coord = tileOf(x, y);
    auto it = m_tiles.find(coord);
    if (it == m_tiles.end()) {
        it = m_tiles.emplace(coord, TileData(static_cast<std::size_t>(kTile) * kTile * 4, 0))
                 .first;
    }
    if (std::find(m_dirty.begin(), m_dirty.end(), coord) == m_dirty.end())
        m_dirty.push_back(coord);
    return it->second;
}

Rgba RasterImage::pixel(int x, int y) const {
    if (!contains(x, y)) return Rgba{};
    const auto it = m_tiles.find(tileOf(x, y));
    if (it == m_tiles.end()) return Rgba{};
    const int lx = x % kTile;
    const int ly = y % kTile;
    const std::size_t offset =
        (static_cast<std::size_t>(ly) * kTile + static_cast<std::size_t>(lx)) * 4;
    const TileData& tile = it->second;
    return Rgba{tile[offset], tile[offset + 1], tile[offset + 2], tile[offset + 3]};
}

void RasterImage::setPixel(int x, int y, Rgba value) {
    if (!contains(x, y)) return;
    // Writing full transparency onto a tile that does not exist must not
    // allocate one: previews are restored pixel by pixel, and a restored blank
    // tile would otherwise survive as phantom "content".
    if (value.a == 0 && !hasTile(tileOf(x, y))) return;
    TileData& tile = tileForWrite(x, y);
    const std::size_t offset =
        (static_cast<std::size_t>(y % kTile) * kTile + static_cast<std::size_t>(x % kTile)) * 4;
    tile[offset] = value.r;
    tile[offset + 1] = value.g;
    tile[offset + 2] = value.b;
    tile[offset + 3] = value.a;
}

void RasterImage::blendPixel(int x, int y, Rgba source) {
    if (!contains(x, y) || source.a == 0) return;
    if (source.a == 255) {
        setPixel(x, y, source);
        return;
    }
    setPixel(x, y, composite(pixel(x, y), source));
}

void RasterImage::fill(Rgba value) {
    if (empty()) return;
    if (value.transparent()) {
        clear();
        return;
    }
    for (int ty = 0; ty < tilesDown(m_height); ++ty) {
        for (int tx = 0; tx < tilesAcross(m_width); ++tx) {
            const Rect rect = tileRect({tx, ty});
            if (rect.empty()) continue;
            for (int y = rect.y; y < rect.bottom(); ++y)
                for (int x = rect.x; x < rect.right(); ++x) setPixel(x, y, value);
        }
    }
}

void RasterImage::blit(const RasterImage& source, int dx, int dy) {
    for (const TileCoord& coord : source.tiles()) {
        const Rect rect = source.tileRect(coord);
        if (rect.empty()) continue;
        for (int y = rect.y; y < rect.bottom(); ++y) {
            for (int x = rect.x; x < rect.right(); ++x) {
                const Rgba value = source.pixel(x, y);
                if (value.a == 0) continue;
                blendPixel(x + dx, y + dy, value);
            }
        }
    }
}

void RasterImage::pruneBlankTiles(const Rect& rect) {
    const Rect clipped = intersect(rect, bounds());
    if (clipped.empty()) return;
    const int tx0 = clipped.x / kTile;
    const int ty0 = clipped.y / kTile;
    const int tx1 = (clipped.right() - 1) / kTile;
    const int ty1 = (clipped.bottom() - 1) / kTile;
    for (int ty = ty0; ty <= ty1; ++ty) {
        for (int tx = tx0; tx <= tx1; ++tx) {
            auto it = m_tiles.find(TileCoord{tx, ty});
            if (it == m_tiles.end()) continue;
            const TileData& tile = it->second;
            bool blank = true;
            for (std::size_t i = 3; i < tile.size(); i += 4) {
                if (tile[i] != 0) {
                    blank = false;
                    break;
                }
            }
            if (blank) {
                m_tiles.erase(it);
                markDirty(tileRect({tx, ty}));
            }
        }
    }
}

void RasterImage::markDirty(const Rect& rect) {
    const Rect clipped = intersect(rect, bounds());
    if (clipped.empty()) return;
    const int tx0 = clipped.x / kTile;
    const int ty0 = clipped.y / kTile;
    const int tx1 = (clipped.right() - 1) / kTile;
    const int ty1 = (clipped.bottom() - 1) / kTile;
    for (int ty = ty0; ty <= ty1; ++ty)
        for (int tx = tx0; tx <= tx1; ++tx) {
            const TileCoord coord{tx, ty};
            if (std::find(m_dirty.begin(), m_dirty.end(), coord) == m_dirty.end())
                m_dirty.push_back(coord);
        }
}

void RasterImage::clearDirty() const { m_dirty.clear(); }

Rect RasterImage::dirtyBounds() const {
    Rect result;
    for (const TileCoord& coord : m_dirty) result = unite(result, tileRect(coord));
    return result;
}

std::vector<TileCoord> RasterImage::tiles() const {
    std::vector<TileCoord> out;
    out.reserve(m_tiles.size());
    for (const auto& entry : m_tiles) out.push_back(entry.first);
    return out;
}

const TileData& RasterImage::tile(const TileCoord& coord) const {
    static const TileData blank(static_cast<std::size_t>(kTile) * kTile * 4, 0);
    const auto it = m_tiles.find(coord);
    return it == m_tiles.end() ? blank : it->second;
}

void RasterImage::setTile(const TileCoord& coord, TileData data) {
    if (coord.x < 0 || coord.y < 0) return;
    if (coord.x >= tilesAcross(m_width) || coord.y >= tilesDown(m_height)) return;
    if (data.size() != static_cast<std::size_t>(kTile) * kTile * 4) return;
    bool blank = true;
    for (std::size_t i = 3; i < data.size(); i += 4)
        if (data[i] != 0) {
            blank = false;
            break;
        }
    if (blank) {
        m_tiles.erase(coord);
    } else {
        m_tiles[coord] = std::move(data);
    }
    markDirty(tileRect(coord));
}

std::uint64_t RasterImage::contentHash() const {
    // FNV-1a over tile coordinates and pixels: order-independent of iteration
    // because std::map iterates in coordinate order.
    std::uint64_t hash = 1469598103934665603ull;
    const auto mix = [&hash](std::uint8_t byte) {
        hash ^= byte;
        hash *= 1099511628211ull;
    };
    for (const auto& entry : m_tiles) {
        mix(static_cast<std::uint8_t>(entry.first.x & 0xff));
        mix(static_cast<std::uint8_t>(entry.first.y & 0xff));
        for (std::uint8_t byte : entry.second) mix(byte);
    }
    mix(static_cast<std::uint8_t>(m_width & 0xff));
    mix(static_cast<std::uint8_t>(m_height & 0xff));
    return hash;
}

}  // namespace koma::doc
