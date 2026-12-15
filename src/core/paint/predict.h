// Koma-San — stroke prediction (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Prediction hides the last few milliseconds of the pipeline by drawing where
// the hand is about to be. It is dangerous precisely when it is most tempting:
// slow strokes (nothing to extrapolate), sharp turns (extrapolating through the
// corner) and flicks (overshoot). All three are suppressed here, and the whole
// predicted tail is discarded and redrawn the moment real input arrives — see
// LiveStroke. A prediction that survives the truth would be a defect.
#pragma once

#include "geom/curve.h"

#include <cstdint>

namespace koma::paint {

struct Prediction {
    geom::Vec2 position{};
    float confidence = 0.0f;  //!< 0..1; 0 means "do not draw"
    bool valid = false;
};

class Predictor {
public:
    void reset();

    void push(geom::Vec2 position, std::int64_t timeUs);

    //! Extrapolate to `timeUs` (typically now + horizonMs).
    Prediction predict(std::int64_t timeUs) const;

    void setHorizonMs(float ms) { m_horizonMs = ms < 0.0f ? 0.0f : ms; }
    float horizonMs() const { return m_horizonMs; }

    //! Hard cap on how far ahead a predicted point may be drawn.
    void setMaxExtrapolationPx(float px) { m_maxPx = px < 0.0f ? 0.0f : px; }
    void setMinSpeedPxPerS(float speed) { m_minSpeed = speed < 0.0f ? 0.0f : speed; }

    //! Direction change (degrees) at which prediction is considered unstable.
    //! Two turns are checked: the smoothed motion turning, and the newest
    //! sample disagreeing with the smoothed motion (a corner in progress).
    void setMaxTurnDegrees(float degrees) { m_maxTurn = degrees; }

    std::uint32_t suppressed() const { return m_suppressed; }
    std::uint32_t accepted() const { return m_accepted; }
    void clearCounters() { m_suppressed = 0; m_accepted = 0; }

private:
    void suppress() const { ++m_suppressed; }

    geom::Vec2 m_last{};
    geom::Vec2 m_velocity{};       //!< px per second
    geom::Vec2 m_previousVelocity{};
    float m_instantTurnDegrees = 0.0f;  //!< newest sample vs smoothed motion
    std::int64_t m_lastTime = 0;
    bool m_hasLast = false;
    bool m_hasVelocity = false;
    bool m_hasPrevious = false;

    float m_horizonMs = 8.0f;
    float m_maxPx = 24.0f;
    float m_minSpeed = 80.0f;      // px/s
    float m_maxTurn = 75.0f;       // degrees

    mutable std::uint32_t m_suppressed = 0;
    mutable std::uint32_t m_accepted = 0;
};

}  // namespace koma::paint
