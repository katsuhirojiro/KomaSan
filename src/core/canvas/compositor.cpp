// Koma-San — layer compositing implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "canvas/compositor.h"

#include "canvas/vector_render.h"

#include <algorithm>

namespace koma::canvas {
namespace {

//! Straight-alpha source-over of one pixel (dst = dst over src order: src on top).
void blendPixel(std::uint8_t* dst, std::uint8_t sr, std::uint8_t sg, std::uint8_t sb,
                std::uint8_t sa, doc::BlendMode mode) {
    if (sa == 0) return;
    const int da = dst[3];
    if (mode == doc::BlendMode::Multiply && da != 0) {
        // Multiply against the backdrop, then source-over the result. Where the
        // backdrop is transparent there is nothing to multiply with, so the
        // source passes through unchanged - which is what a marker over paper
        // and a marker over another marker both look like.
        sr = static_cast<std::uint8_t>(sr * dst[0] / 255);
        sg = static_cast<std::uint8_t>(sg * dst[1] / 255);
        sb = static_cast<std::uint8_t>(sb * dst[2] / 255);
    }
    if (sa == 255 && (da == 255 || da == 0)) {
        dst[0] = sr;
        dst[1] = sg;
        dst[2] = sb;
        dst[3] = 255;
        return;
    }
    const int outA = sa + da * (255 - sa) / 255;
    if (outA == 0) {
        dst[0] = dst[1] = dst[2] = dst[3] = 0;
        return;
    }
    const auto mix = [&](int s, int d) {
        return static_cast<std::uint8_t>((s * sa + d * da * (255 - sa) / 255) / outA);
    };
    dst[0] = mix(sr, dst[0]);
    dst[1] = mix(sg, dst[1]);
    dst[2] = mix(sb, dst[2]);
    dst[3] = static_cast<std::uint8_t>(outA);
}

}  // namespace

void Compositor::blend(std::vector<std::uint8_t>& dst, const std::vector<std::uint8_t>& source,
                       std::uint8_t alphaScale, doc::BlendMode mode) {
    if (source.size() != kTileBytes || dst.size() != kTileBytes || alphaScale == 0) return;
    for (std::size_t i = 0; i < kTileBytes; i += 4) {
        const std::uint8_t a = source[i + 3];
        if (a == 0) continue;
        const std::uint8_t scaled =
            alphaScale == 255 ? a : static_cast<std::uint8_t>(a * alphaScale / 255);
        if (scaled == 0) continue;
        blendPixel(&dst[i], source[i], source[i + 1], source[i + 2], scaled, mode);
    }
}

CompositeTile Compositor::tile(const doc::Document& document, const doc::Page& page,
                               const doc::TileCoord& coord) {
    CompositeTile result;
    result.pixels.assign(kTileBytes, 0);
    for (const doc::Layer& layer : page.layers) {
        if (!layer.visible || layer.opacity <= 0.0f) continue;
        const std::uint8_t alphaScale = static_cast<std::uint8_t>(
            std::clamp(layer.opacity, 0.0f, 1.0f) * 255.0f + 0.5f);
        if (alphaScale == 0) continue;
        // Vector layers are flattened into the tile on demand: the display path
        // stays one path, and a stroke is re-rendered at the zoom in use instead
        // of being a bitmap fixed at the zoom it was drawn at.
        if (layer.isVector()) {
            std::vector<std::uint8_t> flattened(kTileBytes, 0);
            if (rasteriseVectorTile(layer, coord, flattened)) {
                blend(result.pixels, flattened, alphaScale, layer.blend);
            }
            continue;
        }
        // Template layers show their shared asset; everything else shows its own
        // content. This is the only place the difference is resolved.
        const doc::RasterImage* image = &layer.raster;
        if (layer.isTemplate()) {
            const doc::Asset* asset = document.assetById(layer.templateAssetId);
            if (!asset) continue;
            image = &asset->image;
        }
        if (!image->hasTile(coord)) continue;
        blend(result.pixels, image->tile(coord), alphaScale, layer.blend);
    }
    for (std::size_t i = 3; i < result.pixels.size(); i += 4) {
        if (result.pixels[i] != 0) {
            result.hasInk = true;
            break;
        }
    }
    return result;
}

}  // namespace koma::canvas
