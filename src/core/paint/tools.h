// Koma-San — brush presets (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// A tool is a *behaviour*, not a colour and a radius. The pencil grain is a
// per-pixel coverage modulation, the ink pen is hard-edged with speed taper and
// pressure barely affecting width, the marker is soft, wide, multiply-blended
// and translucent. Those differences are enforced by tests that measure the
// rendered result, so "marker is a round brush in another colour" cannot pass.
#pragma once

#include "doc/layer.h"

#include <cstdint>

namespace koma::paint {

enum class BrushId : std::uint16_t {
    Pencil = 1,
    SketchPencil = 2,
    InkPen = 3,
    Marker = 4,
    Eraser = 5,
    VectorPen = 6,
};

struct BrushSpec {
    BrushId id = BrushId::Pencil;
    const char* name = "Pencil";

    float radiusPx = 2.0f;        //!< at full pressure
    float minRadiusRatio = 0.6f;  //!< radius at zero pressure
    float pressureWidth = 0.5f;   //!< 0..1 share of the radius controlled by pressure
    float pressureAlpha = 0.4f;   //!< 0..1 share of the coverage controlled by pressure
    float hardness = 0.8f;        //!< 0 = fully soft edge, 1 = hard edge
    float spacingRatio = 0.2f;    //!< dab spacing as a fraction of the radius
    float alpha = 0.6f;           //!< per-dab coverage at full pressure
    float grain = 0.0f;           //!< paper grain amplitude, 0..1
    float grainScalePx = 1.0f;    //!< grain cell size
    float speedTaper = 0.0f;      //!< thinning with speed (ink), 0..1
    float taperEndsPx = 0.0f;     //!< entry/exit taper length
    float stabiliseWeight = 0.25f;  //!< default stabiliser, 0 = raw input
    float predictMs = 0.0f;       //!< prediction horizon; 0 = no prediction
    bool eraser = false;
    bool vector = false;
    doc::BlendMode blend = doc::BlendMode::Normal;
};

//! The preset table. Values are deliberately distinct per tool and are covered
//! by behavioural tests (see tests/unit/paint_test.cpp).
BrushSpec brushSpec(BrushId id);

const char* brushName(BrushId id);

//! Smallest spacing the pipeline will use, so a tiny radius cannot make a
//! stroke cost thousands of dabs per pixel.
float effectiveSpacing(const BrushSpec& spec, float radius);

//! Radius for a given pressure, honouring `minRadiusRatio`/`pressureWidth`.
float radiusForPressure(const BrushSpec& spec, float pressure);

//! Coverage for a given pressure.
float alphaForPressure(const BrushSpec& spec, float pressure);

}  // namespace koma::paint
