// Koma-San — prediction implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "paint/predict.h"

#include <algorithm>
#include <cmath>

namespace koma::paint {

void Predictor::reset() {
    m_last = {};
    m_velocity = {};
    m_previousVelocity = {};
    m_instantTurnDegrees = 0.0f;
    m_lastTime = 0;
    m_hasLast = false;
    m_hasVelocity = false;
    m_hasPrevious = false;
    m_suppressed = 0;
    m_accepted = 0;
}

void Predictor::push(geom::Vec2 position, std::int64_t timeUs) {
    if (m_hasLast) {
        const double dt = static_cast<double>(timeUs - m_lastTime) / 1e6;
        if (dt > 0.0) {
            const geom::Vec2 instant = (position - m_last) * static_cast<float>(1.0 / dt);
            m_instantTurnDegrees = m_hasVelocity
                                       ? geom::angleDegrees(m_velocity, instant)
                                       : 0.0f;
            if (m_hasVelocity) {
                // Light smoothing: a single jittery sample must not define a
                // direction for the next few milliseconds.
                m_previousVelocity = m_velocity;
                m_hasPrevious = true;
                m_velocity = m_velocity * 0.65f + instant * 0.35f;
            } else {
                m_velocity = instant;
                m_hasVelocity = true;
            }
            m_lastTime = timeUs;
        }
    } else {
        m_lastTime = timeUs;
    }
    m_last = position;
    m_hasLast = true;
}

Prediction Predictor::predict(std::int64_t timeUs) const {
    Prediction result;
    if (!m_hasLast || !m_hasVelocity || m_horizonMs <= 0.0f) {
        suppress();
        return result;
    }
    const float speed = geom::length(m_velocity);
    if (speed < m_minSpeed) {  // standing still or drawing slowly: nothing to add
        suppress();
        return result;
    }
    // A corner in progress: the newest sample already disagrees with the
    // direction the stroke was travelling, so extrapolating would overshoot.
    if (m_instantTurnDegrees > m_maxTurn) {
        suppress();
        return result;
    }
    // Through a settled corner the extrapolation points the wrong way.
    if (m_hasPrevious) {
        const float turn = geom::angleDegrees(m_previousVelocity, m_velocity);
        if (turn > m_maxTurn) {
            suppress();
            return result;
        }
        result.confidence = 1.0f - turn / m_maxTurn;
    } else {
        result.confidence = 0.5f;
    }

    const double aheadSeconds =
        std::max(0.0, static_cast<double>(timeUs - m_lastTime) / 1e6);
    const float ahead = static_cast<float>(aheadSeconds) * speed;
    const float capped = std::min(ahead, m_maxPx);
    if (capped < 0.5f) {
        suppress();
        return result;
    }
    const geom::Vec2 direction = m_velocity * (1.0f / speed);
    result.position = m_last + direction * capped;
    // Confidence also reflects how much of the cap was used: a prediction at
    // the cap is a guess about a flick, not about steady motion.
    result.confidence *= 1.0f - 0.5f * (capped / m_maxPx);
    result.valid = result.confidence > 0.15f;
    if (result.valid) ++m_accepted; else suppress();
    return result;
}

}  // namespace koma::paint
