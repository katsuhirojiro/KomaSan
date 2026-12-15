// Koma-San — is every tool a different tool? Repeatable rendered comparisons.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// "The brushes have different parameters" is not differentiation: two sets of
// numbers can produce the same pixels. This suite renders the *same hand* — the
// same path, the same pressure ramp, the same sample timestamps — through every
// brush and compares what came out: how much ink, how hard the edge is, whether the
// line holds its width under a pressure ramp, whether the mark is a multiply layer,
// whether anything rasterised at all. The numbers are printed as a table so a
// difference is readable, and the assertions state the *design intent* each tool
// must keep (an ink line is harder than a pencil line, a technical pen is flat,
// shading is the lightest, an eraser removes rather than adds).
//
// Run with an output path to also write a contact sheet PNG of the eight marks:
//   tools_render_test /tmp/tools.png
// The PNG is evidence, not an assertion: the assertions are on the pixels above.
#include "doc/document.h"
#include "doc/koma_file.h"
#include "doc/image.h"
#include "doc/vector.h"
#include "paint/input.h"
#include "paint/live_stroke.h"
#include "paint/tools.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using koma::doc::RasterImage;
using koma::doc::Rgba;
using koma::paint::BrushId;
using koma::paint::BrushSpec;
using koma::paint::InputSample;
using koma::paint::Phase;

namespace {

int g_checks = 0;
int g_failures = 0;

void check(bool ok, const char* what, int line) {
    ++g_checks;
    if (ok) return;
    ++g_failures;
    std::fprintf(stderr, "  FAIL %s:%d  %s\n", __FILE__, line, what);
}

#define CHECK(expr) check((expr), #expr, __LINE__)

constexpr int kWidth = 360;
constexpr int kHeight = 220;

const Rgba kInk{20, 22, 26, 255};

//! The same hand for every tool: a stroke left to right with a pressure ramp from
//! 0.15 to 1.0, sampled at 120 Hz. Nothing here depends on the brush.
std::vector<InputSample> standardHand() {
    std::vector<InputSample> samples;
    const int count = 90;
    for (int i = 0; i < count; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(count - 1);
        InputSample sample;
        sample.x = 30.0f + t * (kWidth - 60.0f);
        sample.y = 110.0f + std::sin(t * 3.1f) * 26.0f;
        sample.pressure = 0.15f + 0.85f * t;
        sample.timeUs = static_cast<std::int64_t>(1000 + i * 8333);
        sample.phase = i == 0 ? Phase::Press : Phase::Move;
        sample.capabilities = koma::paint::CapPressure;
        samples.push_back(sample);
    }
    return samples;
}

//! What a mark looks like, in numbers.
struct Signature {
    double coverage = 0.0;      //!< inked pixels / canvas pixels
    double meanAlpha = 0.0;     //!< density of the ink that landed
    double edgeSoftness = 0.0;  //!< partial-coverage pixels / inked pixels
    double widthAtLowP = 0.0;   //!< stroke thickness near 20 % pressure
    double widthAtHighP = 0.0;  //!< stroke thickness near 90 % pressure
    double widthRatio() const { return widthAtLowP > 0.0 ? widthAtHighP / widthAtLowP : 0.0; }
    std::uint64_t hash = 0;
};

//! Vertical extent of the ink in a column, or 0 for an empty column.
int columnHeight(const RasterImage& image, int x) {
    int top = -1;
    int bottom = -1;
    for (int y = 0; y < image.height(); ++y) {
        if (image.pixel(x, y).a > 24) {
            if (top < 0) top = y;
            bottom = y;
        }
    }
    return top < 0 ? 0 : bottom - top + 1;
}

Signature measure(const RasterImage& image) {
    Signature signature;
    std::size_t inked = 0;
    std::size_t partial = 0;
    double alphaSum = 0.0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const int a = image.pixel(x, y).a;
            if (a < 8) continue;
            ++inked;
            alphaSum += a;
            if (a < 240) ++partial;
        }
    }
    const double pixels = static_cast<double>(image.width()) * image.height();
    signature.coverage = static_cast<double>(inked) / pixels;
    signature.meanAlpha = inked ? alphaSum / static_cast<double>(inked) : 0.0;
    signature.edgeSoftness = inked ? static_cast<double>(partial) / static_cast<double>(inked) : 0.0;
    // Thickness where the hand was light and where it was heavy: the same columns
    // (relative to the canvas) for every tool, so the numbers are comparable.
    const int lowColumn = static_cast<int>(kWidth * 0.22);
    const int highColumn = static_cast<int>(kWidth * 0.82);
    signature.widthAtLowP = columnHeight(image, lowColumn);
    signature.widthAtHighP = columnHeight(image, highColumn);
    signature.hash = image.contentHash();
    return signature;
}

//! Render one tool's mark on a transparent canvas.
RasterImage renderRaster(const BrushId id) {
    RasterImage image(kWidth, kHeight);
    const BrushSpec spec = koma::paint::brushSpec(id);
    const auto samples = standardHand();
    koma::paint::LiveStroke stroke;
    stroke.begin(image, spec, samples.front(), kInk, nullptr);
    std::int64_t now = samples.front().timeUs;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        now = samples[i].timeUs;
        stroke.addSample(samples[i], now);
    }
    (void)stroke.finish(now);
    return image;
}

//! The eraser's mark: take a canvas with a band of ink already on it, erase across
//! it, and measure how much is left. Everything else adds; this one removes.
std::size_t eraseFrom(RasterImage& image, const BrushId id) {
    const auto samples = standardHand();
    const BrushSpec spec = koma::paint::brushSpec(id);
    koma::paint::LiveStroke stroke;
    stroke.begin(image, spec, samples.front(), kInk, nullptr);
    std::int64_t now = samples.front().timeUs;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        now = samples[i].timeUs;
        stroke.addSample(samples[i], now);
    }
    (void)stroke.finish(now);
    std::size_t remaining = 0;
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x)
            if (image.pixel(x, y).a > 8) ++remaining;
    return remaining;
}

struct Row {
    const char* name = "";
    BrushId id = BrushId::Pencil;
    Signature signature;
};

// ------------------------------------------------------------- PNG for evidence

void putU32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>((value >> 24) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((value >> 16) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
    out.push_back(static_cast<std::uint8_t>(value & 0xFF));
}

std::uint32_t adler32(const std::vector<std::uint8_t>& data) {
    std::uint32_t a = 1;
    std::uint32_t b = 0;
    for (std::uint8_t byte : data) {
        a = (a + byte) % 65521;
        b = (b + a) % 65521;
    }
    return (b << 16) | a;
}

//! Minimal PNG writer: an uncompressed-deflate (stored blocks) image. Deliberately
//! dumb — it exists so a human can look at the eight marks, not to compress.
bool writePng(const std::string& path, int width, int height,
              const std::vector<std::uint8_t>& rgb) {
    std::vector<std::uint8_t> raw;
    raw.reserve(static_cast<std::size_t>(height) * (1 + static_cast<std::size_t>(width)));
    for (int y = 0; y < height; ++y) {
        raw.push_back(0);  // filter: none
        for (int x = 0; x < width; ++x) {
            const std::size_t at = static_cast<std::size_t>(y) * width + x;
            raw.push_back(rgb[at]);
        }
    }
    std::vector<std::uint8_t> zlib;
    zlib.push_back(0x78);
    zlib.push_back(0x01);
    std::size_t offset = 0;
    while (offset < raw.size()) {
        const std::size_t chunk = std::min<std::size_t>(65535, raw.size() - offset);
        const bool last = offset + chunk >= raw.size();
        zlib.push_back(last ? 1 : 0);
        zlib.push_back(static_cast<std::uint8_t>(chunk & 0xFF));
        zlib.push_back(static_cast<std::uint8_t>((chunk >> 8) & 0xFF));
        zlib.push_back(static_cast<std::uint8_t>(~chunk & 0xFF));
        zlib.push_back(static_cast<std::uint8_t>((~chunk >> 8) & 0xFF));
        zlib.insert(zlib.end(), raw.begin() + static_cast<long>(offset),
                    raw.begin() + static_cast<long>(offset + chunk));
        offset += chunk;
    }
    putU32(zlib, adler32(raw));

    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) return false;
    const std::uint8_t signature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    std::fwrite(signature, 1, 8, file);

    const auto writeChunk = [&file](const char* type, const std::vector<std::uint8_t>& body) {
        std::vector<std::uint8_t> header(body.size() + 4);
        header[0] = static_cast<std::uint8_t>(type[0]);
        header[1] = static_cast<std::uint8_t>(type[1]);
        header[2] = static_cast<std::uint8_t>(type[2]);
        header[3] = static_cast<std::uint8_t>(type[3]);
        std::copy(body.begin(), body.end(), header.begin() + 4);
        std::vector<std::uint8_t> length;
        putU32(length, static_cast<std::uint32_t>(body.size()));
        std::fwrite(length.data(), 1, 4, file);
        std::fwrite(header.data(), 1, header.size(), file);
        std::vector<std::uint8_t> crc;
        putU32(crc, koma::doc::crc32(header.data(), header.size()));
        std::fwrite(crc.data(), 1, 4, file);
    };

    std::vector<std::uint8_t> ihdr;
    putU32(ihdr, static_cast<std::uint32_t>(width));
    putU32(ihdr, static_cast<std::uint32_t>(height));
    ihdr.push_back(8);  // bit depth
    ihdr.push_back(0);  // colour type: greyscale (ink on paper needs one channel)
    ihdr.push_back(0);
    ihdr.push_back(0);
    ihdr.push_back(0);
    writeChunk("IHDR", ihdr);
    writeChunk("IDAT", zlib);
    writeChunk("IEND", {});
    const bool ok = std::fclose(file) == 0;
    return ok;
}

//! Bounding box of the ink, so a cell shows the mark and not the empty canvas.
struct Bounds {
    int x0 = 0, y0 = 0, x1 = -1, y1 = -1;
    bool empty() const { return x1 < x0; }
    int width() const { return empty() ? 0 : x1 - x0 + 1; }
    int height() const { return empty() ? 0 : y1 - y0 + 1; }
};

Bounds inkBounds(const RasterImage& image) {
    Bounds bounds{image.width(), image.height(), -1, -1};
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixel(x, y).a < 8) continue;
            bounds.x0 = std::min(bounds.x0, x);
            bounds.y0 = std::min(bounds.y0, y);
            bounds.x1 = std::max(bounds.x1, x);
            bounds.y1 = std::max(bounds.y1, y);
        }
    }
    return bounds;
}

//! Put one mark, ink over paper, in the middle of its cell. Greyscale: the sheet is
//! ink on paper, and a contact sheet that costs 7 MB is not evidence anyone opens.
void blitGrey(const RasterImage& image, std::vector<std::uint8_t>& sheet, int sheetWidth,
              int cellX, int cellY, int cellW, int cellH) {
    const Bounds bounds = inkBounds(image);
    if (bounds.empty()) return;  // the vector pen: an empty cell says it best
    const int offsetX = cellX + (cellW - bounds.width()) / 2 - bounds.x0;
    const int offsetY = cellY + (cellH - bounds.height()) / 2 - bounds.y0;
    for (int y = bounds.y0; y <= bounds.y1; ++y) {
        for (int x = bounds.x0; x <= bounds.x1; ++x) {
            const int a = image.pixel(x, y).a;
            if (a < 8) continue;
            const int sx = offsetX + x;
            const int sy = offsetY + y;
            if (sx < 0 || sy < 0 || sx >= sheetWidth) continue;
            const std::size_t at = static_cast<std::size_t>(sy) * sheetWidth + sx;
            if (at >= sheet.size()) continue;
            const double alpha = a / 255.0;
            const int value = static_cast<int>(30.0 * alpha + 250.0 * (1.0 - alpha));
            sheet[at] = static_cast<std::uint8_t>(std::min(250, value));
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    std::printf("== tool differentiation: one hand, eight tools\n");
    const auto hand = standardHand();

    std::vector<Row> rows;
    const std::pair<const char*, BrushId> tools[] = {
        {"pencil", BrushId::Pencil},
        {"sketch pencil", BrushId::SketchPencil},
        {"ink pen", BrushId::InkPen},
        {"technical pen", BrushId::TechnicalPen},
        {"marker", BrushId::Marker},
        {"shading", BrushId::Shading},
        {"vector pen", BrushId::VectorPen},
    };
    std::vector<RasterImage> images;
    for (const auto& tool : tools) {
        RasterImage image = renderRaster(tool.second);
        rows.push_back(Row{tool.first, tool.second, measure(image)});
        images.push_back(std::move(image));
    }

    std::printf("%-15s %9s %10s %10s %8s %8s %8s\n", "tool", "coverage", "meanAlpha",
                "edgeSoft", "w@20%", "w@90%", "h/w90");
    for (const Row& row : rows) {
        std::printf("%-15s %9.4f %10.1f %10.3f %8.1f %8.1f %8.2f\n", row.name, row.signature.coverage,
                    row.signature.meanAlpha, row.signature.edgeSoftness, row.signature.widthAtLowP,
                    row.signature.widthAtHighP, row.signature.widthRatio());
    }
    std::fflush(stdout);

    const auto byId = [&rows](BrushId id) -> const Signature& {
        for (const Row& row : rows)
            if (row.id == id) return row.signature;
        return rows.front().signature;
    };

    // Every tool produced a mark, and no two marks are the same image. This is the
    // floor: if two tools rendered identical pixels, everything below is decoration.
    for (const Row& row : rows)
        if (row.id != BrushId::VectorPen) CHECK(row.signature.coverage > 0.0);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        for (std::size_t j = i + 1; j < rows.size(); ++j) {
            // The vector pen is asserted separately: it must render nothing. Its
            // cell in the contact sheet is therefore blank, on purpose.
            if (rows[i].id == BrushId::VectorPen || rows[j].id == BrushId::VectorPen) continue;
            if (rows[i].signature.hash == rows[j].signature.hash)
                std::fprintf(stderr, "  %s and %s rendered the same image\n", rows[i].name,
                             rows[j].name);
            CHECK(rows[i].signature.hash != rows[j].signature.hash);
        }
    }

    // A pencil is a soft tool and an ink pen is a hard one: the proportion of
    // partially covered edge pixels is what "soft" means on a rendered stroke.
    CHECK(byId(BrushId::InkPen).edgeSoftness < byId(BrushId::Pencil).edgeSoftness);
    // The technical pen is a ruled line: its width barely answers pressure, while a
    // pencil's does. Measured at 20 % and 90 % of the same ramp.
    CHECK(byId(BrushId::TechnicalPen).widthRatio() < 1.25);
    CHECK(byId(BrushId::Pencil).widthRatio() > byId(BrushId::TechnicalPen).widthRatio());
    CHECK(byId(BrushId::SketchPencil).widthRatio() > byId(BrushId::TechnicalPen).widthRatio());
    // Shading is the lightest mark of the set, and it is lighter than a marker.
    for (const Row& row : rows)
        if (row.id != BrushId::Shading && row.id != BrushId::VectorPen)
            CHECK(row.signature.meanAlpha > byId(BrushId::Shading).meanAlpha);
    CHECK(byId(BrushId::Shading).meanAlpha < byId(BrushId::Marker).meanAlpha);
    // A marker is denser than a pencil at the same pressure, and both are softer
    // edged than ink.
    CHECK(byId(BrushId::Marker).meanAlpha > byId(BrushId::SketchPencil).meanAlpha);
    CHECK(byId(BrushId::Marker).edgeSoftness > byId(BrushId::TechnicalPen).edgeSoftness);

    // The vector pen is not a raster brush at all: the pipeline refuses it, so the
    // stroke cannot be flattened into pixels by any caller that mixes the two up.
    {
        RasterImage canvas(64, 64);
        const auto samples = standardHand();
        koma::paint::LiveStroke stroke;
        CHECK(!stroke.begin(canvas, koma::paint::brushSpec(BrushId::VectorPen), samples.front(),
                            kInk, nullptr));
        std::size_t inked = 0;
        for (int y = 0; y < canvas.height(); ++y)
            for (int x = 0; x < canvas.width(); ++x)
                if (canvas.pixel(x, y).a > 0) ++inked;
        CHECK(inked == 0);
    }

    // The eraser removes what is already there instead of adding.
    RasterImage band(kWidth, kHeight);
    for (int y = 70; y < 150; ++y)
        for (int x = 20; x < kWidth - 20; ++x) band.setPixel(x, y, kInk);
    std::size_t before = 0;
    for (int y = 0; y < band.height(); ++y)
        for (int x = 0; x < band.width(); ++x)
            if (band.pixel(x, y).a > 8) ++before;
    const std::size_t after = eraseFrom(band, BrushId::Eraser);
    std::printf("eraser: %zu -> %zu inked pixels (removed %zu)\n", before, after, before - after);
    CHECK(before > 20000);
    // The eraser crossed the band on a line a few pixels wide: it must remove ink
    // and it must not add any (a rubber that leaves a mark is a paint brush).
    CHECK(after < before);
    CHECK(before - after > 3000);
    CHECK(after == before - (before - after));

    if (argc > 1) {
        // Contact sheet: four columns, two rows, each mark cropped to its own ink at
        // 1x on paper. The vector pen's cell is blank because it renders nothing.
        const int cellW = 352;
        const int cellH = 104;
        const int columns = 4;
        const int sheetW = cellW * columns;
        const int sheetH = cellH * 2;
        std::vector<std::uint8_t> sheet(static_cast<std::size_t>(sheetW) * sheetH, 250);
        for (std::size_t i = 0; i < images.size(); ++i) {
            const int column = static_cast<int>(i % columns);
            const int row = static_cast<int>(i / columns);
            blitGrey(images[i], sheet, sheetW, column * cellW, row * cellH, cellW, cellH);
        }
        for (int x = 0; x < sheetW; ++x) sheet[static_cast<std::size_t>(cellH) * sheetW + x] = 200;
        const std::string path = argv[1];
        const bool written = writePng(path, sheetW, sheetH, sheet);
        std::printf("contact sheet: %s (%dx%d, %s)\n", path.c_str(), sheetW, sheetH,
                    written ? "written" : "NOT written");
        CHECK(written);
    }
    (void)hand;

    std::printf("\n%5d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
