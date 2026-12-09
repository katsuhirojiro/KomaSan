// Koma-San — drawing thumbnails (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The X-sheet shows a preview of each drawing without loading the drawing. A
// thumbnail is the page's *composite*, produced by the same `Compositor` the
// canvas uses (docs 19 §4) at a small size, so there is one rendering path and
// nothing here can disagree with what the canvas shows.
//
// Three rules keep it cheap enough to run while an artist scrolls:
//   * sparse: only tiles that hold ink are composited, never the whole page;
//   * cached: a thumbnail is re-rendered only when its page's revision changes,
//     and the cache is bounded by bytes, evicting the least recently used;
//   * the caller owns invalidation. `revision` is passed in, because the owner of
//     the document knows when a page's artwork changed and hashing every tile on
//     every query would cost more than rendering the thumbnail.
#pragma once

#include "doc/document.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace koma::canvas {

//! One straight-alpha RGBA preview.
struct ThumbnailImage {
    int width = 0;
    int height = 0;
    std::uint64_t revision = 0;
    std::vector<std::uint8_t> rgba;  //!< width * height * 4

    std::size_t byteSize() const { return rgba.size(); }
    //! Straight RGBA of one pixel; out-of-range reads are transparent.
    std::uint8_t at(int x, int y, int channel) const;
    //! True when every pixel is the paper colour: a drawing with nothing on it.
    bool blank() const;
};

//! Renders one preview, uncached. `maxWidth`/`maxHeight` bound the long side.
ThumbnailImage renderThumbnail(const doc::Document& document, const doc::Page& page,
                               int maxWidth, int maxHeight);

class ThumbnailCache {
public:
    //! 6 MiB holds roughly 70 previews of 112x158 RGBA; 256 entries stop the
    //! bookkeeping from outgrowing a small one.
    explicit ThumbnailCache(std::size_t byteBudget = 6u * 1024u * 1024u,
                            std::size_t maxEntries = 256);

    //! The preview of `page` at `revision`, rendering it only when the cache has
    //! nothing for that page or holds an older revision. Never returns null for a
    //! page with a positive size.
    const ThumbnailImage* get(const doc::Document& document, const doc::Page& page,
                              std::uint64_t revision, int maxWidth = 112,
                              int maxHeight = 158);

    void forget(std::uint32_t pageId);
    void clear();

    std::size_t byteSize() const { return m_bytes; }
    std::size_t entryCount() const { return m_entries.size(); }
    std::size_t budget() const { return m_budget; }
    void setBudget(std::size_t bytes);
    // Counters, so the tests can claim "cached" and mean it.
    std::size_t hits() const { return m_hits; }
    std::size_t misses() const { return m_misses; }
    std::size_t renders() const { return m_renders; }
    std::size_t evictions() const { return m_evictions; }

private:
    struct Entry {
        ThumbnailImage image;
        std::uint64_t used = 0;
    };
    void evictUntilWithinBudget();

    std::unordered_map<std::uint32_t, Entry> m_entries;
    std::size_t m_budget;
    std::size_t m_maxEntries;
    std::size_t m_bytes = 0;
    std::uint64_t m_clock = 0;
    std::size_t m_hits = 0;
    std::size_t m_misses = 0;
    std::size_t m_renders = 0;
    std::size_t m_evictions = 0;
};

}  // namespace koma::canvas
