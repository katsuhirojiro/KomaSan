// Koma-San — composited-tile cache (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The canvas draws a *composite* of the visible layers, not the raw layer
// tiles. Compositing is the expensive part, so the result is cached per tile and
// invalidated only where the document changed. A stroke therefore rebuilds the
// handful of tiles it touched; panning reuses everything still in memory; and a
// memory budget evicts least-recently-used tiles instead of growing until the
// tablet swaps.
#pragma once

#include "doc/image.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <vector>

namespace koma::canvas {

struct TileKey {
    std::uint32_t pageId = 0;
    int x = 0;
    int y = 0;

    bool operator<(const TileKey& other) const {
        if (pageId != other.pageId) return pageId < other.pageId;
        if (y != other.y) return y < other.y;
        return x < other.x;
    }
    bool operator==(const TileKey& other) const {
        return pageId == other.pageId && x == other.x && y == other.y;
    }
};

struct CacheStats {
    std::size_t hits = 0;
    std::size_t misses = 0;
    std::size_t inserts = 0;
    std::size_t evictions = 0;
    std::size_t invalidations = 0;
    std::size_t peakBytes = 0;
};

class TileCache {
public:
    static constexpr std::size_t kDefaultBudget = 48u * 1024u * 1024u;
    //! Charged per cached tile on top of its pixels, so a view full of empty
    //! tiles (which are cached as "composited, nothing there") still costs
    //! something honest and the budget bounds the entry count too.
    static constexpr std::size_t kEntryOverhead =
        sizeof(TileKey) + sizeof(std::vector<std::uint8_t>) + 2 * sizeof(void*) + 56;

    explicit TileCache(std::size_t byteBudget = kDefaultBudget);

    //! Returns the cached pixels (64x64 straight RGBA) or null on a miss.
    //! A hit refreshes the entry's recency.
    const std::vector<std::uint8_t>* get(const TileKey& key);

    //! Same lookup, also reporting the entry's revision (bumped whenever the
    //! tile is recomposited) so a display layer can tell whether its texture is
    //! still current without hashing pixels.
    bool get(const TileKey& key, const std::vector<std::uint8_t>** pixels,
             std::uint64_t* revision);

    //! `pixels` may be empty: that records "this tile has been composited and
    //! there is nothing on it", which is what stops every frame from
    //! recompositing a blank canvas.
    void put(const TileKey& key, std::vector<std::uint8_t> pixels);
    void invalidate(const TileKey& key);
    //! Drops every cached tile of `pageId` that intersects `canvasRect`.
    void invalidateRect(std::uint32_t pageId, const doc::Rect& canvasRect);
    void invalidatePage(std::uint32_t pageId);
    void clear();

    std::size_t bytes() const { return m_bytes; }
    std::size_t tileCount() const { return m_entries.size(); }
    std::size_t budget() const { return m_budget; }
    void setBudget(std::size_t bytes);

    const CacheStats& stats() const { return m_stats; }
    void resetStats() { m_stats = CacheStats{}; m_stats.peakBytes = m_bytes; }

private:
    struct Entry {
        std::vector<std::uint8_t> pixels;
        std::list<TileKey>::iterator lru;
        std::uint64_t revision = 0;
    };
    using EntryMap = std::map<TileKey, Entry>;

    void evictUntilFits();
    void touch(EntryMap::iterator it);
    void erase(EntryMap::iterator it);

    EntryMap m_entries;
    std::list<TileKey> m_lru;  //!< front = most recently used
    std::size_t m_budget = kDefaultBudget;
    std::size_t m_bytes = 0;
    std::uint64_t m_nextRevision = 0;
    CacheStats m_stats;
};

}  // namespace koma::canvas
