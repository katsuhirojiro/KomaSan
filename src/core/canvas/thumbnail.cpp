// Koma-San — drawing thumbnails (implementation).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "canvas/thumbnail.h"

#include "canvas/compositor.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace koma::canvas {
namespace {

constexpr std::uint8_t kPaper = 255;

//! Source-over of a straight RGBA sample onto the opaque paper colour.
void blendOntoPaper(std::uint8_t* dst, std::uint8_t r, std::uint8_t g, std::uint8_t b,
                    std::uint8_t a) {
    if (a == 0) return;
    const int src = a;
    const int inv = 255 - a;
    dst[0] = static_cast<std::uint8_t>((r * src + dst[0] * inv) / 255);
    dst[1] = static_cast<std::uint8_t>((g * src + dst[1] * inv) / 255);
    dst[2] = static_cast<std::uint8_t>((b * src + dst[2] * inv) / 255);
    dst[3] = 255;
}

//! Tile coordinates worth visiting: those holding pixels, plus the whole grid when
//! the page carries a template layer (a reference image has no tiles to find).
std::set<doc::TileCoord> candidateTiles(const doc::Page& page) {
    std::set<doc::TileCoord> coords;
    bool needsFullGrid = false;
    for (const doc::Layer& layer : page.layers) {
        if (!layer.visible) continue;
        if (layer.kind == doc::LayerKind::Raster)
            for (const doc::TileCoord& coord : layer.raster.tiles()) coords.insert(coord);
        else if (layer.kind == doc::LayerKind::Template)
            needsFullGrid = true;
    }
    if (needsFullGrid) {
        const int across = doc::RasterImage::tilesAcross(page.width);
        const int down = doc::RasterImage::tilesDown(page.height);
        for (int y = 0; y < down; ++y)
            for (int x = 0; x < across; ++x) coords.insert({x, y});
    }
    return coords;
}

}  // namespace

std::uint8_t ThumbnailImage::at(int x, int y, int channel) const {
    if (x < 0 || y < 0 || x >= width || y >= height || channel < 0 || channel > 3) return 0;
    return rgba[(static_cast<std::size_t>(y) * width + x) * 4 + channel];
}

bool ThumbnailImage::blank() const {
    for (std::size_t i = 0; i + 3 < rgba.size(); i += 4)
        if (rgba[i] != kPaper || rgba[i + 1] != kPaper || rgba[i + 2] != kPaper) return false;
    return true;
}

ThumbnailImage renderThumbnail(const doc::Document& document, const doc::Page& page,
                               int maxWidth, int maxHeight) {
    ThumbnailImage image;
    if (page.width <= 0 || page.height <= 0 || maxWidth <= 0 || maxHeight <= 0) return image;

    // Fit the page inside the box, keeping its aspect ratio (a 2:3 board stays 2:3).
    const double scale = std::min(static_cast<double>(maxWidth) / page.width,
                                 static_cast<double>(maxHeight) / page.height);
    image.width = std::max(1, static_cast<int>(std::lround(page.width * scale)));
    image.height = std::max(1, static_cast<int>(std::lround(page.height * scale)));
    image.rgba.assign(static_cast<std::size_t>(image.width) * image.height * 4, kPaper);

    for (const doc::TileCoord& coord : candidateTiles(page)) {
        const CompositeTile tile = Compositor::tile(document, page, coord);
        if (!tile.hasInk) continue;
        const int x0 = coord.x * doc::RasterImage::kTile;
        const int y0 = coord.y * doc::RasterImage::kTile;
        // Target pixels whose source pixel falls inside this tile.
        const int tx0 = std::max(0, static_cast<int>(std::floor(
                                        static_cast<double>(x0 + 0) * image.width / page.width)));
        const int tx1 = std::min(image.width, static_cast<int>(std::ceil(
                                                    static_cast<double>(x0 + doc::RasterImage::kTile) *
                                                    image.width / page.width)));
        const int ty0 = std::max(0, static_cast<int>(std::floor(
                                        static_cast<double>(y0 + 0) * image.height / page.height)));
        const int ty1 = std::min(image.height, static_cast<int>(std::ceil(
                                                     static_cast<double>(y0 + doc::RasterImage::kTile) *
                                                     image.height / page.height)));
        for (int y = ty0; y < ty1; ++y) {
            // One sample per target pixel: nearest neighbour is what a preview needs.
            const int sy = std::min(page.height - 1, y * page.height / image.height);
            const std::size_t rowOffset = static_cast<std::size_t>(sy % doc::RasterImage::kTile) *
                                          doc::RasterImage::kTile * 4;
            for (int x = tx0; x < tx1; ++x) {
                const int sx = std::min(page.width - 1, x * page.width / image.width);
                const std::size_t source =
                    rowOffset + static_cast<std::size_t>(sx % doc::RasterImage::kTile) * 4;
                if (source + 3 >= tile.pixels.size()) continue;
                const std::uint8_t* src = tile.pixels.data() + source;
                std::uint8_t* dst = image.rgba.data() + (static_cast<std::size_t>(y) * image.width + x) * 4;
                blendOntoPaper(dst, src[0], src[1], src[2], src[3]);
            }
        }
    }
    return image;
}

ThumbnailCache::ThumbnailCache(std::size_t byteBudget, std::size_t maxEntries)
    : m_budget(byteBudget), m_maxEntries(std::max<std::size_t>(1, maxEntries)) {}

void ThumbnailCache::setBudget(std::size_t bytes) {
    m_budget = bytes;
    evictUntilWithinBudget();
}

const ThumbnailImage* ThumbnailCache::get(const doc::Document& document, const doc::Page& page,
                                          std::uint64_t revision, int maxWidth, int maxHeight) {
    auto it = m_entries.find(page.id);
    if (it != m_entries.end() && it->second.image.revision == revision &&
        it->second.image.width > 0) {
        ++m_hits;
        it->second.used = ++m_clock;
        return &it->second.image;
    }
    if (!m_entries.contains(page.id)) ++m_misses;
    ThumbnailImage fresh = renderThumbnail(document, page, maxWidth, maxHeight);
    if (fresh.width <= 0) return nullptr;
    fresh.revision = revision;
    ++m_renders;

    Entry& entry = m_entries[page.id];
    m_bytes -= std::min(m_bytes, entry.image.byteSize());
    entry.image = std::move(fresh);
    entry.used = ++m_clock;
    m_bytes += entry.image.byteSize();
    evictUntilWithinBudget();
    auto again = m_entries.find(page.id);
    return again == m_entries.end() ? nullptr : &again->second.image;
}

void ThumbnailCache::forget(std::uint32_t pageId) {
    auto it = m_entries.find(pageId);
    if (it == m_entries.end()) return;
    m_bytes -= std::min(m_bytes, it->second.image.byteSize());
    m_entries.erase(it);
}

void ThumbnailCache::clear() {
    m_entries.clear();
    m_bytes = 0;
}

void ThumbnailCache::evictUntilWithinBudget() {
    while (!m_entries.empty() && (m_bytes > m_budget || m_entries.size() > m_maxEntries)) {
        auto oldest = m_entries.begin();
        for (auto it = m_entries.begin(); it != m_entries.end(); ++it)
            if (it->second.used < oldest->second.used) oldest = it;
        m_bytes -= std::min(m_bytes, oldest->second.image.byteSize());
        m_entries.erase(oldest);
        ++m_evictions;
    }
}

}  // namespace koma::canvas
