// Koma-San — onion skin evaluation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "onion_skin.h"

#include <algorithm>

namespace koma::anim {

std::vector<OnionFrame> onionFrames(const Scene& scene, int frame,
                                    const OnionSkinSettings& settings) {
    std::vector<OnionFrame> ghosts;
    if (frame < 0) return ghosts;

    const int step = std::max(1, settings.step);
    const int last = std::max(0, scene.rowCount() - 1);

    auto consider = [&](int candidate, int distance) {
        if (candidate < 0 || candidate > last) return;
        auto drawings = visibleAt(scene, candidate);
        if (drawings.empty() && !settings.includeBlank) return;
        // Skip ghosts that would repeat the current frame's drawings.
        if (distance != 0 && !drawings.empty()) {
            const auto current = visibleAt(scene, frame);
            bool same = current.size() == drawings.size();
            for (std::size_t i = 0; same && i < current.size(); ++i)
                same = current[i].drawing == drawings[i].drawing;
            if (same) return;
        }
        ghosts.push_back(OnionFrame{candidate, distance, std::move(drawings)});
    };

    for (int n = 1; n <= settings.before; ++n) consider(frame - n * step, -n);
    for (int n = 1; n <= settings.after; ++n) consider(frame + n * step, n);

    std::stable_sort(ghosts.begin(), ghosts.end(),
                     [](const OnionFrame& a, const OnionFrame& b) {
                         return std::abs(a.distance) < std::abs(b.distance);
                     });
    return ghosts;
}

}  // namespace koma::anim
