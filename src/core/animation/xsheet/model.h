// Koma-San — X-sheet document model (authoritative exposure data).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Qt-free by construction (ADR-0006, ADR-0011). One level is one contiguous
// row-indexed exposure vector; see docs/architecture/14 §1.
#pragma once

#include "cell_range.h"
#include "types.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace koma::anim {

//! Artwork identity. Artwork itself lives outside the X-sheet engine (koma-doc);
//! the sheet only needs a stable id and a display number.
//!
//! Deliberately has **no name member**: measured on a 480 000-drawing document,
//! a `std::string` per drawing was 15 MB of the registry for a value that is
//! almost always derived from the number (docs 14 §8a finding 4). Explicit
//! renames live in `Level::drawingNames`, which stays empty for normal use.
struct Drawing {
    DrawingId id = 0;
    DrawingNumber number{};
};

//! Name to show for a drawing: the explicit rename if there is one, otherwise
//! the drawing number string ("1", "1a", ...).
std::string displayName(const Drawing& drawing, const std::string& override_ = {});

//! One column of the X-sheet.
struct Level {
    LevelId id = 0;
    std::string name;
    LevelKind kind = LevelKind::Drawing;
    bool visible = true;
    bool locked = false;
    float opacity = 1.0f;

    std::vector<Exposure> sheet;               //!< row-indexed, 8 bytes per row
    //! Registry, **sorted by id**, so `findDrawing` is a branch-friendly binary
    //! search instead of a hash map (measured: the map cost ~40 B per drawing
    //! and dominated lookup cache misses; docs 14 §8a).
    std::vector<Drawing> drawings;
    //! Ids in the same order as `drawings`. Searching 4-byte keys keeps the
    //! binary search inside ~20 KB per column instead of touching a 48-byte
    //! `Drawing` per step (measured: 760 ns -> see docs 14 §8a).
    std::vector<DrawingId> drawingIds;
    //! Explicit renames only (sparse: usually empty).
    std::unordered_map<DrawingId, std::string> drawingNames;

    int rowCount() const { return static_cast<int>(sheet.size()); }

    //! Row lookup. Out-of-range reads return a blank exposure; writes must go
    //! through operations, which keep the sheet sized explicitly.
    const Exposure& cell(int row) const;

    //! Last row holding a drawing, or -1. Cached by the owner of the cache
    //! (see docs/architecture/14 §2); recompute with this function.
    int lastDrawnRow() const;

    const Drawing* findDrawing(DrawingId id) const;
    const Drawing* findDrawingByNumber(const DrawingNumber& number) const;

    //! Lookup with a caller-held hint, for scans whose ids are mostly ascending
    //! (validation, playback of a column). O(1) amortised on that pattern.
    const Drawing* findDrawingNear(DrawingId id, std::size_t& hint) const;
    //! Index of `id`, or `drawings.size()` when absent.
    std::size_t drawingIndex(DrawingId id) const;

    //! Register a drawing, keeping the registry sorted by id. The caller owns
    //! identity allocation.
    void addDrawing(Drawing drawing);
    bool removeDrawing(DrawingId id);

    //! Explicit name override; an empty string removes it.
    void setDrawingName(DrawingId id, std::string name);
    std::string drawingName(DrawingId id) const;
    std::string displayNameOf(DrawingId id) const;

    //! Highest drawing number in use (drives the next blank drawing number).
    int maxDrawingNumber() const;
};

struct Scene {
    Rational fps{24, 1};
    std::vector<Level> levels;

    LevelId nextLevelId = 1;
    DrawingId nextDrawingId = 1;

    int levelCount() const { return static_cast<int>(levels.size()); }

    //! Sheet length: OpenToonz derives it from the longest column; so do we.
    int rowCount() const { return maxRows(); }
    int maxRows() const;

    Level* levelAt(int index);
    const Level* levelAt(int index) const;

    Level* levelById(LevelId id);
    const Level* levelById(LevelId id) const;
    int levelIndexOf(LevelId id) const;

    //! Add a level at `index` (clamped). Returns its index.
    int addLevel(Level level, int index = -1);
    bool removeLevel(int index);
    bool moveLevel(int from, int to);

    //! Allocate the next DrawingId for a level's registry.
    DrawingId allocateDrawingId() { return nextDrawingId++; }
    LevelId allocateLevelId() { return nextLevelId++; }
};

//! Structural validation. Called after every operation in debug builds and by
//! the round-trip tests (docs/architecture/15 §4).
struct ValidationResult {
    bool ok = true;
    std::vector<std::string> problems;

    void fail(std::string problem) {
        ok = false;
        problems.push_back(std::move(problem));
    }
};

ValidationResult validate(const Scene& scene);

//! Small helpers shared by operations and tests.
inline bool isBlank(const Exposure& e) { return e.empty(); }

inline Exposure makeBlank() { return Exposure::blank(); }

inline Exposure makeRef(int levelIndex, DrawingId drawing,
                        LevelKind kind = LevelKind::Drawing) {
    return Exposure::ref(static_cast<std::uint16_t>(levelIndex), drawing, kind);
}

}  // namespace koma::anim
