// Koma-San — playback and exposure evaluation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "playback.h"

#include <algorithm>

namespace koma::anim {

std::vector<ExposedDrawing> visibleAt(const Scene& scene, int frame) {
    std::vector<ExposedDrawing> result;
    if (frame < 0) return result;

    result.reserve(static_cast<std::size_t>(std::max(0, scene.levelCount())));
    for (int index = 0; index < scene.levelCount(); ++index) {
        const Level* level = scene.levelAt(index);
        if (!level || !level->visible) continue;
        if (frame >= level->rowCount()) continue;
        const Exposure& cell = level->cell(frame);
        if (cell.empty()) continue;
        ExposedDrawing exposed;
        exposed.levelIndex = index;
        exposed.drawing = cell.drawing;
        exposed.levelRef = cell.level;
        result.push_back(exposed);
    }
    return result;
}

bool isBlankFrame(const Scene& scene, int frame) {
    return visibleAt(scene, frame).empty();
}

int advanceFrame(const Scene& scene, const PlaybackState& state, int frame) {
    const int begin = std::max(0, state.rangeStart);
    const int end = std::max(begin, state.effectiveEnd(scene));
    const int increment = std::max(1, state.step);

    int next = frame + increment;
    if (next > end) next = begin + ((next - begin) % std::max(1, end - begin + 1));
    if (next < begin) next = begin;
    return next;
}

double frameDurationMs(const Scene& scene) {
    const double fps = scene.fps.value();
    if (fps <= 0.0) return 0.0;
    return 1000.0 / fps;
}

}  // namespace koma::anim
