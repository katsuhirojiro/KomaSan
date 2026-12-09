// Koma-San — displaying vector layers, implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "canvas/vector_render.h"

#include "doc/vector.h"
#include "paint/rasteriser.h"

#include <algorithm>
#include <cmath>

namespace koma::canvas {
namespace {

constexpr int kTile = doc::RasterImage::kTile;

bool tileIntersects(const doc::Rect& bounds, const doc::TileCoord& coord) {
    const doc::Rect tile{coord.x * kTile, coord.y * kTile, kTile, kTile};
    return !doc::intersect(bounds, tile).empty();
}

}  // namespace

int strokesOverTile(const doc::Layer& layer, const doc::TileCoord& coord) {
    int count = 0;
    for (const doc::VectorStroke& stroke : layer.strokes) {
        if (tileIntersects(doc::strokeBounds(stroke), coord)) ++count;
    }
    return count;
}

bool rasteriseVectorTile(const doc::Layer& layer, const doc::TileCoord& coord,
                         std::vector<std::uint8_t>& dst) {
    if (dst.size() != static_cast<std::size_t>(kTile) * kTile * 4) {
        dst.assign(static_cast<std::size_t>(kTile) * kTile * 4, 0);
    }
    const float tileX = static_cast<float>(coord.x * kTile);
    const float tileY = static_cast<float>(coord.y * kTile);
    bool any = false;
    for (const doc::VectorStroke& stroke : layer.strokes) {
        const doc::Rect bounds = doc::strokeBounds(stroke);
        if (!tileIntersects(bounds, coord)) continue;
        // Flatten finer than the dab spacing: a vector stroke is re-rendered at
        // display resolution, so nothing here depends on the zoom it was drawn at.
        const std::vector<doc::VectorPoint> points = doc::flattenStroke(stroke, 0.75f);
        for (const doc::VectorPoint& point : points) {
            const float radius = std::max(0.35f, point.radius);
            const int x0 = std::max(0, static_cast<int>(std::floor(point.x - radius)) - coord.x * kTile);
            const int y0 = std::max(0, static_cast<int>(std::floor(point.y - radius)) - coord.y * kTile);
            const int x1 = std::min(kTile, static_cast<int>(std::ceil(point.x + radius)) + 1 - coord.x * kTile);
            const int y1 = std::min(kTile, static_cast<int>(std::ceil(point.y + radius)) + 1 - coord.y * kTile);
            if (x0 >= x1 || y0 >= y1) continue;
            const float alpha = std::clamp(point.alpha, 0.0f, 1.0f);
            for (int y = y0; y < y1; ++y) {
                for (int x = x0; x < x1; ++x) {
                    const float dx = tileX + static_cast<float>(x) + 0.5f - point.x;
                    const float dy = tileY + static_cast<float>(y) + 0.5f - point.y;
                    const float distance = std::sqrt(dx * dx + dy * dy);
                    const float coverage = koma::paint::dabCoverage(distance, radius, 1.0f);
                    if (coverage <= 0.0f) continue;
                    const int sa = static_cast<int>(std::clamp(coverage * alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
                    if (sa == 0) continue;
                    std::uint8_t* pixel = &dst[(static_cast<std::size_t>(y) * kTile + x) * 4];
                    // Straight-alpha source-over, same rule as the raster blend,
                    // so a vector stroke over a raster layer looks like one canvas.
                    const int da = pixel[3];
                    const int outA = sa + da * (255 - sa) / 255;
                    if (outA <= 0) continue;
                    const auto mix = [&](int src, int dstv) {
                        return static_cast<std::uint8_t>((src * sa + dstv * da * (255 - sa) / 255) / outA);
                    };
                    pixel[0] = mix(kVectorInkR, pixel[0]);
                    pixel[1] = mix(kVectorInkG, pixel[1]);
                    pixel[2] = mix(kVectorInkB, pixel[2]);
                    pixel[3] = static_cast<std::uint8_t>(outA);
                    any = true;
                }
            }
        }
    }
    return any;
}

}  // namespace koma::canvas
