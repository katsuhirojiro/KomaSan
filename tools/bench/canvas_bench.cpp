// Koma-San — canvas rendering and memory benchmarks (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The requirement was explicit: measure rendering and memory, not only how small
// the document file is. This bench therefore runs the *same* code the Qt item
// runs - canvas::Renderer::prepare over the real document and the real tile
// cache - and reports:
//
//   1  what a first frame costs on a page of each size,
//   2  what a stroke costs to display (tiles recomposited, not the whole page),
//   3  what panning, zooming and rotating cost once the cache is warm,
//   4  the memory the cache and the document actually hold, and how the budget
//      evicts on a page far larger than the budget.
//
// Numbers are host numbers. The container this runs in is not the Redmi Pad SE;
// nothing here is a device claim (docs 18 §9).
#include "canvas/camera.h"
#include "canvas/compositor.h"
#include "canvas/renderer.h"
#include "canvas/tile_cache.h"
#include "doc/document.h"
#include "doc/history.h"
#include "doc/layer_ops.h"
#include "paint/live_stroke.h"
#include "paint/tools.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace koma;
using Clock = std::chrono::steady_clock;

namespace {

double msSince(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

std::size_t tileBytes(const doc::Page& page) {
    std::size_t bytes = 0;
    for (const doc::Layer& layer : page.layers) {
        for (const doc::TileCoord& coord : layer.raster.tiles()) {
            bytes += layer.raster.tile(coord).size();
        }
    }
    return bytes;
}

std::size_t tileCount(const doc::Page& page) {
    std::size_t count = 0;
    for (const doc::Layer& layer : page.layers) count += layer.raster.tiles().size();
    return count;
}

paint::InputSample sampleAt(float x, float y, std::int64_t timeUs) {
    paint::InputSample s;
    s.x = x;
    s.y = y;
    s.timeUs = timeUs;
    s.pressure = 1.0f;
    s.kind = paint::PointerKind::Stylus;
    s.capabilities = paint::CapPressure;
    return s;
}

//! One stroke through the real pipeline. Returns the *union* of every rectangle
//! the stroke reported - that is what a display layer has to repaint, not the
//! last sample's tail.
doc::Rect paintStroke(doc::RasterImage& target, float x0, float y0, float x1, float y1,
                      int samples, std::int64_t startUs = 0,
                      doc::TileRecorder* recorder = nullptr) {
    paint::LiveStroke stroke;
    doc::TileRecorder own(target);
    doc::TileRecorder& rec = recorder ? *recorder : own;
    const doc::Rgba colour{30, 30, 34, 255};
    stroke.begin(target, paint::brushSpec(paint::BrushId::InkPen), sampleAt(x0, y0, startUs),
                 colour, &rec);
    doc::Rect all{};
    for (int i = 1; i <= samples; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(samples);
        const paint::LiveStroke::Update update =
            stroke.addSample(sampleAt(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, startUs + i * 8000),
                             startUs + i * 8000);
        all = doc::unite(all, update.dirty);
    }
    const paint::LiveStroke::Update update = stroke.finish(startUs + (samples + 1) * 8000);
    return doc::unite(all, update.dirty);
}

struct PageFixture {
    doc::Document document;
    doc::History history;
    std::uint32_t pageId = 0;
    std::vector<std::uint32_t> layerIds;

    PageFixture(int width, int height, int layers) {
        document = doc::Document{};
        doc::Page& page = document.addPage(width, height, "bench");
        pageId = page.id;
        page.layers.front().raster.resize(width, height);
        layerIds.push_back(page.layers.front().id);
        for (int i = 1; i < layers; ++i) {
            doc::Layer& layer = document.addLayer(0, doc::LayerKind::Raster, "Layer");
            layer.raster.resize(width, height);
            layerIds.push_back(layer.id);
        }
    }

    doc::Page& page() { return *document.pageById(pageId); }
    doc::RasterImage& raster(std::size_t index = 0) { return page().layers[index].raster; }
};

}  // namespace

int main() {
    std::printf("== canvas rendering and memory (host, Qt-free core, not a device)\n");

    // --- 1: first frame, warm frame, one stroke -----------------------------
    std::printf("\n== 1 display cost by page size (viewport 1280x800, page fitted)\n");
    std::printf("%-10s %10s %10s %8s %10s %10s %10s %10s\n", "page", "visible", "first ms",
                "drawn", "warm ms", "stroke ms", "rebuilt", "stroke px");
    struct Size {
        int w, h;
    };
    const Size sizes[] = {{1024, 768}, {2048, 1536}, {2480, 3508}, {4096, 4096}, {8192, 8192}};
    for (const Size& size : sizes) {
        PageFixture fixture(size.w, size.h, 3);
        canvas::Camera camera;
        camera.setViewport(1280, 800);
        camera.fit(size.w, size.h, 0.05f);
        canvas::TileCache cache;

        Clock::time_point start = Clock::now();
        canvas::Frame first = canvas::Renderer{}.prepare(fixture.document, fixture.page(), camera,
                                                         cache);
        const double firstMs = msSince(start);

        start = Clock::now();
        canvas::Frame warm = canvas::Renderer{}.prepare(fixture.document, fixture.page(), camera,
                                                        cache);
        const double warmMs = msSince(start);

        // A painterly stroke across a fifth of the page, then what it costs.
        const doc::Rect dirty = paintStroke(fixture.raster(), size.w * 0.4f, size.h * 0.4f,
                                            size.w * 0.6f, size.h * 0.55f, 160);
        canvas::Renderer::invalidate(cache, fixture.pageId, dirty);
        start = Clock::now();
        canvas::Frame afterStroke = canvas::Renderer{}.prepare(fixture.document, fixture.page(),
                                                               camera, cache);
        const double strokeMs = msSince(start);
        std::printf("%-10s %10zu %10.2f %8zu %10.3f %10.3f %10zu %10d\n",
                    (std::to_string(size.w) + "x" + std::to_string(size.h)).c_str(),
                    first.tilesVisible, firstMs, afterStroke.tiles.size(), warmMs, strokeMs,
                    afterStroke.tilesRebuilt, dirty.area());
    }

    // --- 2: a stroke on a dense page: tiles recomposited, not the page ------
    std::printf("\n== 2 one stroke's display cost on a page that already has ink\n");
    {
        PageFixture fixture(2480, 3508, 4);
        for (int i = 0; i < 40; ++i) {
            paintStroke(fixture.raster(static_cast<std::size_t>(i % 4)), 200.0f,
                        200.0f + i * 70.0f, 2200.0f, 200.0f + i * 70.0f, 80);
        }
        canvas::Camera camera;
        camera.setViewport(1280, 800);
        camera.fit(2480, 3508, 0.05f);
        canvas::TileCache cache;
        canvas::Renderer{}.prepare(fixture.document, fixture.page(), camera, cache);

        std::printf("%-28s %10s %10s %10s\n", "stroke", "rebuilt", "of visible", "ms");
        double worst = 0.0, total = 0.0;
        std::size_t worstRebuilt = 0, visible = 0;
        for (int i = 0; i < 20; ++i) {
            const doc::Rect dirty = paintStroke(fixture.raster(static_cast<std::size_t>(i % 4)),
                                                400.0f + i * 30.0f, 900.0f,
                                                900.0f + i * 30.0f, 1400.0f, 60,
                                                (i + 1) * 1'000'000);
            canvas::Renderer::invalidate(cache, fixture.pageId, dirty);
            const Clock::time_point start = Clock::now();
            const canvas::Frame frame =
                canvas::Renderer{}.prepare(fixture.document, fixture.page(), camera, cache);
            const double ms = msSince(start);
            worst = std::max(worst, ms);
            total += ms;
            worstRebuilt = std::max(worstRebuilt, frame.tilesRebuilt);
            visible = frame.tilesVisible;
            if (i % 5 == 0) {
                std::printf("%-28s %10zu %10zu %10.3f\n",
                            ("stroke " + std::to_string(i)).c_str(), frame.tilesRebuilt,
                            frame.tilesVisible, ms);
            }
        }
        std::printf("worst %.3f ms, mean %.3f ms, worst rebuilt %zu of %zu visible tiles\n", worst,
                    total / 20.0, worstRebuilt, visible);
    }

    // --- 3: pan, zoom, rotate with a warm cache -----------------------------
    std::printf("\n== 3 navigation cost (cache warm, page 2480x3508, 3 layers)\n");
    {
        PageFixture fixture(2480, 3508, 3);
        for (int i = 0; i < 30; ++i) {
            paintStroke(fixture.raster(static_cast<std::size_t>(i % 3)), 150.0f, 150.0f + i * 110.0f,
                        2300.0f, 150.0f + i * 110.0f, 90);
        }
        canvas::Camera camera;
        camera.setViewport(1280, 800);
        camera.fit(2480, 3508, 0.05f);
        canvas::TileCache cache;
        canvas::Renderer{}.prepare(fixture.document, fixture.page(), camera, cache);

        // Pan around the page without leaving it: a camera that drifts off the
        // page reports zero visible tiles and measures nothing.
        Clock::time_point start = Clock::now();
        std::size_t rebuiltTotal = 0;
        const std::size_t hitsBefore = cache.stats().hits;
        for (int i = 0; i < 100; ++i) {
            const float step = 18.0f;
            camera.panByScreen((i % 4 < 2) ? step : -step, (i % 8 < 4) ? step : -step);
            rebuiltTotal +=
                canvas::Renderer{}.prepare(fixture.document, fixture.page(), camera, cache)
                    .tilesRebuilt;
        }
        const double panMs = msSince(start) / 100.0;
        const std::size_t panHits = cache.stats().hits - hitsBefore;

        // Zoom and rotation start from a fresh fitted camera, so the numbers are
        // about the camera change and not about where the pan left the view.
        camera.fit(2480, 3508, 0.05f);
        canvas::Renderer{}.prepare(fixture.document, fixture.page(), camera, cache);

        start = Clock::now();
        std::size_t zoomRebuilt = 0, zoomVisible = 0;
        for (int i = 1; i <= 12; ++i) {
            camera.setZoom(0.25f + 0.25f * static_cast<float>(i));
            const canvas::Frame frame =
                canvas::Renderer{}.prepare(fixture.document, fixture.page(), camera, cache);
            zoomRebuilt += frame.tilesRebuilt;
            zoomVisible = frame.tilesVisible;
        }
        const double zoomMs = msSince(start) / 12.0;

        start = Clock::now();
        std::size_t rotateRebuilt = 0, rotateVisible = 0;
        for (int i = 1; i <= 12; ++i) {
            camera.setRotation(static_cast<float>(i) * 30.0f);
            const canvas::Frame frame =
                canvas::Renderer{}.prepare(fixture.document, fixture.page(), camera, cache);
            rotateRebuilt += frame.tilesRebuilt;
            rotateVisible = frame.tilesVisible;
        }
        const double rotateMs = msSince(start) / 12.0;
        std::printf("pan %.3f ms/frame (%zu tiles rebuilt, %zu cache hits over 100 frames); "
                    "zoom %.3f ms/step "
                    "(%zu rebuilt over 12 steps, %zu visible at the last); rotate %.3f ms/step "
                    "(%zu rebuilt, %zu visible)\n",
                    panMs, rebuiltTotal, panHits, zoomMs, zoomRebuilt, zoomVisible, rotateMs,
                    rotateRebuilt, rotateVisible);
    }

    // --- 4: memory ----------------------------------------------------------
    std::printf("\n== 4 memory\n");
    {
        PageFixture fixture(2480, 3508, 3);
        for (int i = 0; i < 60; ++i) {
            paintStroke(fixture.raster(static_cast<std::size_t>(i % 3)), 120.0f, 120.0f + i * 55.0f,
                        2350.0f, 120.0f + i * 55.0f, 70);
        }
        const std::size_t docBytes = tileBytes(fixture.page());
        const std::size_t docTiles = tileCount(fixture.page());

        canvas::Camera camera;
        camera.setViewport(1280, 800);
        camera.fit(2480, 3508, 0.05f);
        canvas::TileCache cache;
        const canvas::Frame frame =
            canvas::Renderer{}.prepare(fixture.document, fixture.page(), camera, cache);
        std::printf("page 2480x3508, 3 layers, 60 strokes: %zu inked tiles (%.2f MiB of pixels), "
                    "displayed with %zu tiles\n",
                    docTiles, static_cast<double>(docBytes) / (1024.0 * 1024.0),
                    frame.tiles.size());
        std::printf("cache after first frame: %zu tiles, %.2f MiB (budget %.0f MiB), "
                    "%zu evictions\n",
                    cache.tileCount(), static_cast<double>(cache.bytes()) / (1024.0 * 1024.0),
                    static_cast<double>(cache.budget()) / (1024.0 * 1024.0),
                    cache.stats().evictions);

        // A page far larger than any budget, viewed at a zoom where it cannot all
        // fit: the cache must evict instead of growing.
        PageFixture huge(16384, 16384, 2);
        for (int i = 0; i < 40; ++i) {
            paintStroke(huge.raster(static_cast<std::size_t>(i % 2)), 200.0f, 200.0f + i * 380.0f,
                        15000.0f, 200.0f + i * 380.0f, 120);
        }
        canvas::Camera wide;
        wide.setViewport(1280, 800);
        wide.fit(16384, 16384, 0.05f);
        canvas::TileCache small(8u * 1024u * 1024u);
        const canvas::Frame hugeFrame =
            canvas::Renderer{}.prepare(huge.document, huge.page(), wide, small);
        std::printf("page 16384x16384 (sparse): %zu inked tiles in the document, %.2f MiB; "
                    "visible %zu, cache %zu tiles / %.2f MiB of an 8 MiB budget, %zu evictions\n",
                    tileCount(huge.page()),
                    static_cast<double>(tileBytes(huge.page())) / (1024.0 * 1024.0),
                    hugeFrame.tilesVisible, small.tileCount(),
                    static_cast<double>(small.bytes()) / (1024.0 * 1024.0),
                    small.stats().evictions);

        // A fully painted 4K page: the worst case for "large canvas" memory.
        PageFixture dense(4096, 4096, 1);
        doc::Page& densePage = dense.page();
        for (int ty = 0; ty < 4096 / 64; ++ty) {
            for (int tx = 0; tx < 4096 / 64; ++tx) {
                paintStroke(dense.raster(), static_cast<float>(tx * 64 + 32),
                            static_cast<float>(ty * 64 + 32),
                            static_cast<float>(tx * 64 + 40),
                            static_cast<float>(ty * 64 + 40), 4);
            }
        }
        std::printf("page 4096x4096 fully painted: %zu tiles, %.2f MiB of pixels, %.2f B per pixel\n",
                    tileCount(densePage), static_cast<double>(tileBytes(densePage)) / (1024.0 * 1024.0),
                    static_cast<double>(tileBytes(densePage)) /
                        (4096.0 * 4096.0));

        // Undo entry size for the same stroke, for the record next to memory.
        doc::RasterImage probe;
        probe.resize(2480, 3508);
        doc::TileRecorder recorder(probe);
        const Clock::time_point start = Clock::now();
        paintStroke(probe, 400.0f, 400.0f, 2000.0f, 3000.0f, 200, 0, &recorder);
        const doc::Edit edit = recorder.finish(probe, 1, 1, "Stroke");
        const double recordMs = msSince(start);
        std::size_t editBytes = 0;
        for (const doc::TilePatch& patch : edit.tiles) {
            if (patch.before) editBytes += patch.before->size();
            if (patch.after) editBytes += patch.after->size();
        }
        std::printf("200-sample stroke undo entry: %zu tiles, %.1f KiB, recorded in %.2f ms\n",
                    edit.tiles.size(), static_cast<double>(editBytes) / 1024.0, recordMs);
    }

    std::printf("\n== done\n");
    return 0;
}
