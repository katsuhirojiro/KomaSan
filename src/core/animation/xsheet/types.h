// Koma-San — X-sheet core types.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The exposure cell layout is a compatibility commitment (ADR-0010).
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>

namespace koma::anim {

using LevelId = std::uint32_t;
using DrawingId = std::uint32_t;

//! Reserved level kinds. Only Drawing is implemented in v1; validation rejects
//! the others (ADR-0010). The values exist so a future cross-level reference is
//! a data change, not a schema migration.
enum class LevelKind : std::uint8_t {
    Drawing = 0,
    Sound,
    Fx,
    ChildSheet,
    Palette,
    Mesh,
    KindCount
};

constexpr std::string_view toString(LevelKind kind) {
    switch (kind) {
    case LevelKind::Drawing: return "drawing";
    case LevelKind::Sound: return "sound";
    case LevelKind::Fx: return "fx";
    case LevelKind::ChildSheet: return "child-sheet";
    case LevelKind::Palette: return "palette";
    case LevelKind::Mesh: return "mesh";
    case LevelKind::KindCount: break;
    }
    return "unknown";
}

struct LevelRef {
    LevelKind kind = LevelKind::Drawing;
    std::uint16_t index = 0;

    constexpr bool operator==(const LevelRef&) const = default;
};

// Exposure flags: exactly one of the two states is set.
inline constexpr std::uint8_t kExposureEmpty = 0x01;
inline constexpr std::uint8_t kExposureReferenced = 0x02;

//! One X-sheet cell.
//!
//! 8 bytes, trivially copyable, no heap, no refcount (ADR-0010). Holds are
//! consecutive exposures with the same DrawingId — never copies of artwork.
struct Exposure {
    std::uint32_t drawing = 0;
    std::uint16_t level = 0;
    std::uint8_t levelKind = 0;
    std::uint8_t flags = kExposureEmpty;

    constexpr bool empty() const { return (flags & kExposureReferenced) == 0; }
    constexpr bool valid() const {
        return flags == kExposureEmpty ||
               (flags == kExposureReferenced && drawing != 0);
    }

    static constexpr Exposure blank() { return Exposure{}; }
    static constexpr Exposure ref(std::uint16_t levelIndex, DrawingId drawing,
                                  LevelKind kind = LevelKind::Drawing) {
        return Exposure{drawing, levelIndex,
                        static_cast<std::uint8_t>(kind), kExposureReferenced};
    }

    constexpr DrawingId drawingId() const { return drawing; }
    constexpr LevelRef levelRef() const {
        return LevelRef{static_cast<LevelKind>(levelKind), level};
    }

    constexpr bool operator==(const Exposure& other) const {
        if (empty() != other.empty()) return false;
        if (empty()) return true;
        return drawing == other.drawing && level == other.level &&
               levelKind == other.levelKind;
    }
};

static_assert(sizeof(Exposure) == 8, "Exposure must stay 8 bytes (ADR-0010)");
static_assert(std::is_trivially_copyable_v<Exposure>);

//! Drawing number as shown to the artist: an integer plus an optional letter
//! suffix (OpenToonz allows "1a", "2b"). Ordering follows OpenToonz's
//! TFrameId concept: numeric part first, then the suffix.
struct DrawingNumber {
    int value = 0;
    std::string suffix;

    std::string str() const { return std::to_string(value) + suffix; }

    friend bool operator==(const DrawingNumber&, const DrawingNumber&) = default;

    friend bool operator<(const DrawingNumber& a, const DrawingNumber& b) {
        if (a.value != b.value) return a.value < b.value;
        return a.suffix < b.suffix;
    }
    friend bool operator>(const DrawingNumber& a, const DrawingNumber& b) {
        return b < a;
    }
    friend bool operator<=(const DrawingNumber& a, const DrawingNumber& b) {
        return !(b < a);
    }
    friend bool operator>=(const DrawingNumber& a, const DrawingNumber& b) {
        return !(a < b);
    }
};

struct Rational {
    int numerator = 24;
    int denominator = 1;

    double value() const {
        return denominator == 0 ? 0.0
                                : static_cast<double>(numerator) / denominator;
    }
    friend bool operator==(const Rational&, const Rational&) = default;
};

}  // namespace koma::anim
