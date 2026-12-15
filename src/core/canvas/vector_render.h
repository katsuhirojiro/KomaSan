// Koma-San — displaying vector layers (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// A vector layer is stored as editable strokes and *displayed* by flattening
// them into the same 64x64 composite tiles everything else uses. That keeps one
// display path: the cache, the renderer, the item and the benchmarks do not care
// whether a tile came from pixels or from curves.
//
// Flattening is done per tile and per frame, so a vector stroke stays sharp at any
// zoom instead of becoming a bitmap the moment it is drawn - and a tile that no
// stroke touches costs one bounds test.
#pragma once

#include "doc/layer.h"

#include <cstdint>
#include <vector>

namespace koma::canvas {

//! Straight RGBA colour a vector stroke paints with. Vector strokes do not carry
//! a colour yet (see docs/architecture/20 §8), so one ink colour is used and the
//! limitation is stated rather than hidden behind a palette that would not save.
constexpr std::uint8_t kVectorInkR = 31;
constexpr std::uint8_t kVectorInkG = 31;
constexpr std::uint8_t kVectorInkB = 36;

//! Flattens the strokes of `layer` that intersect the tile into `dst`, a 64x64
//! straight-RGBA tile buffer (cleared by the caller). Reports whether anything
//! was drawn, so the caller can skip blending an empty tile.
bool rasteriseVectorTile(const doc::Layer& layer, const doc::TileCoord& coord,
                         std::vector<std::uint8_t>& dst);

//! Cost probe used by tests and the benchmark: how many strokes of `layer`
//! intersect `coord`. Exposed because "the tile only visits the strokes over it"
//! is a claim worth measuring rather than asserting in a comment.
int strokesOverTile(const doc::Layer& layer, const doc::TileCoord& coord);

}  // namespace koma::canvas
