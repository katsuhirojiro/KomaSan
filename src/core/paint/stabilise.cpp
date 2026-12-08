// Koma-San — stabilisation implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "paint/stabilise.h"

#include <algorithm>

namespace koma::paint {

void Stabiliser::reset() {
    m_value = {};
    m_has = false;
}

void Stabiliser::setWeight(float weight) { m_weight = std::clamp(weight, 0.0f, 1.0f); }

geom::Vec2 Stabiliser::push(geom::Vec2 raw) {
    if (!m_has || m_weight <= 0.0f) {
        m_value = raw;
        m_has = true;
        return m_value;
    }
    // Per-sample follow factor: weight 1 still follows at 15 % of the gap per
    // sample, which at 120 Hz is ~2 px of catch-up per 8 ms.
    const float follow = 1.0f - 0.85f * m_weight;
    geom::Vec2 next = m_value + (raw - m_value) * follow;

    // Lag bound: never let smoothing become disconnection.
    const geom::Vec2 delta = next - raw;
    const float lag = geom::length(delta);
    if (lag > m_maxLag && lag > 0.0f) next = raw + delta * (m_maxLag / lag);

    m_value = next;
    return m_value;
}

}  // namespace koma::paint
