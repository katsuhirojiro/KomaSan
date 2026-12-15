// Koma-San — onion skin evaluation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// OpenToonz computes onion skin inside the viewer from the x-sheet exposure at
// a frame (onionskinmask.cpp). Koma-San keeps the *rule* in the core so the
// canvas, the X-sheet's onion indicators and future export share one answer.
#pragma once

#include "model.h"
#include "playback.h"

#include <vector>

namespace koma::anim {

struct OnionSkinSettings {
    int before = 2;        //!< previous drawings shown (0 disables)
    int after = 1;         //!< following drawings shown
    int step = 1;          //!< skip frames between ghosts
    bool colorize = true;  //!< tint previous blue / following red
    bool includeBlank = false;
};

struct OnionFrame {
    int frame = -1;
    int distance = 0;  //!< signed: < 0 previous, > 0 following
    std::vector<ExposedDrawing> drawings;
};

//! Ghost frames around `frame`, nearest first, excluding `frame` itself.
//! Frames with no exposure are skipped unless `includeBlank`.
std::vector<OnionFrame> onionFrames(const Scene& scene, int frame,
                                    const OnionSkinSettings& settings);

}  // namespace koma::anim
