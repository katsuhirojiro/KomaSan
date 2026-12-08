// Koma-San — curve and stroke geometry implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "geom/curve.h"

#include <algorithm>
#include <cmath>

namespace koma::geom {

float angleDegrees(Vec2 a, Vec2 b) {
    const float la = length(a);
    const float lb = length(b);
    if (la <= 0.0f || lb <= 0.0f) return 0.0f;
    float c = dot(a, b) / (la * lb);
    c = std::clamp(c, -1.0f, 1.0f);
    return std::acos(c) * 180.0f / 3.14159265358979323846f;
}

Vec2 catmullRom(Vec2 p0, Vec2 p1, Vec2 p2, Vec2 p3, float t) {
    const float t2 = t * t;
    const float t3 = t2 * t;
    const float b0 = -0.5f * t3 + t2 - 0.5f * t;
    const float b1 = 1.5f * t3 - 2.5f * t2 + 1.0f;
    const float b2 = -1.5f * t3 + 2.0f * t2 + 0.5f * t;
    const float b3 = 0.5f * t3 - 0.5f * t2;
    return {p0.x * b0 + p1.x * b1 + p2.x * b2 + p3.x * b3,
            p0.y * b0 + p1.y * b1 + p2.y * b2 + p3.y * b3};
}

float polylineLength(const std::vector<Vec2>& points) {
    float total = 0.0f;
    for (std::size_t i = 1; i < points.size(); ++i) total += distance(points[i - 1], points[i]);
    return total;
}

std::vector<Vec2> resampleUniform(const std::vector<Vec2>& points, float spacing) {
    if (points.empty()) return {};
    if (points.size() == 1 || spacing <= 0.0f) return points;

    std::vector<Vec2> out;
    out.reserve(points.size() * 2);
    out.push_back(points.front());
    float carry = 0.0f;  // distance travelled since the last emitted point
    for (std::size_t i = 1; i < points.size(); ++i) {
        const Vec2 a = points[i - 1];
        const Vec2 b = points[i];
        const float seg = distance(a, b);
        if (seg <= 0.0f) continue;
        float travelled = spacing - carry;
        while (travelled <= seg) {
            out.push_back(lerp(a, b, travelled / seg));
            travelled += spacing;
        }
        carry = seg - (travelled - spacing);
    }
    if (!(out.back() == points.back())) out.push_back(points.back());
    return out;
}

float maxTurnDegrees(const std::vector<Vec2>& points) {
    float worst = 0.0f;
    for (std::size_t i = 2; i < points.size(); ++i) {
        const Vec2 a = points[i - 1] - points[i - 2];
        const Vec2 b = points[i] - points[i - 1];
        worst = std::max(worst, angleDegrees(a, b));
    }
    return worst;
}

std::uint32_t hash2d(int x, int y, std::uint32_t seed) {
    std::uint32_t h = seed + 0x9e3779b9u;
    h ^= static_cast<std::uint32_t>(x) * 0x85ebca6bu;
    h = (h ^ (h >> 13)) * 0xc2b2ae35u;
    h ^= static_cast<std::uint32_t>(y) * 0x27d4eb2fu;
    h = (h ^ (h >> 15)) * 0x165667b1u;
    return h ^ (h >> 16);
}

}  // namespace koma::geom
