// Koma-San — responsive stabilisation (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Smoothing that ignores the hand feels like writing through jelly. This
// stabiliser therefore has two properties the tests enforce:
//
//  1. weight 0 is an exact pass-through (`push(p) == p`, bit for bit);
//  2. whatever the weight, the smoothed point is never further than `maxLagPx`
//     from where the hand actually is. Beyond that bound it is pulled to the
//     boundary, so heavy smoothing can slow the stroke but can never detach it.
#pragma once

#include "geom/curve.h"

namespace koma::paint {

class Stabiliser {
public:
    void reset();

    //! 0 = no smoothing (identity), 1 = maximum smoothing within `maxLagPx`.
    void setWeight(float weight);
    float weight() const { return m_weight; }

    //! Hard bound on how far the stroke may trail the hand, in document pixels.
    void setMaxLag(float pixels) { m_maxLag = pixels < 0.0f ? 0.0f : pixels; }
    float maxLag() const { return m_maxLag; }

    //! Feeds one raw position and returns the position to draw.
    geom::Vec2 push(geom::Vec2 raw);

    geom::Vec2 current() const { return m_value; }
    bool started() const { return m_has; }

private:
    geom::Vec2 m_value{};
    bool m_has = false;
    float m_weight = 0.0f;
    float m_maxLag = 6.0f;
};

}  // namespace koma::paint
