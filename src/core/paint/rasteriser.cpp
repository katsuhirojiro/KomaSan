// Koma-San — dab rasterisation implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "paint/rasteriser.h"

#include <algorithm>
#include <cmath>

namespace koma::paint {
namespace {

//! The largest reach a single dab may cover, in pixels. The UI offers 128; this is
//! the ceiling that keeps a hostile or corrupted value from asking for a dab wider
//! than any document a person draws on.
constexpr float kMaxDabRadiusPx = 4096.0f;

float smoothStep(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

//! Grain: a deterministic per-pixel thinning of coverage. This is the difference
//! between graphite and a grey pen: paper shows through in a fixed pattern.
float grainFactor(const BrushSpec& spec, const Dab& dab, int x, int y) {
    if (spec.grain <= 0.0f) return 1.0f;
    const int cell = std::max(1, static_cast<int>(spec.grainScalePx));
    const std::uint32_t noise = geom::hash2d(x / cell, y / cell, dab.seed);
    const float n = static_cast<float>(noise & 0xffffu) / 65535.0f;
    // Mostly one, with holes: grain removes coverage, it never adds.
    return 1.0f - spec.grain * n * n;
}

}  // namespace

doc::Rect dabBounds(const Dab& dab) {
    // A dab that is not a place has no bounds. Without this, a NaN radius reaches
    // std::ceil and is cast to int — undefined behaviour that on ARM gives INT_MIN,
    // and `INT_MIN * 2 + 1` overflows again. The rectangle that comes out of that is
    // arbitrary: one dab can become a whole-page loop or a write outside the image.
    // The clamp is the same ceiling the UI uses, so a valid dab is never affected.
    if (!std::isfinite(dab.x) || !std::isfinite(dab.y)) return {};
    const float stretch = std::isfinite(dab.stretch) ? std::max(1.0f, dab.stretch) : 1.0f;
    const float radius = std::isfinite(dab.radius) ? std::clamp(dab.radius, 0.0f, kMaxDabRadiusPx)
                                                   : 0.0f;
    // A chisel's long axis is `stretch` times the radius: the bound is the long
    // axis in every direction, so the ellipse is always fully covered.
    const float reach = std::min(radius * stretch, kMaxDabRadiusPx);
    const int r = static_cast<int>(std::ceil(reach)) + 1;
    return {static_cast<int>(std::floor(dab.x)) - r, static_cast<int>(std::floor(dab.y)) - r,
            r * 2 + 1, r * 2 + 1};
}

namespace {

//! Distance in the dab's own space: the ellipse of a chisel tip becomes a circle
//! of the same radius, so one coverage function serves both shapes. Area is kept,
//! so tilt changes the shape of the mark and not how much ink it lays down.
inline float dabDistance(float dx, float dy, const Dab& dab) {
    const float stretch = dab.stretch;
    if (!(stretch > 1.0001f)) return std::sqrt(dx * dx + dy * dy);
    const float c = std::cos(dab.azimuth);
    const float s = std::sin(dab.azimuth);
    const float along = dx * c + dy * s;
    const float across = -dx * s + dy * c;
    return std::sqrt((along / stretch) * (along / stretch) +
                     (across * stretch) * (across * stretch));
}

}  // namespace

float dabCoverage(float distancePx, float radiusPx, float hardness) {
    if (radiusPx <= 0.0f) return 0.0f;
    const float inner = std::clamp(hardness, 0.0f, 1.0f) * radiusPx;
    if (distancePx <= inner) return 1.0f;
    if (distancePx >= radiusPx) return 0.0f;
    const float span = radiusPx - inner;
    if (span <= 0.0f) return 0.0f;
    return smoothStep(1.0f - (distancePx - inner) / span);
}

void StrokeMask::resize(int width, int height, int tile) {
    m_width = std::max(0, width);
    m_height = std::max(0, height);
    m_tile = std::max(8, tile);
    m_tiles.clear();
    m_bounds = {};
}

void StrokeMask::clear() {
    m_tiles.clear();
    m_bounds = {};
}

void StrokeMask::clearRect(const doc::Rect& rect) {
    if (rect.empty() || m_tiles.empty()) return;
    const doc::Rect area = doc::intersect(rect, {0, 0, m_width, m_height});
    if (area.empty()) return;
    const int tx0 = area.x / m_tile;
    const int ty0 = area.y / m_tile;
    const int tx1 = (area.right() - 1) / m_tile;
    const int ty1 = (area.bottom() - 1) / m_tile;
    for (int ty = ty0; ty <= ty1; ++ty) {
        for (int tx = tx0; tx <= tx1; ++tx) {
            const doc::TileCoord coord{tx, ty};
            auto it = m_tiles.find(coord);
            if (it == m_tiles.end()) continue;
            for (int y = area.y; y < area.bottom(); ++y) {
                if (y / m_tile != ty) continue;
                for (int x = area.x; x < area.right(); ++x) {
                    if (x / m_tile != tx) continue;
                    it->second[static_cast<std::size_t>((y % m_tile) * m_tile +
                                                        (x % m_tile))] = 0;
                }
            }
        }
    }
    // Bounds are a cheap over-estimate: keeping them wide only costs a repaint.
}

void StrokeMask::addCoverage(int x, int y, std::uint8_t coverage) {
    if (x < 0 || y < 0 || x >= m_width || y >= m_height || coverage == 0) return;
    const doc::TileCoord coord{x / m_tile, y / m_tile};
    auto it = m_tiles.find(coord);
    if (it == m_tiles.end())
        it = m_tiles.emplace(coord, std::vector<std::uint8_t>(
                                        static_cast<std::size_t>(m_tile) * m_tile, 0))
                 .first;
    std::uint8_t& slot =
        it->second[static_cast<std::size_t>((y % m_tile) * m_tile + (x % m_tile))];
    slot = std::max(slot, coverage);
}

void StrokeMask::stamp(const Dab& dab, float hardness) {
    if (m_width <= 0 || m_height <= 0) return;
    const doc::Rect area = doc::intersect(dabBounds(dab), {0, 0, m_width, m_height});
    if (area.empty()) return;
    const float radius = std::max(0.35f, dab.radius);
    for (int y = area.y; y < area.bottom(); ++y) {
        for (int x = area.x; x < area.right(); ++x) {
            const float dx = static_cast<float>(x) + 0.5f - dab.x;
            const float dy = static_cast<float>(y) + 0.5f - dab.y;
            const float distance = dabDistance(dx, dy, dab);
            const float coverage = dabCoverage(distance, radius, hardness);
            if (!(coverage > 0.0f)) continue;   // NaN is not coverage
            const auto value = static_cast<std::uint8_t>(
                std::clamp(coverage * dab.alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
            addCoverage(x, y, value);
        }
    }
    m_bounds = doc::unite(m_bounds, area);
}

std::uint8_t StrokeMask::at(int x, int y) const {
    if (x < 0 || y < 0 || x >= m_width || y >= m_height) return 0;
    const doc::TileCoord coord{x / m_tile, y / m_tile};
    const auto it = m_tiles.find(coord);
    if (it == m_tiles.end()) return 0;
    return it->second[static_cast<std::size_t>((y % m_tile) * m_tile + (x % m_tile))];
}

void rasteriseDab(doc::RasterImage& target, const Dab& dab, const BrushSpec& spec,
                  doc::Rgba colour, doc::TileRecorder* recorder) {
    const doc::Rect area = doc::intersect(dabBounds(dab), target.bounds());
    if (area.empty()) return;
    if (recorder) recorder->capture(area);
    const float radius = std::max(0.35f, dab.radius);
    for (int y = area.y; y < area.bottom(); ++y) {
        for (int x = area.x; x < area.right(); ++x) {
            const float dx = static_cast<float>(x) + 0.5f - dab.x;
            const float dy = static_cast<float>(y) + 0.5f - dab.y;
            const float distance = dabDistance(dx, dy, dab);
            float coverage = dabCoverage(distance, radius, spec.hardness);
            if (!(coverage > 0.0f)) continue;   // NaN is not coverage
            coverage *= grainFactor(spec, dab, x, y);
            if (spec.eraser) {
                doc::Rgba pixel = target.pixel(x, y);
                pixel.a = static_cast<std::uint8_t>(pixel.a * (1.0f - coverage * dab.alpha) + 0.5f);
                target.setPixel(x, y, pixel);
            } else {
                const auto alpha = static_cast<std::uint8_t>(
                    std::clamp(coverage * dab.alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
                doc::Rgba paint = colour;
                paint.a = alpha;
                if (spec.blend == doc::BlendMode::Multiply) {
                    doc::Rgba dst = target.pixel(x, y);
                    paint.r = static_cast<std::uint8_t>(paint.r * dst.r / 255);
                    paint.g = static_cast<std::uint8_t>(paint.g * dst.g / 255);
                    paint.b = static_cast<std::uint8_t>(paint.b * dst.b / 255);
                }
                target.blendPixel(x, y, paint);
            }
        }
    }
    target.markDirty(area);
}

void compositeMask(doc::RasterImage& target, const StrokeMask& mask,
                   const doc::Rect& region, doc::Rgba colour, const BrushSpec& spec,
                   std::uint32_t grainSeed, doc::TileRecorder* recorder) {
    const doc::Rect area = doc::intersect(region, target.bounds());
    if (area.empty()) return;
    if (recorder) recorder->capture(area);
    for (int y = area.y; y < area.bottom(); ++y) {
        for (int x = area.x; x < area.right(); ++x) {
            const std::uint8_t coverage = mask.at(x, y);
            if (coverage == 0) continue;
            Dab grainProbe;
            grainProbe.x = static_cast<float>(x);
            grainProbe.y = static_cast<float>(y);
            grainProbe.seed = grainSeed;
            const float grain = grainFactor(spec, grainProbe, x, y);
            const auto alpha = static_cast<std::uint8_t>(
                std::clamp(static_cast<float>(coverage) / 255.0f * grain, 0.0f, 1.0f) * 255.0f +
                0.5f);
            if (alpha == 0) continue;
            doc::Rgba paint = colour;
            paint.a = alpha;
            if (spec.blend == doc::BlendMode::Multiply) {
                const doc::Rgba dst = target.pixel(x, y);
                paint.r = static_cast<std::uint8_t>(paint.r * dst.r / 255);
                paint.g = static_cast<std::uint8_t>(paint.g * dst.g / 255);
                paint.b = static_cast<std::uint8_t>(paint.b * dst.b / 255);
            }
            target.blendPixel(x, y, paint);
        }
    }
    target.markDirty(area);
}

void eraseWithMask(doc::RasterImage& target, const StrokeMask& mask,
                   const doc::Rect& region, const BrushSpec& spec,
                   doc::TileRecorder* recorder) {
    (void)spec;
    const doc::Rect area = doc::intersect(region, target.bounds());
    if (area.empty()) return;
    if (recorder) recorder->capture(area);
    for (int y = area.y; y < area.bottom(); ++y) {
        for (int x = area.x; x < area.right(); ++x) {
            const std::uint8_t coverage = mask.at(x, y);
            if (coverage == 0) continue;
            doc::Rgba pixel = target.pixel(x, y);
            if (pixel.a == 0) continue;
            const float keep = 1.0f - static_cast<float>(coverage) / 255.0f;
            pixel.a = static_cast<std::uint8_t>(pixel.a * keep + 0.5f);
            target.setPixel(x, y, pixel);
        }
    }
    // Erasing everything must release the tiles, not leave blank ones behind.
    target.pruneBlankTiles(area);
    target.markDirty(area);
}

}  // namespace koma::paint
