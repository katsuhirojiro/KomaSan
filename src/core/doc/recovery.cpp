// Koma-San — crash recovery implementation (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "doc/recovery.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <system_error>

namespace koma::doc {
namespace {

void putU16(std::vector<std::uint8_t>& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xFF));
    out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
}

void putU32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
}

void putU64(std::vector<std::uint8_t>& out, std::uint64_t value) {
    for (int i = 0; i < 8; ++i) out.push_back(static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF));
}

std::uint16_t readU16(const std::uint8_t* data) {
    return static_cast<std::uint16_t>(data[0] | (data[1] << 8));
}

std::uint32_t readU32(const std::uint8_t* data) {
    std::uint32_t value = 0;
    for (int i = 0; i < 4; ++i) value |= static_cast<std::uint32_t>(data[i]) << (8 * i);
    return value;
}

std::uint64_t readU64(const std::uint8_t* data) {
    std::uint64_t value = 0;
    for (int i = 0; i < 8; ++i) value |= static_cast<std::uint64_t>(data[i]) << (8 * i);
    return value;
}

bool readWholeFile(const std::string& path, std::vector<std::uint8_t>* bytes) {
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) return false;
    std::uint8_t buffer[64 * 1024];
    bytes->clear();
    std::size_t read = 0;
    while ((read = std::fread(buffer, 1, sizeof(buffer), file)) > 0)
        bytes->insert(bytes->end(), buffer, buffer + read);
    std::fclose(file);
    return true;
}

struct Header {
    std::uint16_t version = 0;
    std::uint32_t bodyLength = 0;
    std::uint32_t bodyCrc = 0;
};

//! Parse and check the fixed header; fills `header` and the offset of the body.
bool parseHeader(const std::vector<std::uint8_t>& bytes, Header* header, std::size_t* bodyOffset,
                 std::string* error) {
    constexpr std::size_t kHeaderSize = 4 + 2 + 4 + 4;
    if (bytes.size() < kHeaderSize) {
        if (error) *error = "snapshot header is truncated";
        return false;
    }
    for (int i = 0; i < 4; ++i) {
        if (bytes[static_cast<std::size_t>(i)] !=
            static_cast<std::uint8_t>(kRecoveryMagic[i])) {
            if (error) *error = "not a recovery snapshot";
            return false;
        }
    }
    header->version = readU16(&bytes[4]);
    if (header->version != kRecoveryVersion) {
        if (error) *error = "unsupported snapshot version " + std::to_string(header->version);
        return false;
    }
    header->bodyLength = readU32(&bytes[6]);
    header->bodyCrc = readU32(&bytes[10]);
    if (bytes.size() != kHeaderSize + header->bodyLength) {
        if (error)
            *error = "snapshot is " + std::to_string(bytes.size()) + " bytes but its header says " +
                     std::to_string(kHeaderSize + header->bodyLength);
        return false;
    }
    *bodyOffset = kHeaderSize;
    return true;
}

//! Body = sequence, time, target path, then the `.koma` bytes.
struct Body {
    std::uint64_t sequence = 0;
    std::int64_t takenAtMs = 0;
    std::string targetPath;
    std::size_t documentOffset = 0;
};

bool parseBody(const std::vector<std::uint8_t>& bytes, std::size_t bodyOffset, const Header& header,
               Body* body, std::string* error) {
    constexpr std::size_t kBodyHead = 8 + 8 + 4;
    if (header.bodyLength < kBodyHead) {
        if (error) *error = "snapshot body is truncated";
        return false;
    }
    const std::uint8_t* data = bytes.data() + bodyOffset;
    if (crc32(data, header.bodyLength) != header.bodyCrc) {
        if (error) *error = "snapshot checksum does not match its contents";
        return false;
    }
    body->sequence = readU64(data);
    body->takenAtMs = static_cast<std::int64_t>(readU64(data + 8));
    const std::uint32_t pathLength = readU32(data + 16);
    if (kBodyHead + pathLength > header.bodyLength) {
        if (error) *error = "snapshot path length runs past the body";
        return false;
    }
    body->targetPath.assign(reinterpret_cast<const char*>(data + kBodyHead), pathLength);
    body->documentOffset = bodyOffset + kBodyHead + pathLength;
    return true;
}

std::string temporaryPathFor(const std::string& path) { return path + ".tmp"; }

}  // namespace

std::string RecoveryStore::pathFor(const std::string& targetPath) {
    if (targetPath.empty()) return {};
    return targetPath + ".recover";
}

std::string RecoveryStore::path() const { return pathFor(m_target); }

bool RecoveryStore::capture(const Document& document, std::int64_t nowMs, std::string* error) {
    if (m_target.empty()) {
        if (error) *error = "no recovery target is set";
        return false;
    }
    const EncodeResult encoded = encodeDocument(document);
    if (!encoded.ok) {
        // Never flatten a snapshot over a document that does not validate: the
        // previous snapshot may be the last good copy of the artist's work.
        if (error) *error = "document does not validate: " + encoded.error;
        return false;
    }

    std::vector<std::uint8_t> body;
    body.reserve(20 + m_target.size() + encoded.bytes.size());
    putU64(body, ++m_sequence);
    putU64(body, static_cast<std::uint64_t>(nowMs));
    putU32(body, static_cast<std::uint32_t>(m_target.size()));
    body.insert(body.end(), m_target.begin(), m_target.end());
    body.insert(body.end(), encoded.bytes.begin(), encoded.bytes.end());

    std::vector<std::uint8_t> file;
    file.reserve(14 + body.size());
    file.insert(file.end(), kRecoveryMagic, kRecoveryMagic + 4);
    putU16(file, kRecoveryVersion);
    putU32(file, static_cast<std::uint32_t>(body.size()));
    putU32(file, crc32(body.data(), body.size()));
    file.insert(file.end(), body.begin(), body.end());

    const std::string finalPath = path();
    const std::string tempPath = temporaryPathFor(finalPath);
    std::FILE* out = std::fopen(tempPath.c_str(), "wb");
    if (!out) {
        if (error) *error = "cannot open " + tempPath + " for writing";
        --m_sequence;  // the number was never used
        return false;
    }
    const std::size_t written = std::fwrite(file.data(), 1, file.size(), out);
    const bool flushed = std::fflush(out) == 0;
    const bool closed = std::fclose(out) == 0;
    if (written != file.size() || !flushed || !closed) {
        std::remove(tempPath.c_str());
        if (error) *error = "short write to " + tempPath;
        --m_sequence;
        return false;
    }
    // Rename is the commit point: a reader sees the old snapshot or the new one.
    std::error_code ec;
    std::filesystem::rename(tempPath, finalPath, ec);
    if (ec) {
        std::remove(tempPath.c_str());
        if (error) *error = "cannot replace " + finalPath + ": " + ec.message();
        --m_sequence;
        return false;
    }
    m_lastCaptureMs = nowMs;
    if (error) error->clear();
    return true;
}

bool RecoveryStore::captureIfDue(const Document& document, std::int64_t nowMs,
                                 std::int64_t minIntervalMs, bool force, std::string* error) {
    if (!force && m_lastCaptureMs != 0 && nowMs - m_lastCaptureMs < minIntervalMs) return false;
    return capture(document, nowMs, error);
}

RecoveryInfo RecoveryStore::info() const {
    RecoveryInfo info;
    info.path = path();
    info.targetPath = m_target;
    if (info.path.empty()) return info;

    std::vector<std::uint8_t> bytes;
    if (!readWholeFile(info.path, &bytes)) return info;
    info.exists = true;
    info.bytes = bytes.size();

    Header header;
    std::size_t bodyOffset = 0;
    if (!parseHeader(bytes, &header, &bodyOffset, &info.error)) return info;
    Body body;
    if (!parseBody(bytes, bodyOffset, header, &body, &info.error)) return info;
    info.headerValid = true;
    info.sequence = body.sequence;
    info.takenAtMs = body.takenAtMs;
    if (!body.targetPath.empty()) info.targetPath = body.targetPath;

    // Decoding the payload is the only proof that the snapshot is usable; it is
    // cheap relative to start-up and it is what makes the offer honest.
    const LoadResult loaded =
        decodeDocument(bytes.data() + body.documentOffset, bytes.size() - body.documentOffset);
    info.payloadValid = loaded.ok;
    if (!loaded.ok) info.error = loaded.error;
    return info;
}

LoadResult RecoveryStore::restore() const {
    LoadResult result;
    std::vector<std::uint8_t> bytes;
    if (!readWholeFile(path(), &bytes)) {
        result.error = "no recovery snapshot at " + path();
        return result;
    }
    Header header;
    std::size_t bodyOffset = 0;
    if (!parseHeader(bytes, &header, &bodyOffset, &result.error)) return result;
    Body body;
    if (!parseBody(bytes, bodyOffset, header, &body, &result.error)) return result;
    const LoadResult loaded =
        decodeDocument(bytes.data() + body.documentOffset, bytes.size() - body.documentOffset);
    if (!loaded.ok) {
        result.error = loaded.error;
        return result;
    }
    result = loaded;
    result.ok = true;
    return result;
}

void RecoveryStore::discard() {
    const std::string snapshot = path();
    if (!snapshot.empty()) std::remove(snapshot.c_str());
    if (!snapshot.empty()) std::remove(temporaryPathFor(snapshot).c_str());
    m_lastCaptureMs = 0;
}

bool RecoveryStore::pending() const {
    const std::string snapshot = path();
    if (snapshot.empty()) return false;
    std::error_code ec;
    return std::filesystem::exists(snapshot, ec);
}

std::vector<RecoveryInfo> RecoveryStore::scan(const std::string& directory) {
    std::vector<RecoveryInfo> found;
    if (directory.empty()) return found;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(directory, ec)) {
        if (ec) break;
        if (!entry.is_regular_file()) continue;
        const std::string name = entry.path().filename().string();
        constexpr const char* kSuffix = ".recover";
        if (name.size() <= std::char_traits<char>::length(kSuffix)) continue;
        if (name.compare(name.size() - std::char_traits<char>::length(kSuffix),
                         std::char_traits<char>::length(kSuffix), kSuffix) != 0)
            continue;  // `.recover.tmp` leftovers are not candidates
        RecoveryStore store(entry.path().string().substr(
            0, entry.path().string().size() - std::char_traits<char>::length(kSuffix)));
        found.push_back(store.info());
    }
    std::sort(found.begin(), found.end(), [](const RecoveryInfo& a, const RecoveryInfo& b) {
        return a.takenAtMs > b.takenAtMs;
    });
    return found;
}

}  // namespace koma::doc
