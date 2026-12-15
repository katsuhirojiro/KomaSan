// Koma-San — curve and stroke geometry (Qt-free, no allocation in hot paths).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// One implementation of "a hand movement became a smooth line", shared by the
// live drawing pipeline (src/core/paint) and the vector document model, so a
// vector stroke and a raster stroke cannot disagree about the curve they drew.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace koma::geom {

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

inline Vec2 operator+(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
inline Vec2 operator-(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
inline Vec2 operator*(Vec2 a, float s) { return {a.x * s, a.y * s}; }
inline bool operator==(Vec2 a, Vec2 b) { return a.x == b.x && a.y == b.y; }

inline float dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
inline float length(Vec2 v) { return std::sqrt(dot(v, v)); }
inline float distance(Vec2 a, Vec2 b) { return length(b - a); }
inline Vec2 lerp(Vec2 a, Vec2 b, float t) { return a + (b - a) * t; }

//! Angle between two vectors in degrees, 0 when either is degenerate.
float angleDegrees(Vec2 a, Vec2 b);

//! Uniform Catmull-Rom through p1→p2 with p0/p3 as tangent neighbours.
//! C1-continuous: entering and leaving every sample uses the same tangent, which
//! is what stops a fast direction change from showing a corner.
Vec2 catmullRom(Vec2 p0, Vec2 p1, Vec2 p2, Vec2 p3, float t);

//! Total length of a polyline.
float polylineLength(const std::vector<Vec2>& points);

//! Resample a polyline at (approximately) uniform arc-length spacing.
//! The first and last points are always kept; spacing may be smaller on
//! short segments (a segment shorter than `spacing` contributes its end point).
std::vector<Vec2> resampleUniform(const std::vector<Vec2>& points, float spacing);

//! Largest direction change between consecutive segments, in degrees.
//! Tests use it to prove a resampled curve has no visible corners.
float maxTurnDegrees(const std::vector<Vec2>& points);

//! Deterministic value hash for paper grain: no state, no allocation, and it
//! must not change between runs or a saved document would look different.
std::uint32_t hash2d(int x, int y, std::uint32_t seed);

}  // namespace koma::geom
