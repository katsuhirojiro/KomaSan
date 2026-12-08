// Koma-San — composited-tile cache implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "canvas/tile_cache.h"

#include <algorithm>
#include <utility>

namespace koma::canvas {

TileCache::TileCache(std::size_t byteBudget) : m_budget(byteBudget) {}

void TileCache::touch(EntryMap::iterator it) {
    m_lru.erase(it->second.lru);
    m_lru.push_front(it->first);
    it->second.lru = m_lru.begin();
}

void TileCache::erase(EntryMap::iterator it) {
    m_bytes -= it->second.pixels.size() + kEntryOverhead;
    m_lru.erase(it->second.lru);
    m_entries.erase(it);
}

const std::vector<std::uint8_t>* TileCache::get(const TileKey& key) {
    auto it = m_entries.find(key);
    if (it == m_entries.end()) {
        ++m_stats.misses;
        return nullptr;
    }
    ++m_stats.hits;
    touch(it);
    return &it->second.pixels;
}

bool TileCache::get(const TileKey& key, const std::vector<std::uint8_t>** pixels,
                    std::uint64_t* revision) {
    auto it = m_entries.find(key);
    if (it == m_entries.end()) {
        ++m_stats.misses;
        if (pixels) *pixels = nullptr;
        if (revision) *revision = 0;
        return false;
    }
    ++m_stats.hits;
    touch(it);
    if (pixels) *pixels = &it->second.pixels;
    if (revision) *revision = it->second.revision;
    return true;
}

void TileCache::put(const TileKey& key, std::vector<std::uint8_t> pixels) {
    auto existing = m_entries.find(key);
    if (existing != m_entries.end()) erase(existing);
    Entry entry;
    entry.pixels = std::move(pixels);
    entry.revision = ++m_nextRevision;
    m_bytes += entry.pixels.size() + kEntryOverhead;
    m_lru.push_front(key);
    entry.lru = m_lru.begin();
    m_entries.emplace(key, std::move(entry));
    ++m_stats.inserts;
    m_stats.peakBytes = std::max(m_stats.peakBytes, m_bytes);
    evictUntilFits();
}

void TileCache::invalidate(const TileKey& key) {
    auto it = m_entries.find(key);
    if (it == m_entries.end()) return;
    erase(it);
    ++m_stats.invalidations;
}

void TileCache::invalidateRect(std::uint32_t pageId, const doc::Rect& canvasRect) {
    if (canvasRect.empty()) return;
    const int tile = doc::RasterImage::kTile;
    const int tx0 = canvasRect.x / tile;
    const int ty0 = canvasRect.y / tile;
    const int tx1 = (canvasRect.right() - 1) / tile;
    const int ty1 = (canvasRect.bottom() - 1) / tile;
    for (int ty = ty0; ty <= ty1; ++ty) {
        for (int tx = tx0; tx <= tx1; ++tx) invalidate({pageId, tx, ty});
    }
}

void TileCache::invalidatePage(std::uint32_t pageId) {
    std::vector<TileKey> doomed;
    for (const auto& entry : m_entries)
        if (entry.first.pageId == pageId) doomed.push_back(entry.first);
    for (const TileKey& key : doomed) invalidate(key);
}

void TileCache::clear() {
    m_entries.clear();
    m_lru.clear();
    m_bytes = 0;
}

void TileCache::setBudget(std::size_t bytes) {
    m_budget = bytes;
    evictUntilFits();
}

void TileCache::evictUntilFits() {
    while (m_bytes > m_budget && !m_entries.empty()) {
        // Least recently used is at the back of the list.
        const TileKey key = m_lru.back();
        auto it = m_entries.find(key);
        if (it == m_entries.end()) {
            m_lru.pop_back();
            continue;
        }
        erase(it);
        ++m_stats.evictions;
    }
}

}  // namespace koma::canvas
