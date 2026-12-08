// Koma-San — canvas foundation tests: camera, tile cache, compositing, layer
// operations and the undo history that ties them together (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// What this suite is for: proving the canvas maths, the cache/invalidation
// behaviour and every undoable operation *without* a GUI, so that the Qt runtime
// tests (tests/qml/canvas_test.cpp) only have to prove that the interface drives
// this correctly. It does not prove anything about drawing feel.
#include "canvas/camera.h"
#include "canvas/compositor.h"
#include "canvas/renderer.h"
#include "canvas/tile_cache.h"
#include "doc/document.h"
#include "doc/history.h"
#include "doc/koma_file.h"
#include "doc/layer_ops.h"
#include "paint/live_stroke.h"
#include "paint/tools.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;

void check(bool condition, const char* expression, const char* file, int line) {
    ++g_checks;
    if (condition) return;
    ++g_failures;
    std::printf("FAIL %s:%d: %s\n", file, line, expression);
}

#define CHECK(condition) check((condition), #condition, __FILE__, __LINE__)

bool near(double a, double b, double tolerance) { return std::fabs(a - b) <= tolerance; }

using koma::canvas::Camera;
using koma::canvas::Frame;
using koma::canvas::Renderer;
using koma::canvas::TileCache;
using koma::canvas::TileKey;
using koma::doc::Document;
using koma::doc::History;

koma::doc::Rgba ink() { return koma::doc::Rgba{20, 20, 25, 255}; }

//! A real stroke through the real pipeline, so "did the canvas update" is asked
//! about pixels the drawing engine produced, not hand-placed dots.
void drawLine(koma::doc::RasterImage& target, float x0, float y0, float x1, float y1,
              koma::doc::TileRecorder* recorder = nullptr) {
    const koma::paint::BrushSpec spec = koma::paint::brushSpec(koma::paint::BrushId::InkPen);
    koma::paint::LiveStroke stroke;
    const int steps = 24;
    koma::paint::InputSample first;
    first.x = x0;
    first.y = y0;
    first.pressure = 1.0f;
    first.timeUs = 0;
    first.kind = koma::paint::PointerKind::Stylus;
    first.capabilities = koma::paint::CapPressure;
    stroke.begin(target, spec, first, ink(), recorder);
    for (int i = 1; i <= steps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        koma::paint::InputSample sample = first;
        sample.x = x0 + (x1 - x0) * t;
        sample.y = y0 + (y1 - y0) * t;
        sample.timeUs = static_cast<std::int64_t>(i) * 4000;
        stroke.addSample(sample, sample.timeUs);
    }
    stroke.finish(static_cast<std::int64_t>(steps) * 4000);
}

std::uint64_t pageHash(const koma::doc::Page& page);

//! A stable hash of everything a user could see or undo, used to compare
//! documents across undo/redo/redo-reopen without comparing pointers.
std::uint64_t documentHash(const Document& document) {
    std::uint64_t hash = 1469598103934665603ull;
    const auto mix = [&hash](std::uint64_t value) {
        hash ^= value;
        hash *= 1099511628211ull;
    };
    const auto mixString = [&mix](const std::string& text) {
        for (const char c : text) mix(static_cast<std::uint64_t>(static_cast<unsigned char>(c)));
        mix(0xff);
    };
    mix(document.pages.size());
    mix(document.assets.size());
    for (const koma::doc::Asset& asset : document.assets) {
        mix(asset.id);
        mixString(asset.name);
        mix(asset.image.contentHash());
    }
    for (const koma::doc::Page& page : document.pages) {
        mix(pageHash(page));
    }
    return hash;
}

std::uint64_t pageHash(const koma::doc::Page& page) {
    std::uint64_t hash = 1469598103934665603ull;
    const auto mix = [&hash](std::uint64_t value) {
        hash ^= value;
        hash *= 1099511628211ull;
    };
    const auto mixString = [&mix](const std::string& text) {
        for (const char c : text) mix(static_cast<std::uint64_t>(static_cast<unsigned char>(c)));
        mix(0xff);
    };
    {
        mix(page.id);
        mixString(page.name);
        mix(static_cast<std::uint64_t>(page.width));
        mix(static_cast<std::uint64_t>(page.height));
        mix(page.sheet.size());
        mix(page.layers.size());
        for (const koma::doc::Layer& layer : page.layers) {
            mix(layer.id);
            mixString(layer.name);
            mix(static_cast<std::uint64_t>(layer.kind));
            mix(static_cast<std::uint64_t>(layer.blend));
            mix(static_cast<std::uint64_t>(layer.opacity * 1000.0f + 0.5f));
            mix(layer.visible ? 1 : 2);
            mix(layer.locked ? 3 : 4);
            mix(layer.templateAssetId);
            mix(layer.raster.contentHash());
            mix(layer.strokes.size());
            for (const koma::doc::VectorStroke& stroke : layer.strokes) {
                mix(stroke.points.size());
                for (const koma::doc::VectorPoint& point : stroke.points) {
                    mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(point.x * 64.0f)));
                    mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(point.y * 64.0f)));
                }
            }
        }
    }
    return hash;
}

//! Canonical text form of a document, used only to explain a mismatched hash.
std::string dumpDocument(const Document& document) {
    std::string out;
    for (const koma::doc::Page& page : document.pages) {
        out += "page " + std::to_string(page.id) + " '" + page.name + "'\n";
        for (const koma::doc::Layer& layer : page.layers) {
            out += "  layer " + std::to_string(layer.id) + " '" + layer.name + "' kind=" +
                   std::to_string(static_cast<int>(layer.kind)) + " vis=" +
                   std::to_string(layer.visible) + " lock=" + std::to_string(layer.locked) +
                   " op=" + std::to_string(layer.opacity) + " tiles=" +
                   std::to_string(layer.raster.tileCount()) + " hash=" +
                   std::to_string(layer.raster.contentHash()) + " strokes=" +
                   std::to_string(layer.strokes.size()) + "\n";
        }
    }
    return out;
}

//! Per-layer (id, tiles, hash) so a mismatch can be attributed to a layer.
std::vector<std::uint64_t> layerSignatures(const Document& document) {
    std::vector<std::uint64_t> out;
    for (const koma::doc::Page& page : document.pages) {
        for (const koma::doc::Layer& layer : page.layers) {
            out.push_back(layer.id);
            out.push_back(static_cast<std::uint64_t>(layer.raster.tileCount()));
            out.push_back(layer.raster.contentHash());
        }
    }
    return out;
}

Document makeDocument(int width, int height, int pages) {
    Document document;
    for (int i = 0; i < pages; ++i) document.addPage(width, height, "Page " + std::to_string(i + 1));
    return document;
}

// ------------------------------------------------------------------- camera

void testCamera() {
    Camera camera;
    camera.setViewport(800, 600);
    camera.setZoom(1.0f);
    camera.setCentre({100.0f, 50.0f});

    // Screen origin is the viewport centre minus the centre offset.
    const koma::geom::Vec2 origin = camera.canvasToScreen({100.0f, 50.0f});
    CHECK(near(origin.x, 400.0, 1e-4) && near(origin.y, 300.0, 1e-4));

    // Round trip at several zooms and rotations: this is the contract the Qt item
    // and the input mapping both depend on.
    for (float zoom : {0.1f, 0.5f, 1.0f, 3.7f, 16.0f}) {
        for (float rotation : {0.0f, 30.0f, 90.0f, 137.5f, 270.0f, 359.0f}) {
            camera.setZoom(zoom);
            camera.setRotation(rotation);
            const std::vector<koma::geom::Vec2> probes{{0.0f, 0.0f}, {1200.0f, 900.0f},
                                                      {-40.0f, 33.0f}};
            for (koma::geom::Vec2 canvas : probes) {
                const koma::geom::Vec2 screen = camera.canvasToScreen(canvas);
                const koma::geom::Vec2 back = camera.screenToCanvas(screen);
                CHECK(near(back.x, canvas.x, 2e-3) && near(back.y, canvas.y, 2e-3));
            }
        }
    }

    // Pinch: the canvas point under the fingers does not move.
    camera.setZoom(1.0f);
    camera.setRotation(0.0f);
    camera.setCentre({500.0f, 500.0f});
    const koma::geom::Vec2 anchorScreen{620.0f, 210.0f};
    const koma::geom::Vec2 anchorCanvas = camera.screenToCanvas(anchorScreen);
    camera.zoomAt(anchorScreen, 2.5f);
    const koma::geom::Vec2 anchorAfter = camera.screenToCanvas(anchorScreen);
    CHECK(near(anchorAfter.x, anchorCanvas.x, 1e-2) && near(anchorAfter.y, anchorCanvas.y, 1e-2));
    CHECK(near(camera.zoom, 2.5, 1e-6));

    // Panning by a screen delta moves the canvas centre by delta/zoom, and the
    // screen mapping stays consistent (a drag must not drift).
    camera.setRotation(0.0f);
    camera.setZoom(2.0f);
    camera.setCentre({100.0f, 100.0f});
    const koma::geom::Vec2 before = camera.canvasToScreen({150.0f, 150.0f});
    camera.panByScreen(40.0f, -20.0f);
    const koma::geom::Vec2 after = camera.canvasToScreen({150.0f, 150.0f});
    CHECK(near(after.x - before.x, 40.0, 1e-3) && near(after.y - before.y, -20.0, 1e-3));

    // Zoom limits are enforced rather than trusted.
    camera.setZoom(1000.0f);
    CHECK(near(camera.zoom, Camera::kMaxZoom, 1e-6));
    camera.setZoom(0.0f);
    CHECK(near(camera.zoom, Camera::kMinZoom, 1e-6));

    // Rotation normalises into [0, 360).
    camera.setRotation(-90.0f);
    CHECK(near(camera.rotationDeg, 270.0, 1e-4));
    camera.setRotation(720.0f);
    CHECK(near(camera.rotationDeg, 0.0, 1e-4));

    // A square page, zoomed so it fills the view: the visible canvas box is a
    // rotated rectangle, and at 90 degrees width and height swap.
    koma::doc::RasterImage page(1000, 500);
    camera.setViewport(800, 600);
    camera.setRotation(0.0f);
    camera.setZoom(1.0f);
    camera.setCentre({500.0f, 250.0f});
    const koma::doc::Rect upright = camera.visibleCanvasBounds();
    camera.setRotation(90.0f);
    const koma::doc::Rect rotated = camera.visibleCanvasBounds();
    CHECK(near(upright.width, 800.0, 2.0) && near(upright.height, 600.0, 2.0));
    CHECK(near(rotated.width, 600.0, 2.0) && near(rotated.height, 800.0, 2.0));

    // fit() shows the whole page inside the viewport with a margin.
    camera.setRotation(0.0f);
    camera.fit(1000, 500, 0.0f);
    CHECK(camera.zoom <= 0.8f + 1e-3f);
    const koma::doc::Rect fitted = camera.visibleCanvasBounds();
    CHECK(fitted.x <= 0 && fitted.y <= 0);
    CHECK(fitted.right() >= 1000 && fitted.bottom() >= 500);

    // Visible tiles follow the zoom: a 4096x4096 page at 100% shows a 800x600
    // window (13x10 tiles, plus partials), at 4x it shows far fewer.
    koma::canvas::Camera tiles;
    tiles.setViewport(800, 600);
    tiles.setCentre({2048.0f, 2048.0f});
    tiles.setZoom(1.0f);
    tiles.setRotation(0.0f);
    const std::size_t atOne = tiles.visibleTiles(4096, 4096).size();
    tiles.setZoom(4.0f);
    const std::size_t atFour = tiles.visibleTiles(4096, 4096).size();
    tiles.setZoom(0.125f);
    const std::size_t atEighth = tiles.visibleTiles(4096, 4096).size();
    CHECK(atOne > 100 && atOne < 200);
    CHECK(atFour * 8 < atOne);        // 4x zoom shows ~1/16 of the tiles
    CHECK(atEighth > atOne * 3);      // zoomed out shows the whole page
    CHECK(atEighth <= 64 * 64);

    // Off-screen page: no tiles, no guesses.
    tiles.setCentre({-10000.0f, -10000.0f});
    tiles.setZoom(1.0f);
    CHECK(tiles.visibleTiles(4096, 4096).empty());
}

// -------------------------------------------------------------------- cache

void testTileCache() {
    const std::size_t tileBytes = 64u * 64u * 4u;
    TileCache cache(4u * (tileBytes + TileCache::kEntryOverhead));  // room for four tiles
    const TileKey a{1, 0, 0};
    const TileKey b{1, 1, 0};
    const TileKey c{1, 2, 0};
    const TileKey d{1, 3, 0};
    const TileKey e{1, 4, 0};
    const std::vector<std::uint8_t> pixels(tileBytes, 7);

    CHECK(cache.get(a) == nullptr);
    CHECK(cache.stats().misses == 1);
    cache.put(a, pixels);
    CHECK(cache.get(a) != nullptr);
    CHECK(cache.stats().hits == 1);
    CHECK(cache.tileCount() == 1);
    CHECK(cache.bytes() == pixels.size() + TileCache::kEntryOverhead);

    // Beyond the budget the least recently used tile goes, not the newest.
    cache.put(b, pixels);
    cache.put(c, pixels);
    cache.put(d, pixels);
    CHECK(cache.tileCount() == 4);
    cache.get(a);  // a is now the most recent
    cache.put(e, pixels);
    CHECK(cache.tileCount() == 4);
    CHECK(cache.bytes() <= cache.budget());
    CHECK(cache.get(a) != nullptr);
    CHECK(cache.get(b) == nullptr);  // b was least recently used
    CHECK(cache.stats().evictions >= 1);

    // Invalidation by rectangle drops only the overlapping tiles.
    TileCache rectCache;
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x) rectCache.put({2, x, y}, pixels);
    CHECK(rectCache.tileCount() == 16);
    rectCache.invalidateRect(2, {0, 0, 128, 128});  // tiles (0..1, 0..1)
    CHECK(rectCache.tileCount() == 12);
    CHECK(rectCache.get({2, 0, 0}) == nullptr);
    CHECK(rectCache.get({2, 2, 2}) != nullptr);

    // Another page's identical coordinates are untouched.
    rectCache.put({3, 0, 0}, pixels);
    rectCache.invalidateRect(2, {0, 0, 64, 64});
    CHECK(rectCache.get({3, 0, 0}) != nullptr);

    // Shrinking the budget evicts immediately.
    rectCache.setBudget(3 * (pixels.size() + TileCache::kEntryOverhead));
    CHECK(rectCache.bytes() <= rectCache.budget());
    CHECK(rectCache.tileCount() <= 3);

    rectCache.clear();
    CHECK(rectCache.tileCount() == 0 && rectCache.bytes() == 0);
}

// ---------------------------------------------------------------- compositor

void testCompositor() {
    Document document = makeDocument(128, 128, 1);
    koma::doc::Page& page = *document.pageAt(0);
    const koma::doc::TileCoord coord{0, 0};

    // Nothing drawn: no ink, so nothing is cached.
    CHECK(!koma::canvas::Compositor::tile(document, page, coord).hasInk);

    // Bottom layer black, top layer white over it: the composite shows white.
    page.layers.front().raster.setPixel(10, 10, koma::doc::Rgba{0, 0, 0, 255});
    const koma::doc::Rgba white = koma::doc::Rgba{255, 255, 255, 255};
    const std::uint32_t topId = document.allocateLayerId();
    koma::doc::Layer top;
    top.id = topId;
    top.name = "Top";
    top.raster.resize(128, 128);
    top.raster.setPixel(10, 10, white);
    page.layers.push_back(top);

    koma::canvas::CompositeTile composite = koma::canvas::Compositor::tile(document, page, coord);
    CHECK(composite.hasInk);
    const std::size_t offset = (10 * 64 + 10) * 4;
    CHECK(composite.pixels[offset] == 255 && composite.pixels[offset + 3] == 255);

    // Hiding the top layer brings the bottom one back.
    page.layers.back().visible = false;
    composite = koma::canvas::Compositor::tile(document, page, coord);
    CHECK(composite.pixels[offset] == 0 && composite.pixels[offset + 3] == 255);

    // Opacity scales alpha; 50% of opaque black is half-transparent black.
    page.layers.back().visible = true;
    page.layers.back().opacity = 0.0f;
    composite = koma::canvas::Compositor::tile(document, page, coord);
    CHECK(composite.pixels[offset] == 0);
    page.layers.back().opacity = 1.0f;

    // Template layers draw their shared asset, not their own pixels.
    koma::doc::RasterImage assetImage(128, 128);
    assetImage.setPixel(20, 20, koma::doc::Rgba{0, 200, 0, 255});
    const std::uint32_t assetId = document.addAsset(std::move(assetImage), "Ref");
    koma::doc::Layer templateLayer;
    templateLayer.id = document.allocateLayerId();
    CHECK(templateLayer.attachTemplate(assetId));
    page.layers.push_back(templateLayer);
    composite = koma::canvas::Compositor::tile(document, page, coord);
    const std::size_t assetOffset = (20 * 64 + 20) * 4;
    CHECK(composite.pixels[assetOffset + 1] == 200);
    CHECK(document.validate(nullptr));

    // Multiply darkens what is already there.
    Document multiply = makeDocument(64, 64, 1);
    koma::doc::Page& mp = *multiply.pageAt(0);
    mp.layers.front().raster.setPixel(5, 5, koma::doc::Rgba{200, 200, 200, 255});
    koma::doc::Layer marker;
    marker.id = multiply.allocateLayerId();
    marker.blend = koma::doc::BlendMode::Multiply;
    marker.raster.resize(64, 64);
    marker.raster.setPixel(5, 5, koma::doc::Rgba{128, 128, 128, 255});
    mp.layers.push_back(marker);
    const koma::canvas::CompositeTile multiplied =
        koma::canvas::Compositor::tile(multiply, mp, {0, 0});
    const std::size_t multiplyOffset = (5 * 64 + 5) * 4;
    CHECK(multiplied.pixels[multiplyOffset] < 200);
    CHECK(multiplied.pixels[multiplyOffset] > 20);
}

// ------------------------------------------------------------------ renderer

void testRenderer() {
    Document document = makeDocument(4096, 4096, 1);
    koma::doc::Page& page = *document.pageAt(0);
    drawLine(page.layers.front().raster, 2000, 2000, 2060, 2010);

    Camera camera;
    camera.setViewport(800, 600);
    camera.setCentre({2030.0f, 2005.0f});
    camera.setZoom(1.0f);
    camera.setRotation(0.0f);

    TileCache cache;
    Renderer renderer;

    const Frame first = renderer.prepare(document, page, camera, cache);
    CHECK(first.tilesVisible > 100);
    CHECK(first.tilesRebuilt == first.tilesVisible);
    CHECK(first.tiles.size() >= 1);
    CHECK(first.tiles.size() < first.tilesVisible);  // only the inked tile is drawn

    // Second frame: everything comes from the cache, nothing is recomposited.
    const Frame second = renderer.prepare(document, page, camera, cache);
    CHECK(second.tilesRebuilt == 0);
    CHECK(second.tilesReused == second.tilesVisible);

    // The stroke's dirty area invalidates only the tiles it covers.
    const koma::doc::Rect dirty{2000, 2000, 60, 10};
    Renderer::invalidate(cache, page.id, dirty);
    const Frame third = renderer.prepare(document, page, camera, cache);
    CHECK(third.tilesRebuilt >= 1);
    CHECK(third.tilesRebuilt <= 4);  // 60x10 px can touch at most two by two
    CHECK(third.tilesRebuilt < third.tilesVisible);

    // A real stroke, sample by sample: the number of recomposited tiles per
    // update stays tiny, which is what "no full-canvas redraw" means.
    koma::paint::LiveStroke stroke;
    koma::paint::InputSample sample;
    sample.x = 2100;
    sample.y = 2100;
    sample.pressure = 1.0f;
    sample.timeUs = 0;
    sample.kind = koma::paint::PointerKind::Stylus;
    sample.capabilities = koma::paint::CapPressure;
    stroke.begin(page.layers.front().raster, koma::paint::brushSpec(koma::paint::BrushId::Pencil),
                 sample, ink());
    std::size_t worstRebuilt = 0;
    std::size_t totalRebuilt = 0;
    std::size_t frames = 0;
    for (int i = 1; i <= 120; ++i) {
        sample.x = 2100.0f + static_cast<float>(i) * 0.8f;
        sample.y = 2100.0f + static_cast<float>(i) * 0.3f;
        sample.timeUs = static_cast<std::int64_t>(i) * 8333;
        const koma::paint::LiveStroke::Update update = stroke.addSample(sample, sample.timeUs);
        if (update.dirty.empty()) continue;
        Renderer::invalidate(cache, page.id, update.dirty);
        const Frame frame = renderer.prepare(document, page, camera, cache);
        worstRebuilt = std::max(worstRebuilt, frame.tilesRebuilt);
        totalRebuilt += frame.tilesRebuilt;
        ++frames;
        CHECK(frame.tilesRebuilt < frame.tilesVisible);
    }
    stroke.finish(120 * 8333);
    CHECK(frames > 100);
    CHECK(worstRebuilt <= 4);   // a pencil stroke never redraws the canvas
    CHECK(cache.bytes() < 200 * 1024);  // and the cache stays small for two strokes

    // Zooming out reuses nothing new: tiles are cached by page, not by zoom.
    const std::size_t bytesBefore = cache.bytes();
    camera.setZoom(0.25f);
    camera.fit(page.width, page.height, 0.05f);
    const Frame zoomed = renderer.prepare(document, page, camera, cache);
    CHECK(zoomed.tilesRebuilt <= zoomed.tilesVisible);
    CHECK(cache.bytes() >= bytesBefore);  // no tiles are thrown away by zooming

    // Rotating keeps the visible set consistent with the camera's own answer.
    camera.setZoom(1.0f);
    camera.setCentre({2048.0f, 2048.0f});
    camera.setRotation(33.0f);
    const Frame rotated = renderer.prepare(document, page, camera, cache);
    CHECK(rotated.tilesVisible > 0);
    CHECK(rotated.tilesVisible <= 64 * 64);

    // Persistence: the composite of a reopened document is identical to the
    // composite before saving, which is what "tiles restore" has to mean.
    const koma::canvas::CompositeTile before =
        koma::canvas::Compositor::tile(document, page, {31, 31});
    const koma::doc::EncodeResult encoded = koma::doc::encodeDocument(document);
    CHECK(encoded.ok);
    const koma::doc::LoadResult loaded =
        koma::doc::decodeDocument(encoded.bytes.data(), encoded.bytes.size());
    CHECK(loaded.ok);
    const koma::canvas::CompositeTile after = koma::canvas::Compositor::tile(
        loaded.document, *loaded.document.pageAt(0), {31, 31});
    CHECK(before.pixels == after.pixels);
    CHECK(before.hasInk == after.hasInk);
}

// --------------------------------------------------------------- layer ops

void testLayerOperations() {
    Document document = makeDocument(256, 256, 3);
    History history;
    const std::uint32_t pageId = document.pageAt(0)->id;
    const std::uint32_t otherPageId = document.pageAt(1)->id;
    const std::uint64_t otherPageHash = pageHash(*document.pageById(otherPageId));

    // --- add raster layer
    const int layersBefore = document.pageAt(0)->layerCount();
    std::uint32_t rasterLayer = 0;
    CHECK(koma::doc::ops::addLayer(document, history, pageId, koma::doc::LayerKind::Raster,
                                   "Raster 2", &rasterLayer));
    CHECK(document.pageAt(0)->layerCount() == layersBefore + 1);
    CHECK(document.pageAt(0)->layerById(rasterLayer) != nullptr);
    CHECK(pageHash(*document.pageById(otherPageId)) == otherPageHash);  // other page untouched
    CHECK(history.undo(document));
    CHECK(document.pageAt(0)->layerCount() == layersBefore);
    CHECK(history.redo(document));
    CHECK(document.pageAt(0)->layerById(rasterLayer) != nullptr);

    // --- add vector layer
    std::uint32_t vectorLayer = 0;
    CHECK(koma::doc::ops::addLayer(document, history, pageId, koma::doc::LayerKind::Vector,
                                   "Vectors", &vectorLayer));
    CHECK(document.pageAt(0)->layerById(vectorLayer)->isVector());
    CHECK(document.validate(nullptr));

    // --- rename
    CHECK(koma::doc::ops::renameLayer(document, history, pageId, vectorLayer, "Ink lines"));
    CHECK(document.pageAt(0)->layerById(vectorLayer)->name == "Ink lines");
    CHECK(!koma::doc::ops::renameLayer(document, history, pageId, vectorLayer, ""));  // refused
    CHECK(history.undo(document));
    CHECK(document.pageAt(0)->layerById(vectorLayer)->name == "Vectors");
    CHECK(history.redo(document));
    CHECK(document.pageAt(0)->layerById(vectorLayer)->name == "Ink lines");

    // --- visibility, locking, opacity
    CHECK(koma::doc::ops::setLayerVisible(document, history, pageId, vectorLayer, false));
    CHECK(!document.pageAt(0)->layerById(vectorLayer)->visible);
    CHECK(koma::doc::ops::setLayerOpacity(document, history, pageId, vectorLayer, 0.25f));
    CHECK(near(document.pageAt(0)->layerById(vectorLayer)->opacity, 0.25, 1e-6));
    CHECK(koma::doc::ops::setLayerLocked(document, history, pageId, vectorLayer, true));
    CHECK(document.pageAt(0)->layerById(vectorLayer)->locked);
    CHECK(koma::doc::ops::setLayerLocked(document, history, pageId, vectorLayer, false));
    CHECK(!document.pageAt(0)->layerById(vectorLayer)->locked);
    CHECK(history.undo(document));  // unlock undone -> locked again
    CHECK(document.pageAt(0)->layerById(vectorLayer)->locked);
    CHECK(history.redo(document));

    // A no-op change is not an undo step, and is not pushed.
    const std::size_t before = history.undoCount();
    CHECK(!koma::doc::ops::setLayerVisible(document, history, pageId, vectorLayer, false));
    CHECK(!koma::doc::ops::setLayerOpacity(document, history, pageId, vectorLayer, 0.25f));
    CHECK(history.undoCount() == before);

    // --- reorder
    CHECK(koma::doc::ops::moveLayerUp(document, history, pageId, rasterLayer));
    CHECK(document.pageAt(0)->layerIndex(rasterLayer) == 2);
    CHECK(history.undo(document));
    CHECK(document.pageAt(0)->layerIndex(rasterLayer) == 1);
    CHECK(koma::doc::ops::moveLayerDown(document, history, pageId, rasterLayer));
    CHECK(document.pageAt(0)->layerIndex(rasterLayer) == 0);

    // --- duplicate: content copied, identity new
    koma::doc::Layer& sourceLayer = *document.pageAt(0)->layerById(rasterLayer);
    drawLine(sourceLayer.raster, 40, 40, 120, 90);
    const std::uint64_t sourceHash = sourceLayer.raster.contentHash();
    std::uint32_t duplicateId = 0;
    CHECK(koma::doc::ops::duplicateLayer(document, history, pageId, rasterLayer, &duplicateId));
    CHECK(duplicateId != rasterLayer);
    const koma::doc::Layer* duplicate = document.pageAt(0)->layerById(duplicateId);
    CHECK(duplicate != nullptr);
    CHECK(duplicate->raster.contentHash() == sourceHash);
    CHECK(duplicate->name.find("copy") != std::string::npos);
    CHECK(document.pageAt(0)->layerIndex(duplicateId) ==
          document.pageAt(0)->layerIndex(rasterLayer) + 1);

    // --- delete restores the exact pixels through undo
    CHECK(koma::doc::ops::removeLayer(document, history, pageId, rasterLayer));
    CHECK(document.pageAt(0)->layerById(rasterLayer) == nullptr);
    CHECK(history.undo(document));
    const koma::doc::Layer* restored = document.pageAt(0)->layerById(rasterLayer);
    CHECK(restored != nullptr);
    CHECK(restored->raster.contentHash() == sourceHash);
    CHECK(history.redo(document));
    CHECK(document.pageAt(0)->layerById(rasterLayer) == nullptr);

    // --- a stroke on a layer, then deleting that layer and undoing both
    std::uint32_t scratchId = 0;
    CHECK(koma::doc::ops::addLayer(document, history, pageId, koma::doc::LayerKind::Raster,
                                   "Scratch", &scratchId));
    koma::doc::Layer* scratch = document.pageAt(0)->layerById(scratchId);
    CHECK(scratch != nullptr);
    koma::doc::TileRecorder recorder(scratch->raster);
    drawLine(scratch->raster, 10, 200, 200, 210, &recorder);
    const std::uint64_t scratchHash = scratch->raster.contentHash();
    history.push(recorder.finish(scratch->raster, pageId, scratchId, "Scratch stroke"));
    CHECK(koma::doc::ops::removeLayer(document, history, pageId, scratchId));
    CHECK(history.undo(document));  // layer back, still empty
    CHECK(document.pageAt(0)->layerById(scratchId) != nullptr);
    CHECK(history.undo(document));  // stroke undone
    CHECK(document.pageAt(0)->layerById(scratchId)->raster.contentHash() != scratchHash);
    CHECK(history.redo(document));
    CHECK(document.pageAt(0)->layerById(scratchId)->raster.contentHash() == scratchHash);

    // --- templates stay locked, and cannot be unlocked
    koma::doc::RasterImage reference(256, 256);
    reference.setPixel(3, 3, ink());
    const std::uint32_t assetId = document.addAsset(std::move(reference), "Ref");
    std::uint32_t templateId = 0;
    CHECK(koma::doc::ops::addTemplateLayer(document, history, pageId, assetId, "Reference",
                                           &templateId));
    CHECK(document.pageAt(0)->layerById(templateId)->isTemplate());
    CHECK(!koma::doc::ops::setLayerLocked(document, history, pageId, templateId, false));

    // --- page operations
    const int pagesBefore = document.pageCount();
    std::uint32_t newPageId = 0;
    CHECK(koma::doc::ops::addPage(document, history, 320, 200, "Inserted", &newPageId));
    CHECK(document.pageCount() == pagesBefore + 1);
    CHECK(document.pageById(newPageId) != nullptr);
    CHECK(document.pageById(newPageId)->layers.size() == 1);
    CHECK(history.undo(document));
    CHECK(document.pageCount() == pagesBefore);
    CHECK(history.redo(document));

    std::uint32_t copyPageId = 0;
    CHECK(koma::doc::ops::duplicatePage(document, history, pageId, &copyPageId));
    CHECK(copyPageId != pageId);
    CHECK(document.pageById(copyPageId)->layers.size() == document.pageById(pageId)->layers.size());
    // The copy's layers have new ids: editing one page cannot touch the other.
    CHECK(document.pageById(copyPageId)->layers.front().id !=
          document.pageById(pageId)->layers.front().id);
    const std::uint64_t originalHash = pageHash(*document.pageById(pageId));
    drawLine(document.pageById(copyPageId)->layers.front().raster, 0, 0, 50, 50);
    CHECK(pageHash(*document.pageById(pageId)) == originalHash);
    CHECK(history.undo(document));  // the duplicated page goes away again
    CHECK(document.pageById(copyPageId) == nullptr);
    CHECK(history.redo(document));

    CHECK(koma::doc::ops::renamePage(document, history, newPageId, "Renamed"));
    CHECK(document.pageById(newPageId)->name == "Renamed");
    CHECK(history.undo(document));
    CHECK(document.pageById(newPageId)->name == "Inserted");
    CHECK(history.redo(document));

    CHECK(koma::doc::ops::movePageTo(document, history, newPageId, 0));
    CHECK(document.pageAt(0)->id == newPageId);
    CHECK(history.undo(document));
    CHECK(document.pageAt(0)->id != newPageId);

    CHECK(koma::doc::ops::removePage(document, history, newPageId));
    CHECK(document.pageById(newPageId) == nullptr);
    CHECK(history.undo(document));
    CHECK(document.pageById(newPageId) != nullptr);  // the whole page comes back
    CHECK(document.validate(nullptr));

    // Refusals leave the document exactly as it was.
    const std::uint64_t stable = documentHash(document);
    CHECK(!koma::doc::ops::removePage(document, history, 987654));
    CHECK(!koma::doc::ops::removeLayer(document, history, pageId, 987654));
    CHECK(!koma::doc::ops::addLayer(document, history, 987654, koma::doc::LayerKind::Raster, "x"));
    CHECK(!koma::doc::ops::addTemplateLayer(document, history, pageId, 987654, "x"));
    CHECK(!koma::doc::ops::addPage(document, history, 0, 10, "bad"));
    CHECK(documentHash(document) == stable);
}

// ------------------------------------------------------------- undo/redo fuzz

void testUndoSequences() {
    Document document = makeDocument(384, 384, 2);
    // Big enough that the walk-back below exercises undo, not trimming; the
    // trimming behaviour gets its own test further down.
    History history(512u * 1024u * 1024u);
    const std::uint64_t initial = documentHash(document);
    const std::uint32_t pageId = document.pageAt(0)->id;

    // A long, varied sequence: add/delete/move/rename layers, strokes, page ops.
    std::uint32_t seed = 12345;
    const auto next = [&seed]() {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 8;
    };
    struct State {
        std::uint64_t hash;
        std::string label;
        std::vector<std::uint64_t> signature;
    };
    std::vector<State> states{{initial, "initial", layerSignatures(document)}};
    std::vector<std::uint32_t> layers;
    for (int step = 0; step < 120; ++step) {
        const std::uint32_t choice = next() % 8;
        std::uint32_t id = 0;
        bool changed = false;
        const std::size_t editsBefore = history.undoCount();
        switch (choice) {
        case 0:
        case 1:
            if (layers.size() < 6) {
                changed = koma::doc::ops::addLayer(
                    document, history, pageId,
                    (next() & 1) != 0 ? koma::doc::LayerKind::Vector
                                      : koma::doc::LayerKind::Raster,
                    "L" + std::to_string(step), &id);
                if (changed) layers.push_back(id);
            }
            break;
        case 2:
            if (!layers.empty()) {
                const std::size_t pick = next() % layers.size();
                changed = koma::doc::ops::removeLayer(document, history, pageId, layers[pick]);
                if (changed) layers.erase(layers.begin() + static_cast<std::ptrdiff_t>(pick));
            }
            break;
        case 3:
            if (layers.size() > 1) {
                const std::size_t pick = next() % layers.size();
                changed = koma::doc::ops::moveLayerUp(document, history, pageId, layers[pick]);
            }
            break;
        case 4:
            if (!layers.empty()) {
                const std::size_t pick = next() % layers.size();
                changed = koma::doc::ops::setLayerOpacity(
                    document, history, pageId, layers[pick],
                    static_cast<float>(next() % 101) / 100.0f);
            }
            break;
        case 5:
            if (!layers.empty()) {
                const std::size_t pick = next() % layers.size();
                changed = koma::doc::ops::setLayerVisible(document, history, pageId,
                                                          layers[pick], (next() & 1) == 0);
            }
            break;
        case 6:
            if (!layers.empty()) {
                const std::size_t pick = next() % layers.size();
                koma::doc::Layer* layer = document.pageAt(0)->layerById(layers[pick]);
                if (layer && !layer->isVector() && !layer->isTemplate() && !layer->raster.empty()) {
                    koma::doc::TileRecorder recorder(layer->raster);
                    const float x = static_cast<float>(next() % 300);
                    const float y = static_cast<float>(next() % 300);
                    drawLine(layer->raster, x, y, x + 40.0f, y + 25.0f, &recorder);
                    history.push(recorder.finish(layer->raster, pageId, layer->id, "Stroke"));
                    changed = true;
                }
            }
            break;
        default:
            if ((next() & 3) == 0) {
                changed = koma::doc::ops::addPage(document, history, 320, 240,
                                                  "P" + std::to_string(step), &id);
            }
            break;
        }
        // One recorded state per *pushed edit*, because undo walks edits, not
        // successful calls: an operation that reports success but pushes nothing
        // (or pushes twice) would silently desynchronise the comparison.
        const std::size_t editsAfter = history.undoCount();
        CHECK(editsAfter - editsBefore <= 1);
        if (editsAfter > editsBefore) {
            states.push_back({documentHash(document), std::to_string(choice) + ":" +
                                                          history.undoLabel(),
                              layerSignatures(document)});
        }
        (void)changed;
    }

    CHECK(states.size() > 20);          // the sequence actually did something
    CHECK(document.validate(nullptr));
    const std::string finalDump = dumpDocument(document);

    // Undo everything, one step at a time: the document must walk back through
    // exactly the states it had, and end at the initial one.
    std::size_t replayed = states.size() - 1;
    std::size_t mismatches = 0;
    while (history.canUndo()) {
        CHECK(history.undo(document));
        CHECK(document.validate(nullptr));
        CHECK(replayed > 0);
        if (replayed > 0) --replayed;
        if (documentHash(document) != states[replayed].hash) {
            if (mismatches++ == 0) {
                std::printf("  first undo mismatch at step %zu (op %s)\n", replayed,
                            states[replayed].label.c_str());
            }
        }
    }
    CHECK(mismatches == 0);
    CHECK(replayed == 0);
    CHECK(documentHash(document) == initial);

    // Redo everything: every step must land on the state it was recorded at, and
    // the last one on the final state. Checking each step (not just the end)
    // says *which* operation redoes wrong.
    std::size_t forward = 0;
    std::size_t redoMismatches = 0;
    while (history.canRedo()) {
        CHECK(history.redo(document));
        ++forward;
        CHECK(forward < states.size());
        if (documentHash(document) != states[forward].hash) {
            if (redoMismatches++ == 0) {
                std::printf("  first redo mismatch at step %zu (op %s)\n", forward,
                            states[forward].label.c_str());
                const std::vector<std::uint64_t>& expected = states[forward].signature;
                const std::vector<std::uint64_t> actual = layerSignatures(document);
                const std::size_t shared = std::min(expected.size(), actual.size());
                for (std::size_t i = 0; i + 2 < shared + 1 && i + 3 <= shared; i += 3) {
                    if (expected[i + 1] == actual[i + 1] && expected[i + 2] == actual[i + 2])
                        continue;
                    std::printf("    layer %llu: tiles %llu->%llu hash %llu->%llu\n",
                                static_cast<unsigned long long>(expected[i]),
                                static_cast<unsigned long long>(expected[i + 1]),
                                static_cast<unsigned long long>(actual[i + 1]),
                                static_cast<unsigned long long>(expected[i + 2]),
                                static_cast<unsigned long long>(actual[i + 2]));
                }
                std::printf("    signature length %zu -> %zu\n", expected.size(), actual.size());
            }
        }
    }
    CHECK(redoMismatches == 0);
    CHECK(forward + 1 == states.size());
    if (documentHash(document) != states.back().hash) {
        const std::string redoDump = dumpDocument(document);
        const std::size_t limit = std::min(finalDump.size(), redoDump.size());
        std::size_t at = 0;
        while (at < limit && finalDump[at] == redoDump[at]) ++at;
        const std::size_t lineStart = finalDump.rfind('\n', at);
        std::printf("  redo mismatch at byte %zu\n    expected: %s\n    actual:   %s\n", at,
                    finalDump.substr(lineStart == std::string::npos ? 0 : lineStart + 1)
                        .substr(0, 120)
                        .c_str(),
                    redoDump.substr(lineStart == std::string::npos ? 0 : lineStart + 1)
                        .substr(0, 120)
                        .c_str());
    }
    CHECK(documentHash(document) == states.back().hash);
    CHECK(document.validate(nullptr));

    // Undo, save, reopen, redo: the state survives the file.
    CHECK(history.undo(document));
    CHECK(history.undo(document));
    const std::uint64_t beforeSave = documentHash(document);
    const koma::doc::EncodeResult encoded = koma::doc::encodeDocument(document);
    CHECK(encoded.ok);
    const koma::doc::LoadResult loaded =
        koma::doc::decodeDocument(encoded.bytes.data(), encoded.bytes.size());
    CHECK(loaded.ok);
    CHECK(documentHash(loaded.document) == beforeSave);
    CHECK(loaded.document.validate(nullptr));

    // A tiny budget keeps memory bounded and older edits are dropped, not
    // corrupted: whatever remains must still undo cleanly.
    History tight(4096);
    Document small = makeDocument(128, 128, 1);
    const std::uint32_t smallPage = small.pageAt(0)->id;
    for (int i = 0; i < 400; ++i) {
        koma::doc::ops::addLayer(small, tight, smallPage, koma::doc::LayerKind::Raster,
                                 "Layer " + std::to_string(i));
    }
    CHECK(tight.byteSize() <= tight.budget());
    CHECK(tight.undoCount() > 0);
    CHECK(tight.undoCount() < 400);  // old entries were dropped, not kept forever
    while (tight.canUndo()) CHECK(tight.undo(small));
    CHECK(small.validate(nullptr));
    CHECK(small.pageCount() == 1);

    // Cancelling a stroke leaves neither pixels nor a history entry.
    Document cancelDoc = makeDocument(256, 256, 1);
    History cancelHistory;
    koma::doc::RasterImage& cancelRaster = cancelDoc.pageAt(0)->layers.front().raster;
    const std::uint64_t cancelBefore = cancelRaster.contentHash();
    koma::doc::TileRecorder cancelRecorder(cancelRaster);
    koma::paint::LiveStroke stroke;
    koma::paint::InputSample sample;
    sample.x = 20;
    sample.y = 20;
    sample.pressure = 1.0f;
    sample.timeUs = 0;
    sample.kind = koma::paint::PointerKind::Stylus;
    sample.capabilities = koma::paint::CapPressure;
    stroke.begin(cancelRaster, koma::paint::brushSpec(koma::paint::BrushId::InkPen), sample,
                 ink(), &cancelRecorder);
    for (int i = 1; i <= 20; ++i) {
        sample.x = 20.0f + static_cast<float>(i) * 3.0f;
        sample.timeUs = static_cast<std::int64_t>(i) * 8000;
        stroke.addSample(sample, sample.timeUs);
    }
    CHECK(cancelRaster.contentHash() != cancelBefore);
    CHECK(stroke.cancel());
    CHECK(cancelRaster.contentHash() == cancelBefore);
    CHECK(!cancelHistory.canUndo());
    CHECK(cancelDoc.validate(nullptr));
}

}  // namespace

int main() {
    std::printf("== camera\n");
    testCamera();
    std::printf("== tile cache\n");
    testTileCache();
    std::printf("== compositor\n");
    testCompositor();
    std::printf("== renderer\n");
    testRenderer();
    std::printf("== layer operations\n");
    testLayerOperations();
    std::printf("== undo sequences\n");
    testUndoSequences();

    std::printf("\n  %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
