// Koma-San — brush presets implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "paint/tools.h"

#include <algorithm>

namespace koma::paint {

BrushSpec brushSpec(BrushId id) {
    BrushSpec spec;
    spec.id = id;
    switch (id) {
    case BrushId::Pencil:
        // Graphite: narrow, slightly translucent, grainy, pressure mostly
        // controls darkness rather than width.
        spec.name = "Pencil";
        spec.radiusPx = 1.6f;
        spec.minRadiusRatio = 0.55f;
        spec.pressureWidth = 0.35f;
        spec.pressureAlpha = 0.75f;
        spec.hardness = 0.72f;
        spec.spacingRatio = 0.25f;
        spec.alpha = 0.55f;
        spec.grain = 0.45f;
        spec.grainScalePx = 1.0f;
        spec.speedTaper = 0.10f;
        spec.taperEndsPx = 0.0f;
        spec.stabiliseWeight = 0.25f;
        spec.predictMs = 0.0f;
        // Graphite has an edge, but a pencil is barely ever laid flat.
        spec.tiltWidth = 0.30f;
        break;
    case BrushId::SketchPencil:
        // Softer, wider, heavier grain, more taper: construction drawing.
        spec.name = "Sketch pencil";
        spec.radiusPx = 2.8f;
        spec.minRadiusRatio = 0.45f;
        spec.pressureWidth = 0.75f;
        spec.pressureAlpha = 0.65f;
        spec.hardness = 0.55f;
        spec.spacingRatio = 0.18f;
        spec.alpha = 0.40f;
        spec.grain = 0.65f;
        spec.grainScalePx = 1.6f;
        spec.speedTaper = 0.18f;
        spec.taperEndsPx = 6.0f;
        spec.stabiliseWeight = 0.35f;
        spec.predictMs = 4.0f;
        // Construction drawing is done with the pencil on its side: the widest
        // tilt response of any tool, so shading and blocking read differently
        // from a line.
        spec.tiltWidth = 0.90f;
        break;
    case BrushId::InkPen:
        // Ink: hard edge, near-opaque, width barely moves with pressure, speed
        // thins it slightly and both ends taper — a controlled line.
        spec.name = "Ink pen";
        spec.radiusPx = 2.2f;
        spec.minRadiusRatio = 0.85f;
        spec.pressureWidth = 0.22f;
        spec.pressureAlpha = 0.10f;
        spec.hardness = 1.0f;
        spec.spacingRatio = 0.12f;
        spec.alpha = 1.0f;
        spec.grain = 0.0f;
        spec.grainScalePx = 1.0f;
        spec.speedTaper = 0.22f;
        spec.taperEndsPx = 14.0f;
        spec.stabiliseWeight = 0.15f;
        spec.predictMs = 8.0f;
        break;
    case BrushId::Marker:
        // Marker: wide, translucent, multiply blend, flat tip: overlapping dabs
        // build up shading instead of turning opaque in one pass.
        spec.name = "Marker";
        spec.radiusPx = 9.0f;
        spec.minRadiusRatio = 0.90f;
        spec.pressureWidth = 0.15f;
        spec.pressureAlpha = 0.05f;
        spec.hardness = 0.95f;
        spec.spacingRatio = 0.15f;
        spec.alpha = 0.28f;
        spec.grain = 0.05f;
        spec.grainScalePx = 2.0f;
        spec.speedTaper = 0.0f;
        spec.taperEndsPx = 0.0f;
        spec.stabiliseWeight = 0.20f;
        spec.predictMs = 6.0f;
        spec.blend = doc::BlendMode::Multiply;
        // A marker is a chisel: turn it and the stroke changes width.
        spec.tiltWidth = 0.60f;
        break;
    case BrushId::Eraser:
        // Eraser: hard round, removes coverage rather than painting white.
        spec.name = "Eraser";
        spec.radiusPx = 12.0f;
        spec.minRadiusRatio = 0.80f;
        spec.pressureWidth = 0.40f;
        spec.pressureAlpha = 0.0f;
        spec.hardness = 0.90f;
        spec.spacingRatio = 0.20f;
        spec.alpha = 1.0f;
        spec.grain = 0.0f;
        spec.grainScalePx = 1.0f;
        spec.speedTaper = 0.0f;
        spec.taperEndsPx = 0.0f;
        spec.stabiliseWeight = 0.30f;
        spec.predictMs = 0.0f;
        spec.eraser = true;
        break;
    case BrushId::TechnicalPen:
        // Ruling pen: pressure does almost nothing, the edge is hard, the density
        // is uniform and there is no taper. A technical line is supposed to look
        // drawn with a tool that cannot vary, which is the point of the tool.
        spec.name = "Technical pen";
        spec.radiusPx = 1.3f;
        spec.minRadiusRatio = 0.97f;
        spec.pressureWidth = 0.05f;
        spec.pressureAlpha = 0.0f;
        spec.hardness = 1.0f;
        spec.spacingRatio = 0.10f;
        spec.alpha = 1.0f;
        spec.grain = 0.0f;
        spec.grainScalePx = 1.0f;
        spec.speedTaper = 0.0f;
        spec.taperEndsPx = 0.0f;
        spec.stabiliseWeight = 0.10f;
        spec.predictMs = 4.0f;
        // A ruling pen's nib points at the paper: tilt must change nothing.
        spec.tiltWidth = 0.0f;
        break;
    case BrushId::Shading:
        // Shading: wide, soft, very translucent, multiply, and slow to build up.
        // Ten passes over the same area should read as ten passes, not as one
        // black mark - which is exactly what a wide ink brush would do.
        spec.name = "Shading";
        spec.radiusPx = 14.0f;
        spec.minRadiusRatio = 0.60f;
        spec.pressureWidth = 0.55f;
        spec.pressureAlpha = 0.70f;
        spec.hardness = 0.15f;
        spec.spacingRatio = 0.12f;
        spec.alpha = 0.10f;
        spec.grain = 0.25f;
        spec.grainScalePx = 2.4f;
        spec.speedTaper = 0.0f;
        spec.taperEndsPx = 0.0f;
        spec.stabiliseWeight = 0.30f;
        spec.predictMs = 6.0f;
        spec.blend = doc::BlendMode::Multiply;
        // Broad side-of-the-lead shading is the whole point of the tool.
        spec.tiltWidth = 0.75f;
        break;
    case BrushId::VectorPen:
        // Same curve mathematics as ink, but the stroke stays editable: fewer
        // samples, no grain, tight spacing is not needed because it is
        // re-flattened at display zoom.
        spec.name = "Vector pen";
        spec.radiusPx = 2.4f;
        spec.minRadiusRatio = 0.70f;
        spec.pressureWidth = 0.45f;
        spec.pressureAlpha = 0.0f;
        spec.hardness = 1.0f;
        spec.spacingRatio = 0.35f;
        spec.alpha = 1.0f;
        spec.grain = 0.0f;
        spec.grainScalePx = 1.0f;
        spec.speedTaper = 0.05f;
        spec.taperEndsPx = 10.0f;
        spec.stabiliseWeight = 0.20f;
        spec.predictMs = 6.0f;
        spec.vector = true;
        break;
    }
    return spec;
}

const char* brushName(BrushId id) { return brushSpec(id).name; }

namespace {
constexpr BrushId kToolOrder[] = {BrushId::Pencil,   BrushId::SketchPencil, BrushId::InkPen,
                                  BrushId::TechnicalPen, BrushId::Marker,   BrushId::Shading,
                                  BrushId::Eraser,   BrushId::VectorPen};
}  // namespace

int brushCount() { return static_cast<int>(sizeof(kToolOrder) / sizeof(kToolOrder[0])); }

BrushId brushAt(int index) {
    if (index < 0 || index >= brushCount()) return kToolOrder[0];
    return kToolOrder[index];
}

int brushIndexOf(BrushId id) {
    for (int i = 0; i < brushCount(); ++i) {
        if (kToolOrder[i] == id) return i;
    }
    return 0;
}

float effectiveSpacing(const BrushSpec& spec, float radius) {
    const float spacing = radius * std::max(0.05f, spec.spacingRatio);
    return std::max(0.35f, spacing);
}

float radiusForPressure(const BrushSpec& spec, float pressure) {
    const float p = std::clamp(pressure, 0.0f, 1.0f);
    const float ratio = spec.minRadiusRatio + (1.0f - spec.minRadiusRatio) * p;
    const float shaped = 1.0f + (ratio - 1.0f) * std::clamp(spec.pressureWidth, 0.0f, 1.0f);
    return std::max(0.25f, spec.radiusPx * shaped);
}

float alphaForPressure(const BrushSpec& spec, float pressure) {
    const float p = std::clamp(pressure, 0.0f, 1.0f);
    const float shaped = 1.0f + (p - 1.0f) * std::clamp(spec.pressureAlpha, 0.0f, 1.0f);
    return std::clamp(spec.alpha * shaped, 0.0f, 1.0f);
}

}  // namespace koma::paint
