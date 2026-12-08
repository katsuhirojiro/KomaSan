// Koma-San — drawing input samples (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// One sample is one piece of information the hand produced: where, when, how
// hard, at what angle, with what contact size. Everything downstream works on
// these and nothing downstream may invent data a device did not provide — hence
// the capability bits. A tablet without pressure reports `pressure = 1` and
// says so, so a brush can fall back deliberately instead of faking dynamics.
#pragma once

#include <cstdint>

namespace koma::paint {

enum class PointerKind : std::uint8_t {
    Unknown = 0,
    Finger = 1,
    Stylus = 2,
    Mouse = 3,
    Eraser = 4,  //!< stylus eraser end / inverted stylus
};

enum class Phase : std::uint8_t {
    Press = 0,
    Move = 1,
    Release = 2,
    Cancel = 3,
};

enum Capability : std::uint8_t {
    CapNone = 0,
    CapPressure = 1u << 0,
    CapTilt = 1u << 1,
    CapOrientation = 1u << 2,
    CapContactSize = 1u << 3,
    CapPredicted = 1u << 4,  //!< sample came from the platform's own predictor
};

struct InputSample {
    //! Canvas pixels: the view maps screen → document before calling in.
    float x = 0.0f;
    float y = 0.0f;
    //! 0..1; 1 when the device reports no pressure (see `capabilities`).
    float pressure = 1.0f;
    float tiltX = 0.0f;       //!< degrees from the surface normal
    float tiltY = 0.0f;
    float orientation = 0.0f;  //!< radians, stylus barrel rotation
    float contactRadius = 0.0f;  //!< px, 0 when the device reports no size
    std::int64_t timeUs = 0;   //!< monotonic device timestamp in microseconds
    Phase phase = Phase::Move;
    PointerKind kind = PointerKind::Unknown;
    std::uint8_t capabilities = CapNone;

    bool has(std::uint8_t capability) const { return (capabilities & capability) != 0; }
    bool predicted() const { return has(CapPredicted); }
};

}  // namespace koma::paint
