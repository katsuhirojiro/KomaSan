// Koma-San — playback and exposure evaluation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// One evaluation function is shared by the canvas, onion skin, X-sheet preview
// and future export, so they cannot disagree (docs/architecture/05 §3.2).
#pragma once

#include "model.h"

#include <cstdint>
#include <vector>

namespace koma::anim {

struct ExposedDrawing {
    int levelIndex = 0;
    DrawingId drawing = 0;
    std::uint16_t levelRef = 0;
};

//! Drawings visible at `frame`, back-to-front. Pure: no caching, no mutation.
std::vector<ExposedDrawing> visibleAt(const Scene& scene, int frame);

//! True when the frame holds no drawing on any visible level (blank frame).
bool isBlankFrame(const Scene& scene, int frame);

//! Playback state: current frame + play range. Frame-based, fps lives in Scene.
struct PlaybackState {
    int frame = 0;
    int rangeStart = 0;
    int rangeEnd = 0;   //!< inclusive; -1 means "to the end of the scene"
    int step = 1;       //!< play every n-th frame (OpenToonz play range step)

    int effectiveEnd(const Scene& scene) const {
        const int last = std::max(0, scene.rowCount() - 1);
        return rangeEnd < 0 ? last : std::min(rangeEnd, last);
    }
};

//! Advance one playback step, wrapping inside the play range.
int advanceFrame(const Scene& scene, const PlaybackState& state, int frame);

//! Milliseconds per frame at the scene frame rate (0 fps guarded).
double frameDurationMs(const Scene& scene);

}  // namespace koma::anim
