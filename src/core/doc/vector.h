// Koma-San — vector artwork (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// A vector stroke is *editable*: it keeps the artist's samples (position,
// radius, alpha) and is flattened for display through the same curve code the
// raster pipeline uses. Flattening happens per frame at the zoom level in use,
// so a vector stroke stays sharp instead of becoming a bitmap the moment it is
// drawn.
#pragma once

#include "doc/image.h"
#include "geom/curve.h"

#include <cstdint>
#include <string>
#include <vector>

namespace koma::doc {

struct VectorPoint {
    float x = 0.0f;
    float y = 0.0f;
    float radius = 1.0f;
    float alpha = 1.0f;
    float pressure = 1.0f;
};

struct VectorStroke {
    std::uint32_t id = 0;
    std::uint16_t tool = 0;      //!< BrushId, kept for re-editing with the same character
    std::uint8_t flags = 0;      //!< 1 = closed
    std::vector<VectorPoint> points;

    bool closed() const { return (flags & 1u) != 0; }
};

//! Flatten a stroke to a polyline of `spacing` px, interpolating radius/alpha.
//! The output always contains the first and last point, so a stroke can never
//! silently lose its ends.
std::vector<VectorPoint> flattenStroke(const VectorStroke& stroke, float spacing);

//! Points at `tolerance` from the flattened stroke: used by tests and by the
//! hit test for stroke selection.
bool strokeHitTest(const VectorStroke& stroke, float x, float y, float tolerance);

//! Insert a point at `index` (stroke-level editing) and return the new index.
std::size_t insertPoint(VectorStroke& stroke, std::size_t index, const VectorPoint& point);

//! Remove a point unless that would leave fewer than two.
bool removePoint(VectorStroke& stroke, std::size_t index);

//! Length along the stroke, in document pixels.
float strokeLength(const VectorStroke& stroke);

//! Bounding box of the stroke including its radius, as a pixel rectangle.
Rect strokeBounds(const VectorStroke& stroke);

// --- editing ---------------------------------------------------------------
// Transformations keep every point editable: they move the points, they do not
// flatten anything. A selection that is scaled and then scaled back is the same
// stroke, which is what makes vector work non-destructive.

void translateStroke(VectorStroke& stroke, float dx, float dy);
//! Scales positions and radii about (`cx`, `cy`).
void scaleStroke(VectorStroke& stroke, float cx, float cy, float factor);
//! Rotates positions about (`cx`, `cy`) by `degrees`.
void rotateStroke(VectorStroke& stroke, float cx, float cy, float degrees);
//! Moves one point (point-level editing).
bool movePoint(VectorStroke& stroke, std::size_t index, float x, float y);

}  // namespace koma::doc
