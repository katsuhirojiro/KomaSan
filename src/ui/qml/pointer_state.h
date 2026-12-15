// Koma-San — one pointer sample on its way to the document (Qt side).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The core already models what a hand produces (`paint::InputSample`); this is
// the same thing plus the two facts the UI needs and the pipeline does not:
// when we *received* it (as opposed to when the device says it happened) and
// which pointer produced it. Keeping the distinction here means the latency
// figure and the stroke pipeline never disagree about time.
#pragma once

#include "paint/input.h"

#include <QString>
#include <cstdint>

namespace koma::ui {

struct PointerState {
    float x = 0.0f;  //!< item coordinates; the controller maps to canvas space
    float y = 0.0f;
    float pressure = 1.0f;
    float tiltX = 0.0f;  //!< degrees
    float tiltY = 0.0f;
    float orientation = 0.0f;  //!< radians, barrel rotation
    float tangentialPressure = 0.0f;
    float contactRadius = 0.0f;  //!< px, 0 when unknown
    //! When the platform says the event happened, if it says anything at all.
    //! `0` means "the device did not provide one": never invent it.
    std::int64_t deviceUs = 0;
    //! When this application received it, on its own monotonic clock.
    std::int64_t arrivalUs = 0;
    //! Platform identity of the pointer: a stylus keeps one id for a stroke, so
    //! a dropped/second pointer can be noticed.
    qint64 pointerId = 0;
    koma::paint::PointerKind kind = koma::paint::PointerKind::Unknown;
    std::uint8_t capabilities = koma::paint::CapNone;
    koma::paint::Phase phase = koma::paint::Phase::Move;

    bool has(std::uint8_t capability) const { return (capabilities & capability) != 0; }
};

//! Short, stable label for the UI inspector and for tests: "Stylus", "Finger",
//! "Mouse", "Eraser", "Unknown".
QString pointerKindName(koma::paint::PointerKind kind);

//! "pressure, tilt, orientation" etc. — what the device actually reports.
QString capabilityNames(std::uint8_t capabilities);

}  // namespace koma::ui
