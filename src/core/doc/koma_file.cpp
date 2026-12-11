// Koma-San — the `.koma` container implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "doc/koma_file.h"

#include "animation/xsheet/serialise.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <utility>

namespace koma::doc {
namespace {

constexpr std::uint32_t tag(char a, char b, char c, char d) {
    return static_cast<std::uint32_t>(static_cast<std::uint8_t>(a)) |
           (static_cast<std::uint32_t>(static_cast<std::uint8_t>(b)) << 8) |
           (static_cast<std::uint32_t>(static_cast<std::uint8_t>(c)) << 16) |
           (static_cast<std::uint32_t>(static_cast<std::uint8_t>(d)) << 24);
}

constexpr std::uint32_t kTagMeta = tag('M', 'E', 'T', 'A');
constexpr std::uint32_t kTagPage = tag('P', 'A', 'G', 'E');
constexpr std::uint32_t kTagLayer = tag('L', 'A', 'Y', 'R');
constexpr std::uint32_t kTagRaster = tag('R', 'A', 'S', 'T');
constexpr std::uint32_t kTagVector = tag('V', 'E', 'C', 'T');
constexpr std::uint32_t kTagSheet = tag('X', 'S', 'H', 'T');
//! Animation drawing links (format 3): which page holds each drawing's artwork.
constexpr std::uint32_t kTagAnimLink = tag('A', 'L', 'N', 'K');
constexpr std::uint32_t kTagAsset = tag('A', 'S', 'S', 'T');

class Writer {
public:
    void u8(std::uint8_t value) { m_bytes.push_back(value); }
    void u16(std::uint16_t value) {
        u8(static_cast<std::uint8_t>(value & 0xff));
        u8(static_cast<std::uint8_t>((value >> 8) & 0xff));
    }
    void u32(std::uint32_t value) {
        for (int i = 0; i < 4; ++i) u8(static_cast<std::uint8_t>((value >> (8 * i)) & 0xff));
    }
    void i32(std::int32_t value) { u32(static_cast<std::uint32_t>(value)); }
    void f32(float value) {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof bits);
        u32(bits);
    }
    void str(const std::string& text) {
        u16(static_cast<std::uint16_t>(text.size()));
        m_bytes.insert(m_bytes.end(), text.begin(), text.end());
    }
    void raw(const std::uint8_t* data, std::size_t size) {
        m_bytes.insert(m_bytes.end(), data, data + size);
    }

    std::vector<std::uint8_t>& bytes() { return m_bytes; }

private:
    std::vector<std::uint8_t> m_bytes;
};

//! Runs of identical pixels, which is what line art on a blank page looks like.
std::vector<std::uint8_t> packRle(const TileData& tile) {
    std::vector<std::uint8_t> out;
    out.reserve(tile.size() / 4);
    std::size_t i = 0;
    while (i < tile.size()) {
        std::size_t run = 1;
        while (run < 255 && i + run * 4 + 3 < tile.size() &&
               std::memcmp(&tile[i], &tile[i + run * 4], 4) == 0)
            ++run;
        out.push_back(static_cast<std::uint8_t>(run));
        out.insert(out.end(), &tile[i], &tile[i] + 4);
        i += run * 4;
    }
    return out;
}

bool unpackRle(const std::uint8_t* data, std::size_t size, TileData& tile) {
    tile.assign(static_cast<std::size_t>(RasterImage::kTile) * RasterImage::kTile * 4, 0);
    std::size_t out = 0;
    std::size_t in = 0;
    while (in + 5 <= size) {
        const int run = data[in];
        if (out + static_cast<std::size_t>(run) * 4 > tile.size()) return false;
        for (int i = 0; i < run; ++i) {
            std::memcpy(&tile[out], &data[in + 1], 4);
            out += 4;
        }
        in += 5;
    }
    return out == tile.size();
}

class Reader {
public:
    Reader(const std::uint8_t* data, std::size_t size) : m_data(data), m_size(size) {}

    bool ok() const { return m_ok; }
    std::size_t remaining() const { return m_size - m_pos; }
    std::size_t position() const { return m_pos; }

    std::uint8_t u8() {
        if (m_pos + 1 > m_size) {
            m_ok = false;
            return 0;
        }
        return m_data[m_pos++];
    }
    std::uint16_t u16() {
        const std::uint16_t lo = u8();
        const std::uint16_t hi = u8();
        return static_cast<std::uint16_t>(lo | (hi << 8));
    }
    std::uint32_t u32() {
        std::uint32_t value = 0;
        for (int i = 0; i < 4; ++i)
            value |= static_cast<std::uint32_t>(u8()) << (8 * i);
        return value;
    }
    std::int32_t i32() { return static_cast<std::int32_t>(u32()); }
    float f32() {
        const std::uint32_t bits = u32();
        float value = 0.0f;
        std::memcpy(&value, &bits, sizeof value);
        return value;
    }
    std::string str() {
        const std::uint16_t size = u16();
        if (m_pos + size > m_size) {
            m_ok = false;
            return {};
        }
        std::string text(reinterpret_cast<const char*>(m_data + m_pos), size);
        m_pos += size;
        return text;
    }
    const std::uint8_t* take(std::size_t size) {
        if (m_pos + size > m_size) {
            m_ok = false;
            return nullptr;
        }
        const std::uint8_t* at = m_data + m_pos;
        m_pos += size;
        return at;
    }
    void skip(std::size_t size) {
        if (m_pos + size > m_size) {
            m_ok = false;
            return;
        }
        m_pos += size;
    }

private:
    const std::uint8_t* m_data = nullptr;
    std::size_t m_size = 0;
    std::size_t m_pos = 0;
    bool m_ok = true;
};

//! Writes `tiles` of one image as (count, then coord + encoding + bytes).
void writeTiles(Writer& out, const RasterImage& image) {
    out.u32(static_cast<std::uint32_t>(image.tiles().size()));
    for (const TileCoord& coord : image.tiles()) {
        const TileData& tile = image.tile(coord);
        const std::vector<std::uint8_t> packed = packRle(tile);
        const bool useRle = packed.size() < tile.size();
        out.i32(coord.x);
        out.i32(coord.y);
        out.u8(useRle ? 1u : 0u);
        out.u32(static_cast<std::uint32_t>(useRle ? packed.size() : tile.size()));
        out.raw(useRle ? packed.data() : tile.data(), useRle ? packed.size() : tile.size());
    }
}

bool readTiles(Reader& in, RasterImage& image) {
    const std::uint32_t counts = in.u32();
    if (!in.ok() || counts > 1u << 22) return false;
    for (std::uint32_t i = 0; i < counts; ++i) {
        const std::int32_t x = in.i32();
        const std::int32_t y = in.i32();
        const std::uint8_t encoding = in.u8();
        const std::uint32_t length = in.u32();
        if (!in.ok()) return false;
        const std::uint8_t* bytes = in.take(length);
        if (!bytes) return false;
        TileData tile;
        if (encoding == 1) {
            if (!unpackRle(bytes, length, tile)) return false;
        } else if (encoding == 0) {
            const std::size_t expected = static_cast<std::size_t>(RasterImage::kTile) *
                                         RasterImage::kTile * 4;
            if (length != expected) return false;
            tile.assign(bytes, bytes + length);
        } else {
            return false;
        }
        image.setTile(TileCoord{x, y}, tile);
    }
    return in.ok();
}

Page* findPage(Document& document, std::uint32_t index) {
    return document.pageAt(static_cast<int>(index));
}

}  // namespace

std::uint32_t crc32(const std::uint8_t* data, std::size_t size) {
    static std::uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1u) ? 0xedb88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        ready = true;
    }
    std::uint32_t crc = 0xffffffffu;
    for (std::size_t i = 0; i < size; ++i)
        crc = table[(crc ^ data[i]) & 0xffu] ^ (crc >> 8);
    return crc ^ 0xffffffffu;
}

EncodeResult encodeDocument(const Document& document) {
    EncodeResult result;
    std::string problem;
    if (!document.validate(&problem)) {
        result.error = "document does not validate: " + problem;
        return result;
    }

    Writer payload;

    // --- META -----------------------------------------------------------
    Writer meta;
    meta.str(document.metadata.title);
    meta.str(document.metadata.author);
    meta.str(document.metadata.created);
    meta.str(document.metadata.modified);
    meta.u16(document.metadata.formatVersion);
    meta.u8(static_cast<std::uint8_t>(document.kind));
    meta.u32(document.nextPageId());
    meta.u32(document.nextLayerId());
    meta.u32(document.nextAssetId());
    payload.u32(kTagMeta);
    payload.u32(static_cast<std::uint32_t>(meta.bytes().size()));
    payload.raw(meta.bytes().data(), meta.bytes().size());

    // --- ASST: one section per shared asset, written once ---
    for (const Asset& asset : document.assets) {
        Writer aw;
        aw.u32(asset.id);
        aw.str(asset.name);
        aw.u32(static_cast<std::uint32_t>(asset.image.width()));
        aw.u32(static_cast<std::uint32_t>(asset.image.height()));
        writeTiles(aw, asset.image);
        payload.u32(kTagAsset);
        payload.u32(static_cast<std::uint32_t>(aw.bytes().size()));
        payload.raw(aw.bytes().data(), aw.bytes().size());
    }

    for (std::size_t p = 0; p < document.pages.size(); ++p) {
        const Page& page = document.pages[p];

        Writer header;
        header.u32(page.id);
        header.str(page.name);
        header.u32(static_cast<std::uint32_t>(page.width));
        header.u32(static_cast<std::uint32_t>(page.height));
        header.u16(static_cast<std::uint16_t>(std::clamp(page.dpi, 1, 2400)));
        header.u32(static_cast<std::uint32_t>(page.layers.size()));
        payload.u32(kTagPage);
        payload.u32(static_cast<std::uint32_t>(header.bytes().size()));
        payload.raw(header.bytes().data(), header.bytes().size());

        for (const Layer& layer : page.layers) {
            Writer lw;
            lw.u32(static_cast<std::uint32_t>(p));
            lw.u32(layer.id);
            lw.str(layer.name);
            lw.u8(static_cast<std::uint8_t>(layer.kind));
            lw.u8(static_cast<std::uint8_t>(layer.blend));
            lw.u16(static_cast<std::uint16_t>(layer.opacity * 1000.0f + 0.5f));
            lw.u8(static_cast<std::uint8_t>((layer.visible ? 1u : 0u) | (layer.locked ? 2u : 0u)));
            lw.u32(layer.templateAssetId);
            payload.u32(kTagLayer);
            payload.u32(static_cast<std::uint32_t>(lw.bytes().size()));
            payload.raw(lw.bytes().data(), lw.bytes().size());

            if (layer.isVector()) {
                Writer vw;
                vw.u32(static_cast<std::uint32_t>(p));
                vw.u32(layer.id);
                vw.u32(static_cast<std::uint32_t>(layer.strokes.size()));
                for (const VectorStroke& stroke : layer.strokes) {
                    vw.u32(stroke.id);
                    vw.u16(stroke.tool);
                    vw.u8(stroke.flags);
                    vw.u32(static_cast<std::uint32_t>(stroke.points.size()));
                    for (const VectorPoint& point : stroke.points) {
                        vw.f32(point.x);
                        vw.f32(point.y);
                        vw.f32(point.radius);
                        vw.f32(point.alpha);
                        vw.f32(point.pressure);
                    }
                }
                payload.u32(kTagVector);
                payload.u32(static_cast<std::uint32_t>(vw.bytes().size()));
                payload.raw(vw.bytes().data(), vw.bytes().size());
            } else if (!layer.raster.empty()) {
                Writer rw;
                rw.u32(static_cast<std::uint32_t>(p));
                rw.u32(layer.id);
                writeTiles(rw, layer.raster);
                payload.u32(kTagRaster);
                payload.u32(static_cast<std::uint32_t>(rw.bytes().size()));
                payload.raw(rw.bytes().data(), rw.bytes().size());
            }
        }

        // The sheet section keeps the same bytes (a serialised `anim::Scene`),
        // so a format-2 file reads back into the same structure it always did;
        // what changed in memory is that the document now owns the live scene.
        if (page.scene) {
            const std::vector<std::uint8_t> sheet = anim::serialiseScene(*page.scene);
            Writer sw;
            sw.u32(static_cast<std::uint32_t>(p));
            sw.u32(static_cast<std::uint32_t>(sheet.size()));
            payload.u32(kTagSheet);
            payload.u32(static_cast<std::uint32_t>(sw.bytes().size() + sheet.size()));
            payload.raw(sw.bytes().data(), sw.bytes().size());
            payload.raw(sheet.data(), sheet.size());
        }

        if (!page.drawingLinks.empty()) {
            Writer aw;
            aw.u32(static_cast<std::uint32_t>(p));
            aw.u32(static_cast<std::uint32_t>(page.drawingLinks.size()));
            for (const AnimationLink& link : page.drawingLinks) {
                aw.u32(link.drawing);
                aw.u32(link.artworkPageId);
            }
            payload.u32(kTagAnimLink);
            payload.u32(static_cast<std::uint32_t>(aw.bytes().size()));
            payload.raw(aw.bytes().data(), aw.bytes().size());
        }
    }

    const std::vector<std::uint8_t>& body = payload.bytes();
    Writer file;
    file.raw(reinterpret_cast<const std::uint8_t*>(kKomaMagic), 4);
    file.u16(kKomaFormatVersion);
    file.u16(0);
    file.u32(static_cast<std::uint32_t>(body.size()));
    file.u32(crc32(body.data(), body.size()));
    file.raw(body.data(), body.size());

    result.bytes = std::move(file.bytes());
    result.ok = true;
    return result;
}

LoadResult decodeDocument(const std::uint8_t* data, std::size_t size) {
    LoadResult result;
    if (!data || size < 16) {
        result.error = "file too small to be a .koma document";
        return result;
    }
    if (std::memcmp(data, kKomaMagic, 4) != 0) {
        result.error = "wrong magic: not a .koma document";
        return result;
    }
    Reader header(data, size);
    header.skip(4);
    const std::uint16_t version = header.u16();
    header.u16();  // flags
    const std::uint32_t payloadLength = header.u32();
    const std::uint32_t expectedCrc = header.u32();
    // Version 3 added animation drawing links; a version-2 file has none and is
    // read normally. Anything older or newer is refused explicitly.
    if (version < kMinReadableVersion || version > kKomaFormatVersion) {
        result.error = (version > kKomaFormatVersion ? "file format version " : "obsolete file format version ") +
                       std::to_string(version) + "; this build reads versions " +
                       std::to_string(kMinReadableVersion) + " to " +
                       std::to_string(kKomaFormatVersion);
        return result;
    }
    if (size < 16 + payloadLength) {
        result.error = "truncated: header says " + std::to_string(payloadLength) +
                       " payload bytes, file has " + std::to_string(size - 16);
        return result;
    }
    const std::uint8_t* payload = data + 16;
    if (crc32(payload, payloadLength) != expectedCrc) {
        result.error = "checksum mismatch: the file is corrupt";
        return result;
    }

    Document& document = result.document;
    Reader reader(payload, payloadLength);
    while (reader.remaining() >= 8) {
        const std::uint32_t sectionTag = reader.u32();
        const std::uint32_t sectionLength = reader.u32();
        if (!reader.ok() || reader.remaining() < sectionLength) {
            result.error = "truncated section at byte " + std::to_string(reader.position());
            return result;
        }
        const std::uint8_t* section = reader.take(sectionLength);
        Reader body(section, sectionLength);

        switch (sectionTag) {
        case kTagMeta: {
            document.metadata.title = body.str();
            document.metadata.author = body.str();
            document.metadata.created = body.str();
            document.metadata.modified = body.str();
            document.metadata.formatVersion = body.u16();
            document.kind = static_cast<DocumentKind>(body.u8());
            const std::uint32_t nextPage = body.u32();
            const std::uint32_t nextLayer = body.u32();
            const std::uint32_t nextAsset = body.u32();
            document.reserveIds(nextPage, nextLayer, nextAsset);
            break;
        }
        case kTagAsset: {
            Asset asset;
            asset.id = body.u32();
            asset.name = body.str();
            const int width = static_cast<int>(body.u32());
            const int height = static_cast<int>(body.u32());
            if (!body.ok() || width <= 0 || height <= 0) {
                result.error = "malformed asset header at byte " +
                               std::to_string(reader.position());
                return result;
            }
            asset.image.resize(width, height);
            if (!readTiles(body, asset.image)) {
                result.error = "corrupt or truncated asset tiles";
                return result;
            }
            if (asset.id == 0 || document.assetById(asset.id) != nullptr) {
                result.error = "asset section has an unusable id";
                return result;
            }
            document.assets.push_back(std::move(asset));
            break;
        }
        case kTagPage: {
            Page page;
            page.id = body.u32();
            page.name = body.str();
            page.width = static_cast<int>(body.u32());
            page.height = static_cast<int>(body.u32());
            // Version 4 writes the intended print resolution here; older files
            // simply have none, and 72 dpi is the honest default for them.
            if (version >= 4) page.dpi = static_cast<int>(body.u16());
            body.u32();  // layer count: layers arrive as their own sections
            document.pages.push_back(std::move(page));
            break;
        }
        case kTagLayer: {
            const std::uint32_t pageIndex = body.u32();
            Layer layer;
            layer.id = body.u32();
            layer.name = body.str();
            layer.kind = static_cast<LayerKind>(body.u8());
            layer.blend = static_cast<BlendMode>(body.u8());
            layer.opacity = static_cast<float>(body.u16()) / 1000.0f;
            const std::uint8_t flags = body.u8();
            layer.visible = (flags & 1u) != 0;
            layer.locked = (flags & 2u) != 0;
            layer.templateAssetId = body.u32();
            Page* page = findPage(document, pageIndex);
            if (!page) {
                result.error = "layer refers to missing page " + std::to_string(pageIndex);
                return result;
            }
            if (!layer.isVector() && !layer.isTemplate())
                layer.raster.resize(page->width, page->height);
            page->layers.push_back(std::move(layer));
            break;
        }
        case kTagVector: {
            const std::uint32_t pageIndex = body.u32();
            const std::uint32_t layerId = body.u32();
            const std::uint32_t strokeCount = body.u32();
            Page* page = findPage(document, pageIndex);
            Layer* layer = page ? page->layerById(layerId) : nullptr;
            if (!layer) {
                result.error = "vector section refers to a missing layer";
                return result;
            }
            layer->strokes.reserve(strokeCount);
            for (std::uint32_t s = 0; s < strokeCount && body.ok(); ++s) {
                VectorStroke stroke;
                stroke.id = body.u32();
                stroke.tool = body.u16();
                stroke.flags = body.u8();
                const std::uint32_t points = body.u32();
                stroke.points.reserve(points);
                for (std::uint32_t i = 0; i < points && body.ok(); ++i) {
                    VectorPoint point;
                    point.x = body.f32();
                    point.y = body.f32();
                    point.radius = body.f32();
                    point.alpha = body.f32();
                    point.pressure = body.f32();
                    stroke.points.push_back(point);
                }
                layer->strokes.push_back(std::move(stroke));
            }
            break;
        }
        case kTagRaster: {
            const std::uint32_t pageIndex = body.u32();
            const std::uint32_t layerId = body.u32();
            Page* page = findPage(document, pageIndex);
            Layer* layer = page ? page->layerById(layerId) : nullptr;
            if (!layer) {
                result.error = "raster section refers to a missing layer";
                return result;
            }
            if (!readTiles(body, layer->raster)) {
                result.error = "corrupt or truncated raster tiles";
                return result;
            }
            break;
        }
        case kTagSheet: {
            const std::uint32_t pageIndex = body.u32();
            const std::uint32_t length = body.u32();
            const std::uint8_t* bytes = body.take(length);
            if (!body.ok() || !bytes) {
                result.error = "truncated sheet section";
                return result;
            }
            Page* page = findPage(document, pageIndex);
            if (!page) {
                result.error = "sheet section refers to a missing page";
                return result;
            }
            anim::DeserialiseResult sheet = anim::deserialiseScene(bytes, length);
            if (!sheet.ok()) {
                result.error = "unreadable X-sheet on page " + std::to_string(pageIndex) + ": " +
                               sheet.error.message;
                return result;
            }
            page->scene = std::move(*sheet.scene);
            break;
        }
        case kTagAnimLink: {
            const std::uint32_t pageIndex = body.u32();
            const std::uint32_t count = body.u32();
            Page* page = findPage(document, pageIndex);
            if (!page) {
                result.error = "animation link section refers to a missing page";
                return result;
            }
            if (!page->scene) {
                result.error = "animation link section on a page with no X-sheet";
                return result;
            }
            for (std::uint32_t i = 0; i < count && body.ok(); ++i) {
                AnimationLink link;
                link.drawing = body.u32();
                link.artworkPageId = body.u32();
                page->drawingLinks.push_back(link);
            }
            break;
        }
        default:
            ++result.sectionsSkipped;  // forward compatibility: skip, do not fail
            break;
        }

        if (!body.ok()) {
            result.error = "malformed section " + std::to_string(sectionTag);
            return result;
        }
    }

    std::string problem;
    if (!document.validate(&problem)) {
        result.error = "loaded document does not validate: " + problem;
        return result;
    }
    // Ids must stay above everything that was loaded, or a new page could
    // collide with an existing one.
    std::uint32_t maxPage = 0;
    std::uint32_t maxLayer = 0;
    for (const Page& page : document.pages) {
        maxPage = std::max(maxPage, page.id);
        for (const Layer& layer : page.layers) maxLayer = std::max(maxLayer, layer.id);
    }
    document.reserveIds(std::max(document.nextPageId(), maxPage + 1),
                        std::max(document.nextLayerId(), maxLayer + 1));
    for (const Page& page : document.pages)
        for (const Layer& layer : page.layers) layer.raster.clearDirty();

    result.ok = true;
    return result;
}

bool saveDocument(const Document& document, const std::string& path, std::string* error) {
    const EncodeResult encoded = encodeDocument(document);
    if (!encoded.ok) {
        if (error) *error = encoded.error;
        return false;
    }
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) {
        if (error) *error = "cannot open " + path + " for writing";
        return false;
    }
    const std::size_t written =
        std::fwrite(encoded.bytes.data(), 1, encoded.bytes.size(), file);
    const bool flushed = std::fclose(file) == 0;
    if (written != encoded.bytes.size() || !flushed) {
        if (error) *error = "short write to " + path;
        return false;
    }
    if (error) error->clear();
    return true;
}

LoadResult loadDocument(const std::string& path) {
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) {
        LoadResult result;
        result.error = "cannot open " + path;
        return result;
    }
    std::vector<std::uint8_t> bytes;
    std::uint8_t buffer[64 * 1024];
    std::size_t read = 0;
    while ((read = std::fread(buffer, 1, sizeof buffer, file)) > 0)
        bytes.insert(bytes.end(), buffer, buffer + read);
    std::fclose(file);
    return decodeDocument(bytes.data(), bytes.size());
}

}  // namespace koma::doc
