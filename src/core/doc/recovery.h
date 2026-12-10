// Koma-San — crash recovery (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// A drawing application loses work to a process death exactly once. The recovery
// journal is the answer: after every committed edit the document is written whole
// to `<target>.recover`, atomically (temp file + rename), and the next start can
// offer it back. It is deliberately *not* an incremental log — the document is
// the unit of consistency, the encoder already validates it, and the container
// already carries a CRC-32 over its payload, so a snapshot either decodes exactly
// or is refused.
//
// Journal layout:
//
//   "KMRC" | u16 version | u32 bodyLength | u32 crc32(body)
//   body = u64 sequence | i64 takenAtMs | u32 pathLength | path bytes | .koma bytes
//
// The header carries its own CRC so a torn write is detected at the header, and
// the embedded `.koma` payload carries its own CRC, so a corrupt snapshot is
// never half-adopted. A snapshot is deleted only when the work it protects has
// been saved (or the artist says to drop it); a snapshot that fails to decode is
// left on disk, because deleting evidence of a read failure is how data is lost.
#pragma once

#include "doc/document.h"
#include "doc/koma_file.h"

#include <cstdint>
#include <string>
#include <vector>

namespace koma::doc {

inline constexpr char kRecoveryMagic[4] = {'K', 'M', 'R', 'C'};
inline constexpr std::uint16_t kRecoveryVersion = 1;

//! What a snapshot on disk looks like without decoding the whole document.
struct RecoveryInfo {
    bool exists = false;
    std::string path;          //!< the `.recover` file
    std::string targetPath;    //!< the document it belongs to
    std::uint64_t sequence = 0;
    std::int64_t takenAtMs = 0;
    std::size_t bytes = 0;
    bool headerValid = false;
    std::string error;         //!< why it is unusable, when it is
    //! The payload decodes and the document validates. Cheap enough to run at
    //! start-up for a handful of snapshots; not run for every directory scan.
    bool payloadValid = false;
};

//! The journal for one document target.
class RecoveryStore {
public:
    RecoveryStore() = default;
    explicit RecoveryStore(std::string targetPath) : m_target(std::move(targetPath)) {}

    void setTargetPath(std::string targetPath) {
        m_target = std::move(targetPath);
        m_lastCaptureMs = 0;
        m_sequence = 0;
    }
    const std::string& targetPath() const { return m_target; }
    //! Empty target: the store refuses to capture (there is nowhere honest to put
    //! the file) and never invents a path.
    std::string path() const;
    static std::string pathFor(const std::string& targetPath);

    //! Write a snapshot now. Atomic: a failure leaves the previous snapshot (or
    //! none) intact rather than a half file.
    bool capture(const Document& document, std::int64_t nowMs, std::string* error);

    //! Capture only if `minIntervalMs` has passed since the last capture, or when
    //! `force`. Returns true when a snapshot was written.
    bool captureIfDue(const Document& document, std::int64_t nowMs,
                      std::int64_t minIntervalMs, bool force, std::string* error);

    RecoveryInfo info() const;
    //! Decode the snapshot. `ok` is false for a corrupt or missing snapshot, with
    //! an error that says which; the file is never removed here.
    LoadResult restore() const;

    //! Remove the snapshot (the work is saved, or the artist dropped it).
    void discard();

    bool pending() const;  //!< a snapshot file exists
    std::uint64_t sequence() const { return m_sequence; }
    std::int64_t lastCaptureMs() const { return m_lastCaptureMs; }

    //! Snapshots in `directory` (non-recursive), newest first. Used at start-up;
    //! `*.recover.tmp` leftovers from an interrupted write are ignored.
    static std::vector<RecoveryInfo> scan(const std::string& directory);

private:
    std::string m_target;
    std::int64_t m_lastCaptureMs = 0;
    std::uint64_t m_sequence = 0;
};

}  // namespace koma::doc
