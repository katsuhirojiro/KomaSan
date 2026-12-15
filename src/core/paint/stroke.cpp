// Koma-San — sample → dab implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "paint/stroke.h"

#include <algorithm>
#include <cmath>

namespace koma::paint {
namespace {

//! Curve sample step in document pixels: smaller than any spacing, so the
//! emitted dabs follow the curve instead of its chords.
constexpr float kCurveStepPx = 0.5f;

float smoothStep(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

void StrokeBuilder::begin(const BrushSpec& spec, const InputSample& first,
                          geom::Vec2 stabilised) {
    reset();
    m_spec = spec;
    m_points.push_back({stabilised, first.pressure, 0.0f, 0.0f});
    // Seed from the press position and time: deterministic, but different for
    // every stroke, so two pencil strokes never share a grain pattern.
    m_strokeSeed = geom::hash2d(static_cast<int>(stabilised.x * 8.0f),
                                static_cast<int>(stabilised.y * 8.0f),
                                static_cast<std::uint32_t>(first.timeUs & 0xffffffff));
}

void StrokeBuilder::reset() {
    m_points.clear();
    m_stable.clear();
    m_tail.clear();
    m_stableCarry = 0.0f;
    m_arcFromStart = 0.0f;
    m_finished = false;
    m_endTapered = false;
}

float StrokeBuilder::spacingAt(float pressure) const {
    return effectiveSpacing(m_spec, radiusForPressure(m_spec, pressure));
}

void StrokeBuilder::addPoint(geom::Vec2 position, float pressure, float speedPxPerS,
                             float arcFromStart, float tiltX, float tiltY) {
    if (m_points.empty()) return;
    const geom::Vec2 last = m_points.back().pos;
    const float moved = geom::distance(last, position);

    // A sample that did not move is still meaningful (pressure change), but it
    // must not create a zero-length segment with a NaN tangent.
    m_arcFromStart = arcFromStart;
    if (moved < 0.05f) {
        m_points.back().pressure = pressure;
        m_points.back().speed = speedPxPerS;
        m_points.back().tiltX = tiltX;
        m_points.back().tiltY = tiltY;
        return;
    }
    m_points.push_back({position, pressure, arcFromStart, speedPxPerS, tiltX, tiltY});

    // With n points, segments 0..n-3 have full look-ahead and are final.
    const int n = static_cast<int>(m_points.size());
    if (n >= 3) {
        const int promoted = n - 3;
        m_stableCarry = emitSegment(promoted, m_stableCarry, m_stable);
    }
    m_tail.clear();
    if (n >= 2) {
        // The tail starts where the stable list stopped; its own carry is the
        // stable carry, so spacing stays uniform across the boundary.
        emitSegment(n - 2, m_stableCarry, m_tail);
    }
}

float StrokeBuilder::emitSegment(int index, float carry, std::vector<Dab>& out) const {
    const int n = static_cast<int>(m_points.size());
    if (index < 0 || index + 1 >= n) return carry;
    const Point& a = m_points[static_cast<std::size_t>(index)];
    const Point& b = m_points[static_cast<std::size_t>(index + 1)];
    const Point& p0 = m_points[static_cast<std::size_t>(std::max(0, index - 1))];
    const Point& p3 = m_points[static_cast<std::size_t>(std::min(n - 1, index + 2))];

    const float segmentLength = geom::distance(a.pos, b.pos);
    if (segmentLength <= 0.0f) return carry;

    // Walk the curve by arc length: sample finely, accumulate distance, emit a
    // dab each time the accumulated distance passes the local spacing.
    geom::Vec2 previous = a.pos;
    const int steps = std::max(2, static_cast<int>(std::ceil(segmentLength / kCurveStepPx)));
    float travelled = 0.0f;
    float accumulated = carry;
    for (int step = 1; step <= steps; ++step) {
        const float t = static_cast<float>(step) / static_cast<float>(steps);
        const geom::Vec2 curved =
            geom::catmullRom(p0.pos, a.pos, b.pos, p3.pos, t);
        const geom::Vec2 chordStart = geom::lerp(a.pos, b.pos, static_cast<float>(step - 1) /
                                                                     steps);
        const float chord = geom::distance(curved, chordStart);
        (void)chord;
        const float dx = curved.x - previous.x;
        const float dy = curved.y - previous.y;
        const float advance = std::sqrt(dx * dx + dy * dy);
        travelled += advance;
        previous = curved;
        const float pressure = a.pressure + (b.pressure - a.pressure) * t;
        const float spacing = spacingAt(pressure);
        accumulated += advance;
        while (accumulated >= spacing) {
            accumulated -= spacing;
            Dab dab;
            dab.x = curved.x;
            dab.y = curved.y;
            dab.radius = radiusForPressure(m_spec, pressure);
            dab.alpha = alphaForPressure(m_spec, pressure);
            // Ink thins as the hand moves faster; this is a *character* choice,
            // not a correctness one, and it is disabled for pencil/marker.
            if (m_spec.speedTaper > 0.0f) {
                const float speed = a.speed + (b.speed - a.speed) * t;
                const float reference = 1200.0f;
                const float thin = 1.0f - m_spec.speedTaper *
                                             std::min(1.0f, speed / reference);
                dab.radius *= std::clamp(thin, 0.25f, 1.0f);
            }
            dab.arc = a.arc + travelled * (b.arc - a.arc) / segmentLength;
            // A chisel tip: laying the pen over stretches the footprint along the
            // direction it leans and shrinks it across, at constant area. A round
            // tip (tiltWidth 0, or no tilt reported) keeps stretch 1 and the dab
            // loop is exactly what it was.
            if (m_spec.tiltWidth > 0.0f) {
                const float tiltX = a.tiltX + (b.tiltX - a.tiltX) * t;
                const float tiltY = a.tiltY + (b.tiltY - a.tiltY) * t;
                const float degrees = std::sqrt(tiltX * tiltX + tiltY * tiltY);
                if (degrees > 1.0f) {
                    const float laid = std::clamp(degrees / 60.0f, 0.0f, 1.0f);
                    dab.stretch = 1.0f + m_spec.tiltWidth * 2.0f * laid;
                    dab.azimuth = std::atan2(tiltY, tiltX);
                }
            }
            dab.seed = geom::hash2d(static_cast<int>(dab.x * 16.0f),
                                    static_cast<int>(dab.y * 16.0f), m_strokeSeed);
            dab.alpha *= taperFactor(dab.arc, m_arcFromStart);
            out.push_back(dab);
        }
    }
    return accumulated;
}

float StrokeBuilder::taperFactor(float arc, float totalArc) const {
    if (m_spec.taperEndsPx <= 0.0f) return 1.0f;
    const float start = smoothStep(arc / m_spec.taperEndsPx);
    const float fromEnd = totalArc - arc;
    const float end = m_finished ? smoothStep(fromEnd / m_spec.taperEndsPx) : 1.0f;
    return std::clamp(start * end, 0.05f, 1.0f);
}

void StrokeBuilder::finish() {
    if (m_finished) return;
    if (m_points.empty()) return;

    if (m_points.size() == 1) {
        // A tap is a dot: one dab at full pressure, full size.
        Dab dab;
        dab.x = m_points.front().pos.x;
        dab.y = m_points.front().pos.y;
        dab.radius = radiusForPressure(m_spec, m_points.front().pressure);
        dab.alpha = alphaForPressure(m_spec, m_points.front().pressure);
        dab.arc = 0.0f;
        dab.seed = m_strokeSeed;
        m_stable.push_back(dab);
        m_tail.clear();
        m_finished = true;
        return;
    }

    // Fold the tail into the stable list. The tail's dabs are thrown away and
    // regenerated with the end taper applied, so the stroke ends deliberately
    // instead of stopping dead.
    const int n = static_cast<int>(m_points.size());
    m_tail.clear();
    m_finished = true;
    // `m_finished` is set before emitting, so `taperFactor` applies the exit
    // taper to these dabs as they are generated. Earlier (already committed)
    // dabs keep their coverage: re-darkening them would repaint history.
    m_stableCarry = emitSegment(n - 2, m_stableCarry, m_stable);
    m_endTapered = true;
}

std::vector<Dab> StrokeBuilder::allDabs() const {
    std::vector<Dab> out = m_stable;
    out.insert(out.end(), m_tail.begin(), m_tail.end());
    return out;
}

}  // namespace koma::paint
