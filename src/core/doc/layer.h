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

    //! Template payload: an id into `Document::assets`, not a copy of the
    //! pixels. A storyboard with 40 pages therefore holds the imported
    //! reference image once, in memory and in the file. 0 means "not a
    //! template"; Template layers must have a live id (validated).
    std::uint32_t templateAssetId = 0;

    RasterImage raster;                 // Raster payload; empty for Template
    std::vector<VectorStroke> strokes;  // Vector payload

    bool isVector() const { return kind == LayerKind::Vector; }
    bool isTemplate() const { return kind == LayerKind::Template; }

    //! Makes this a locked template showing the document asset `assetId`.
    //! The layer owns no pixels of its own afterwards.
    bool attachTemplate(std::uint32_t assetId) {
        if (assetId == 0) return false;
        kind = LayerKind::Template;
        locked = true;
        templateAssetId = assetId;
        raster = RasterImage{};
        strokes.clear();
        if (name.empty()) name = "Template";
        return true;
    }
};

}  // namespace koma::doc
