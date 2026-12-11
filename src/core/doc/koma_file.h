// Koma-San — the `.koma` container (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// One file holds the working document: pages, layers, raster tiles, vector
// strokes, storyboard templates and each page's X-sheet section. Format:
//
//   "KOMA" | u16 version | u16 flags | u32 payloadLength | u32 crc32(payload)
//   payload = repeated sections: u32 tag | u32 length | bytes
//   META IDST ASST* (PAGE LAYR (RAST|VECT) XSHT)*
//
// Version 2 stores template layers as references to shared ASST assets instead
// of copying the image into every page; version 3 adds the animation drawing
// links (ALNK) that tie a sheet drawing to the page holding its artwork. A
// version-2 file still opens: it simply has no animation links. Version 1 files
// are refused with a clear message rather than misparsed; nothing has been
// released with them.
//
// Tags are ASCII. Unknown tags are skipped, so a newer file opens in an older
// build without losing the rest of the document; a corrupt CRC, a truncated
// section or a wrong magic is rejected, never half-loaded.
#pragma once

#include "doc/document.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace koma::doc {

inline constexpr std::uint16_t kKomaFormatVersion = 4;
//! Files this build can read: 2 (no animation links), 3, and 4 (page dpi).
inline constexpr std::uint16_t kMinReadableVersion = 2;
inline constexpr char kKomaMagic[4] = {'K', 'O', 'M', 'A'};

struct EncodeResult {
    std::vector<std::uint8_t> bytes;
    bool ok = false;
    std::string error;
};

struct LoadResult {
    Document document;
    bool ok = false;
    std::string error;
    std::uint32_t sectionsSkipped = 0;  //!< unknown sections (forward compatibility)
};

//! Serialise a document. Fails (ok=false) rather than writing a partial file
//! when the document does not validate.
EncodeResult encodeDocument(const Document& document);

LoadResult decodeDocument(const std::uint8_t* data, std::size_t size);

//! File helpers; both report failure instead of throwing.
bool saveDocument(const Document& document, const std::string& path, std::string* error);
LoadResult loadDocument(const std::string& path);

//! CRC-32 (IEEE), exposed because the container's integrity check is part of
//! its contract and is tested directly.
std::uint32_t crc32(const std::uint8_t* data, std::size_t size);

}  // namespace koma::doc
