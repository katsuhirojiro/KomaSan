// Koma-San — layers (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// One Layer type serves illustration and storyboard: the kind decides which
// payload is live. A template layer is a raster layer with `locked` set and its
// source marked, which is exactly how a storyboard's imported reference image
// behaves on every page — one representation, no parallel model.
#pragma once

#include "doc/image.h"
#include "doc/vector.h"

#include <cstdint>
#include <string>
#include <vector>

namespace koma::doc {

enum class LayerKind : std::uint8_t {
    Raster = 0,
    Vector = 1,
    Template = 2,  //!< imported reference image; locked by construction
};

enum class BlendMode : std::uint8_t {
    Normal = 0,
    Multiply = 1,  //!< shading tools and markers
};

struct Layer {
    std::uint32_t id = 0;
    std::string name;
    LayerKind kind = LayerKind::Raster;
    BlendMode blend = BlendMode::Normal;
    float opacity = 1.0f;
    bool visible = true;
    bool locked = false;

    RasterImage raster;               // Raster / Template payload
    std::vector<VectorStroke> strokes;  // Vector payload

    bool isVector() const { return kind == LayerKind::Vector; }
    bool isTemplate() const { return kind == LayerKind::Template; }

    //! Template layers are locked for editing but still visible and saveable.
    void makeTemplate() {
        kind = LayerKind::Template;
        locked = true;
        if (name.empty()) name = "Template";
    }
};

}  // namespace koma::doc
