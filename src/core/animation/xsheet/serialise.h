// Koma-San — X-sheet binary serialisation of the scene.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// This is the *sheet section* of the `.koma` container (ADR-0007), not the
// container itself: no compression, no encryption, no document envelope. It
// exists so the engine's save/reopen behaviour can be tested (docs 16 §7)
// without pretending the whole format is frozen.
//
// Layout (little-endian, documented so it can be re-implemented):
//   "KXSH" | u16 version (=1) | u16 flags (=0)
//   Rational fps: i32 numerator, i32 denominator
//   u32 levelCount, u32 nextLevelId, u32 nextDrawingId
//   per level:
//     u32 id | u8 kind | u8 flags(bit0 visible, bit1 locked) | u16 0
//     f32 opacity | u32 sheetRows | u32 drawingCount
//     sheetRows x Exposure (8 bytes each, field order documented in types.h)
//     per drawing: u32 id | i32 number | u8 suffixLen | suffix bytes
//                  u16 nameLen | name bytes (UTF-8)
#pragma once

#include "model.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace koma::anim {

struct SerialiseError {
    std::string message;
    std::size_t byte = 0;  //!< offset where decoding failed
};

struct DeserialiseResult {
    std::optional<Scene> scene;
    SerialiseError error;

    bool ok() const { return scene.has_value(); }
};

std::vector<std::uint8_t> serialiseScene(const Scene& scene);

//! Rejects truncated input, unknown magic/version, over-long strings and
//! documents that fail `validate()`. Never silently repairs.
DeserialiseResult deserialiseScene(const std::uint8_t* data, std::size_t size);

inline DeserialiseResult deserialiseScene(const std::vector<std::uint8_t>& bytes) {
    return deserialiseScene(bytes.data(), bytes.size());
}

}  // namespace koma::anim
