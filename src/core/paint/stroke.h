// Koma-San — turning samples into dabs (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Two lists, on purpose:
//
//   * `stableDabs()` are final. Their geometry can no longer change, so they can
//     be burnt into the layer once.
//   * `tailDabs()` is the last segment, whose shape still depends on the sample
//     that has not arrived yet. It is regenerated every sample and drawn as a
//     preview, then replaced — never accumulated.
//
// That split is what makes a stroke both cheap and smooth: the canvas never
// re-renders the whole stroke, and a fast direction change still gets a smooth
// curve because the newest sample can bend the segment it belongs to.
#pragma once

#include "paint/input.h"
#include "paint/tools.h"

#include <cstdint>
#include <vector>

namespace koma::paint {

struct Dab {
    float x = 0.0f;
    float y = 0.0f;
    float radius = 1.0f;
    float alpha = 1.0f;
    //! Distance along the stroke where this dab sits (used for end taper).
    float arc = 0.0f;
    //! Deterministic grain seed: identical output on every run and every device.
    std::uint32_t seed = 0;
    //! Chisel footprint: the direction the pen is laid over (radians) and how far
    //! the dab is stretched along it. 1/0 is a round tip, which is what every
    //! stroke that reports no tilt keeps. An ellipse, not a circle: laying a
    //! pencil over draws a broad edge, not a fatter point.
    float azimuth = 0.0f;
    float stretch = 1.0f;
};

class StrokeBuilder {
public:
    void begin(const BrushSpec& spec, const InputSample& first, geom::Vec2 stabilised);
    void reset();

    //! Adds a stabilised position. `speedPxPerS` drives ink thinning,
    //! `arcFromStart` is the distance the hand has travelled.
    //! `tiltX`/`tiltY` are degrees from the surface normal, as the device reports
    //! them; they only matter for brushes that declare a tilt width.
    void addPoint(geom::Vec2 position, float pressure, float speedPxPerS,
                  float arcFromStart, float tiltX = 0.0f, float tiltY = 0.0f);

    //! Marks the stroke finished: the tail is folded into the stable list with
    //! the exit taper applied, and a stroke without movement becomes one dot.
    void finish();

    bool started() const { return !m_points.empty(); }
    bool finished() const { return m_finished; }
    std::size_t pointCount() const { return m_points.size(); }

    const std::vector<Dab>& stableDabs() const { return m_stable; }
    const std::vector<Dab>& tailDabs() const { return m_tail; }
    //! Stable + tail, for a full redraw (tests, vector conversion, export).
    std::vector<Dab> allDabs() const;

    float lengthPx() const { return m_arcFromStart; }
    const BrushSpec& spec() const { return m_spec; }

private:
    struct Point {
        geom::Vec2 pos{};
        float pressure = 1.0f;
        float arc = 0.0f;
        float speed = 0.0f;
        float tiltX = 0.0f;
        float tiltY = 0.0f;
    };

    //! Emits dabs for segment `index` (points[index] → points[index+1]).
    //! Returns the distance carry left over for the next segment.
    float emitSegment(int index, float carry, std::vector<Dab>& out) const;
    float spacingAt(float pressure) const;
    float taperFactor(float arc, float totalArc) const;

    BrushSpec m_spec;
    std::vector<Point> m_points;
    std::vector<Dab> m_stable;
    std::vector<Dab> m_tail;
    float m_stableCarry = 0.0f;
    float m_arcFromStart = 0.0f;
    std::uint32_t m_strokeSeed = 0;
    bool m_finished = false;
    bool m_endTapered = false;
};

}  // namespace koma::paint
