// Koma-San — vector artwork implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "doc/vector.h"

#include <algorithm>
#include <cmath>

namespace koma::doc {
namespace {

std::vector<geom::Vec2> positions(const VectorStroke& stroke) {
    std::vector<geom::Vec2> out;
    out.reserve(stroke.points.size());
    for (const VectorPoint& point : stroke.points) out.push_back({point.x, point.y});
    return out;
}

//! Catmull-Rom sample of the point stream at fractional index `s`.
VectorPoint sampleAt(const VectorStroke& stroke, float s) {
    const auto n = static_cast<int>(stroke.points.size());
    const int i = std::clamp(static_cast<int>(std::floor(s)), 0, n - 2);
    const float t = s - static_cast<float>(i);
    const VectorPoint& p1 = stroke.points[static_cast<std::size_t>(i)];
    const VectorPoint& p2 = stroke.points[static_cast<std::size_t>(i + 1)];
    const VectorPoint& p0 = stroke.points[static_cast<std::size_t>(std::max(0, i - 1))];
    const VectorPoint& p3 =
        stroke.points[static_cast<std::size_t>(std::min(n - 1, i + 2))];
    const geom::Vec2 pos = geom::catmullRom({p0.x, p0.y}, {p1.x, p1.y}, {p2.x, p2.y},
                                            {p3.x, p3.y}, t);
    VectorPoint out;
    out.x = pos.x;
    out.y = pos.y;
    out.radius = p1.radius + (p2.radius - p1.radius) * t;
    out.alpha = p1.alpha + (p2.alpha - p1.alpha) * t;
    out.pressure = p1.pressure + (p2.pressure - p1.pressure) * t;
    return out;
}

}  // namespace

std::vector<VectorPoint> flattenStroke(const VectorStroke& stroke, float spacing) {
    std::vector<VectorPoint> out;
    if (stroke.points.empty()) return out;
    if (stroke.points.size() == 1 || spacing <= 0.0f) return stroke.points;

    const auto segments = static_cast<float>(stroke.points.size() - 1);
    const std::vector<geom::Vec2> straight = positions(stroke);
    const float total = geom::polylineLength(straight);
    const int steps = std::max(1, static_cast<int>(std::ceil(total / spacing)));

    out.reserve(static_cast<std::size_t>(steps) + 2);
    out.push_back(stroke.points.front());
    for (int step = 1; step < steps; ++step) {
        const float s = segments * (static_cast<float>(step) / static_cast<float>(steps));
        out.push_back(sampleAt(stroke, s));
    }
    out.push_back(stroke.points.back());
    return out;
}

float strokeLength(const VectorStroke& stroke) {
    return geom::polylineLength(positions(stroke));
}

bool strokeHitTest(const VectorStroke& stroke, float x, float y, float tolerance) {
    const std::vector<VectorPoint> flat = flattenStroke(stroke, 2.0f);
    for (const VectorPoint& point : flat) {
        const float dx = point.x - x;
        const float dy = point.y - y;
        const float reach = point.radius + tolerance;
        if (dx * dx + dy * dy <= reach * reach) return true;
    }
    return false;
}

std::size_t insertPoint(VectorStroke& stroke, std::size_t index, const VectorPoint& point) {
    index = std::min(index, stroke.points.size());
    stroke.points.insert(stroke.points.begin() + static_cast<std::ptrdiff_t>(index), point);
    return index;
}

bool removePoint(VectorStroke& stroke, std::size_t index) {
    if (stroke.points.size() <= 2 || index >= stroke.points.size()) return false;
    stroke.points.erase(stroke.points.begin() + static_cast<std::ptrdiff_t>(index));
    return true;
}

}  // namespace koma::doc
