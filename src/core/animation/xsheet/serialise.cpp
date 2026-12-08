// Koma-San — X-sheet binary serialisation implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "serialise.h"

#include <cstring>

namespace koma::anim {
namespace {

constexpr std::uint16_t kVersion = 1;
constexpr std::uint8_t kMagic[4] = {'K', 'X', 'S', 'H'};
constexpr std::uint32_t kMaxStringLength = 4096;
constexpr std::uint32_t kMaxRows = 4'000'000;   //!< sanity bound, not a policy
constexpr std::uint32_t kMaxDrawings = 4'000'000;

class Writer {
public:
    void u8(std::uint8_t v) { m_bytes.push_back(v); }
    void u16(std::uint16_t v) {
        u8(static_cast<std::uint8_t>(v & 0xff));
        u8(static_cast<std::uint8_t>((v >> 8) & 0xff));
    }
    void u32(std::uint32_t v) {
        for (int i = 0; i < 4; ++i)
            u8(static_cast<std::uint8_t>((v >> (8 * i)) & 0xff));
    }
    void i32(std::int32_t v) { u32(static_cast<std::uint32_t>(v)); }
    void f32(float v) {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &v, sizeof bits);
        u32(bits);
    }
    void bytes(const void* data, std::size_t size) {
        const auto* p = static_cast<const std::uint8_t*>(data);
        m_bytes.insert(m_bytes.end(), p, p + size);
    }
    //! Bulk cell write: 8 bytes per exposure, host layout (little-endian).
    void cells(const Exposure* data, std::size_t count) {
        bytes(data, count * sizeof(Exposure));
    }

    void string(const std::string& s) {
        u32(static_cast<std::uint32_t>(s.size()));
        bytes(s.data(), s.size());
    }

    std::vector<std::uint8_t> take() { return std::move(m_bytes); }

private:
    std::vector<std::uint8_t> m_bytes;
};

class Reader {
public:
    Reader(const std::uint8_t* data, std::size_t size) : m_data(data), m_size(size) {}

    bool ok() const { return m_error.empty(); }
    std::size_t offset() const { return m_offset; }
    const std::string& error() const { return m_error; }

    bool fail(const char* message) {
        if (m_error.empty()) m_error = message;
        return false;
    }

    bool u8(std::uint8_t& out) {
        if (m_offset + 1 > m_size) return fail("unexpected end of data");
        out = m_data[m_offset++];
        return true;
    }
    bool u16(std::uint16_t& out) {
        std::uint8_t a = 0, b = 0;
        if (!u8(a) || !u8(b)) return false;
        out = static_cast<std::uint16_t>(a | (b << 8));
        return true;
    }
    bool u32(std::uint32_t& out) {
        std::uint8_t b[4] = {};
        for (auto& byte : b)
            if (!u8(byte)) return false;
        out = static_cast<std::uint32_t>(b[0]) |
              (static_cast<std::uint32_t>(b[1]) << 8) |
              (static_cast<std::uint32_t>(b[2]) << 16) |
              (static_cast<std::uint32_t>(b[3]) << 24);
        return true;
    }
    bool i32(std::int32_t& out) {
        std::uint32_t raw = 0;
        if (!u32(raw)) return false;
        out = static_cast<std::int32_t>(raw);
        return true;
    }
    bool f32(float& out) {
        std::uint32_t raw = 0;
        if (!u32(raw)) return false;
        std::memcpy(&out, &raw, sizeof out);
        return true;
    }
    bool bytes(void* out, std::size_t size) {
        if (m_offset + size > m_size) return fail("unexpected end of data");
        std::memcpy(out, m_data + m_offset, size);
        m_offset += size;
        return true;
    }
    //! Bulk cell read; the caller has already resized the destination.
    bool cells(Exposure* out, std::size_t count) {
        return bytes(out, count * sizeof(Exposure));
    }

    bool string(std::string& out, std::uint32_t limit) {
        std::uint32_t length = 0;
        if (!u32(length)) return false;
        if (length > limit) return fail("string length out of range");
        if (m_offset + length > m_size) return fail("unexpected end of data");
        out.assign(reinterpret_cast<const char*>(m_data + m_offset), length);
        m_offset += length;
        return true;
    }

private:
    const std::uint8_t* m_data;
    std::size_t m_size;
    std::size_t m_offset = 0;
    std::string m_error;
};

}  // namespace

std::vector<std::uint8_t> serialiseScene(const Scene& scene) {
    Writer w;
    w.bytes(kMagic, sizeof kMagic);
    w.u16(kVersion);
    w.u16(0);
    w.i32(scene.fps.numerator);
    w.i32(scene.fps.denominator);
    w.u32(static_cast<std::uint32_t>(scene.levels.size()));
    w.u32(scene.nextLevelId);
    w.u32(scene.nextDrawingId);

    for (const Level& level : scene.levels) {
        w.u32(level.id);
        w.u8(static_cast<std::uint8_t>(level.kind));
        std::uint8_t flags = 0;
        if (level.visible) flags |= 0x1;
        if (level.locked) flags |= 0x2;
        w.u8(flags);
        w.u16(0);
        w.f32(level.opacity);
        w.u32(static_cast<std::uint32_t>(level.sheet.size()));
        w.u32(static_cast<std::uint32_t>(level.drawings.size()));
        w.string(level.name);

        w.cells(level.sheet.data(), level.sheet.size());

        for (const Drawing& drawing : level.drawings) {
            w.u32(drawing.id);
            w.i32(drawing.number.value);
            w.u8(static_cast<std::uint8_t>(drawing.number.suffix.size()));
            w.bytes(drawing.number.suffix.data(), drawing.number.suffix.size());
            w.string(drawing.name);
        }
    }
    return w.take();
}

DeserialiseResult deserialiseScene(const std::uint8_t* data, std::size_t size) {
    DeserialiseResult result;
    Reader r(data, size);

    std::uint8_t magic[4] = {};
    if (!r.bytes(magic, sizeof magic) || std::memcmp(magic, kMagic, sizeof magic) != 0) {
        result.error = {"not a Koma-San sheet section", 0};
        return result;
    }
    std::uint16_t version = 0;
    std::uint16_t flags = 0;
    if (!r.u16(version) || !r.u16(flags)) {
        result.error = {r.error(), r.offset()};
        return result;
    }
    if (version != kVersion) {
        result.error = {"unsupported sheet version", 6};
        return result;
    }

    Scene scene;
    std::uint32_t levelCount = 0;
    if (!r.i32(scene.fps.numerator) || !r.i32(scene.fps.denominator) ||
        !r.u32(levelCount) || !r.u32(scene.nextLevelId) ||
        !r.u32(scene.nextDrawingId)) {
        result.error = {r.error(), r.offset()};
        return result;
    }
    if (levelCount > 4096) {
        result.error = {"level count out of range", r.offset()};
        return result;
    }

    for (std::uint32_t index = 0; index < levelCount; ++index) {
        Level level;
        std::uint8_t kind = 0;
        std::uint8_t levelFlags = 0;
        std::uint16_t reserved = 0;
        std::uint32_t rows = 0;
        std::uint32_t drawingCount = 0;
        if (!r.u32(level.id) || !r.u8(kind) || !r.u8(levelFlags) ||
            !r.u16(reserved) || !r.f32(level.opacity) || !r.u32(rows) ||
            !r.u32(drawingCount) || !r.string(level.name, kMaxStringLength)) {
            result.error = {r.error(), r.offset()};
            return result;
        }
        level.kind = static_cast<LevelKind>(kind);
        level.visible = (levelFlags & 0x1) != 0;
        level.locked = (levelFlags & 0x2) != 0;
        if (rows > kMaxRows || drawingCount > kMaxDrawings) {
            result.error = {"size out of range", r.offset()};
            return result;
        }

        level.sheet.resize(rows);
        if (rows > 0 && !r.cells(level.sheet.data(), level.sheet.size())) {
            result.error = {r.error(), r.offset()};
            return result;
        }

        level.drawings.reserve(drawingCount);
        for (std::uint32_t d = 0; d < drawingCount; ++d) {
            Drawing drawing;
            std::int32_t number = 0;
            std::uint8_t suffixLength = 0;
            if (!r.u32(drawing.id) || !r.i32(number) || !r.u8(suffixLength)) {
                result.error = {r.error(), r.offset()};
                return result;
            }
            if (suffixLength > 16) {
                result.error = {"drawing suffix out of range", r.offset()};
                return result;
            }
            drawing.number.value = number;
            drawing.number.suffix.resize(suffixLength);
            if (suffixLength > 0 && !r.bytes(drawing.number.suffix.data(), suffixLength)) {
                result.error = {r.error(), r.offset()};
                return result;
            }
            if (!r.string(drawing.name, kMaxStringLength)) {
                result.error = {r.error(), r.offset()};
                return result;
            }
            level.drawings.push_back(std::move(drawing));
        }
        scene.levels.push_back(std::move(level));
    }

    // Rebuild the derived index and refuse to load an inconsistent document.
    for (Level& level : scene.levels) {
        level.drawingIndex.clear();
        level.drawingIndex.reserve(level.drawings.size() * 2);
        for (std::uint32_t i = 0; i < level.drawings.size(); ++i)
            level.drawingIndex.emplace(level.drawings[i].id, i);
    }

    const ValidationResult validation = validate(scene);
    if (!validation.ok) {
        std::string message = "invalid document:";
        for (const std::string& problem : validation.problems)
            message += " " + problem + ";";
        result.error = {std::move(message), r.offset()};
        return result;
    }

    result.scene = std::move(scene);
    return result;
}

}  // namespace koma::anim
