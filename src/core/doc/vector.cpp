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

Rect strokeBounds(const VectorStroke& stroke) {
    if (stroke.points.empty()) return {};
    float minX = stroke.points.front().x;
    float maxX = minX;
    float minY = stroke.points.front().y;
    float maxY = minY;
    float maxRadius = stroke.points.front().radius;
    for (const VectorPoint& point : stroke.points) {
        minX = std::min(minX, point.x);
        maxX = std::max(maxX, point.x);
        minY = std::min(minY, point.y);
        maxY = std::max(maxY, point.y);
        maxRadius = std::max(maxRadius, point.radius);
    }
    const int x0 = static_cast<int>(std::floor(minX - maxRadius));
    const int y0 = static_cast<int>(std::floor(minY - maxRadius));
    const int x1 = static_cast<int>(std::ceil(maxX + maxRadius));
    const int y1 = static_cast<int>(std::ceil(maxY + maxRadius));
    return Rect{x0, y0, x1 - x0, y1 - y0};
}

void translateStroke(VectorStroke& stroke, float dx, float dy) {
    for (VectorPoint& point : stroke.points) {
        point.x += dx;
        point.y += dy;
    }
}

void scaleStroke(VectorStroke& stroke, float cx, float cy, float factor) {
    if (factor <= 0.0f) return;
    for (VectorPoint& point : stroke.points) {
        point.x = cx + (point.x - cx) * factor;
        point.y = cy + (point.y - cy) * factor;
        point.radius = std::max(0.1f, point.radius * factor);
    }
}

void rotateStroke(VectorStroke& stroke, float cx, float cy, float degrees) {
    const float radians = degrees * 3.14159265358979323846f / 180.0f;
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    for (VectorPoint& point : stroke.points) {
        const float dx = point.x - cx;
        const float dy = point.y - cy;
        point.x = cx + dx * c - dy * s;
        point.y = cy + dx * s + dy * c;
    }
}

bool movePoint(VectorStroke& stroke, std::size_t index, float x, float y) {
    if (index >= stroke.points.size()) return false;
    stroke.points[index].x = x;
    stroke.points[index].y = y;
    return true;
}

}  // namespace koma::doc
