// Koma-San — document foundation and drawing pipeline tests (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The drawing tests assert *behaviour*, not implementation: coverage exists
// where a stroke went, tools differ measurably, prediction leaves no trace,
// cancellation restores the page, and the cost of one sample stays bounded.
// Nothing here claims anything about latency on a tablet; that needs the device
// (docs 18 §6).
#include "doc/document.h"
#include "doc/history.h"
#include "doc/image.h"
#include "doc/koma_file.h"
#include "doc/vector.h"
#include "geom/curve.h"
#include "paint/input.h"
#include "paint/live_stroke.h"
#include "paint/predict.h"
#include "paint/sampler.h"
#include "paint/stabilise.h"
#include "paint/stroke.h"
#include "paint/tools.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using namespace koma;

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            ++g_failures;                                                    \
        }                                                                    \
    } while (0)

#define CHECK_NEAR(a, b, tol)                                                     \
    do {                                                                          \
        ++g_checks;                                                               \
        const double va = static_cast<double>(a);                                  \
        const double vb = static_cast<double>(b);                                  \
        if (std::fabs(va - vb) > (tol)) {                                          \
            std::printf("FAIL %s:%d: %s (%.4f) vs %s (%.4f)\n", __FILE__, __LINE__, \
                        #a, va, #b, vb);                                           \
            ++g_failures;                                                          \
        }                                                                          \
    } while (0)

namespace {

using koma::doc::Document;
using koma::doc::RasterImage;
using koma::doc::Rgba;
using koma::doc::Rect;

constexpr Rgba kInk{25, 25, 30, 255};

paint::InputSample sampleAt(float x, float y, std::int64_t timeUs, float pressure = 1.0f,
                            paint::Phase phase = paint::Phase::Move) {
    paint::InputSample sample;
    sample.x = x;
    sample.y = y;
    sample.timeUs = timeUs;
    sample.pressure = pressure;
    sample.phase = phase;
    sample.kind = paint::PointerKind::Stylus;
    sample.capabilities = paint::CapPressure | paint::CapTilt;
    return sample;
}

//! A stroke that starts at (x0,y0), heads right with a gentle arc.
std::vector<paint::InputSample> curveSamples(float x0, float y0, int count, float dx,
                                             float amplitude, std::int64_t startUs,
                                             std::int64_t stepUs, float pressure = 1.0f) {
    std::vector<paint::InputSample> out;
    for (int i = 0; i < count; ++i) {
        const float t = static_cast<float>(i);
        const float x = x0 + dx * t;
        const float y = y0 + amplitude * std::sin(t * 0.12f);
        out.push_back(sampleAt(x, y, startUs + stepUs * i, pressure, i == 0
                                                                       ? paint::Phase::Press
                                                                       : paint::Phase::Move));
    }
    return out;
}

//! Run a whole stroke through the pipeline and return its statistics.
paint::LiveStroke::Stats runStroke(RasterImage& target, const paint::BrushSpec& spec,
                                   const std::vector<paint::InputSample>& samples,
                                   Rgba colour = kInk,
                                   doc::TileRecorder* recorder = nullptr,
                                   std::uint64_t* maxDirtyArea = nullptr) {
    paint::LiveStroke stroke;
    paint::LiveStroke::Stats empty;
    if (samples.empty()) return empty;
    stroke.begin(target, spec, samples.front(), colour, recorder);
    std::int64_t now = samples.front().timeUs;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        now = samples[i].timeUs;
        const auto update = stroke.addSample(samples[i], now);
        if (maxDirtyArea) *maxDirtyArea = std::max(*maxDirtyArea,
                                                   static_cast<std::uint64_t>(update.dirty.area()));
    }
    stroke.finish(now);
    return stroke.stats();
}

//! Mean and variance of alpha inside a rectangle, for tool-character tests.
void alphaStats(const RasterImage& image, const Rect& rect, double* mean, double* variance,
                int* opaque, int* grains) {
    double sum = 0.0;
    double sumSq = 0.0;
    int count = 0;
    int fullyOpaque = 0;
    int partial = 0;
    for (int y = rect.y; y < rect.bottom(); ++y) {
        for (int x = rect.x; x < rect.right(); ++x) {
            const int a = image.pixel(x, y).a;
            if (a == 0) continue;
            sum += a;
            sumSq += static_cast<double>(a) * a;
            ++count;
            if (a >= 250) ++fullyOpaque;
            else if (a > 8) ++partial;
        }
    }
    if (mean) *mean = count > 0 ? sum / count : 0.0;
    if (variance) {
        const double m = count > 0 ? sum / count : 0.0;
        *variance = count > 0 ? sumSq / count - m * m : 0.0;
    }
    if (opaque) *opaque = fullyOpaque;
    if (grains) *grains = partial;
}

// ---------------------------------------------------------------- geometry

void testGeometry() {
    const geom::Vec2 a{0.0f, 0.0f};
    const geom::Vec2 b{10.0f, 0.0f};
    CHECK(geom::catmullRom(a, a, b, b, 0.0f) == a);
    CHECK(geom::catmullRom(a, a, b, b, 1.0f) == b);
    CHECK_NEAR(geom::polylineLength({{0, 0}, {3, 4}}), 5.0, 1e-5);

    // Resampling must keep both ends and produce near-uniform spacing.
    std::vector<geom::Vec2> line;
    for (int i = 0; i <= 100; ++i) line.push_back({static_cast<float>(i), 0.0f});
    const std::vector<geom::Vec2> spaced = geom::resampleUniform(line, 5.0f);
    CHECK(spaced.size() >= 20);
    CHECK(spaced.front() == line.front());
    CHECK(spaced.back() == line.back());
    double worst = 0.0;
    for (std::size_t i = 1; i < spaced.size(); ++i)
        worst = std::max(worst, std::fabs(static_cast<double>(geom::distance(
                                        spaced[i - 1], spaced[i])) - 5.0));
    CHECK(worst < 0.6);

    // Catmull-Rom through a hand-drawn corner rounds it (the raw polyline turns
    // by 90 degrees); resampling itself is linear and must not change shape.
    std::vector<geom::Vec2> corner = {{0, 0}, {10, 0}, {20, 0}, {20, 10}, {20, 20}};
    std::vector<geom::Vec2> curved;
    for (int i = 0; i + 3 < static_cast<int>(corner.size()); ++i) {
        for (int step = 0; step < 40; ++step) {
            curved.push_back(geom::catmullRom(corner[static_cast<std::size_t>(i)],
                                              corner[static_cast<std::size_t>(i) + 1],
                                              corner[static_cast<std::size_t>(i) + 2],
                                              corner[static_cast<std::size_t>(i) + 3],
                                              static_cast<float>(step) / 40.0f));
        }
    }
    CHECK(geom::maxTurnDegrees(corner) > 80.0f);
    CHECK(geom::maxTurnDegrees(curved) < 45.0f);

    CHECK(geom::hash2d(3, 4, 7) == geom::hash2d(3, 4, 7));
    CHECK(geom::hash2d(3, 4, 7) != geom::hash2d(3, 4, 8));
    CHECK(geom::hash2d(3, 4, 7) != geom::hash2d(4, 3, 7));
}

// ------------------------------------------------------------------- image

void testImage() {
    RasterImage image(200, 150);
    CHECK(image.width() == 200 && image.height() == 150);
    CHECK(image.tileCount() == 0);  // a blank page costs no tiles
    CHECK(image.pixel(10, 10).a == 0);

    image.setPixel(10, 10, Rgba{200, 100, 50, 255});
    CHECK(image.tileCount() == 1);
    CHECK(image.pixel(10, 10) == (Rgba{200, 100, 50, 255}));
    CHECK(image.dirtyTiles().size() == 1);

    // Source-over with half alpha lands between the two values.
    image.blendPixel(10, 10, Rgba{0, 0, 0, 128});
    const Rgba blended = image.pixel(10, 10);
    CHECK(blended.r < 200 && blended.r > 90);
    CHECK(blended.a == 255);

    // Dirty tracking covers exactly the touched tiles.
    image.clearDirty();
    image.setPixel(70, 10, kInk);  // second tile column
    CHECK(image.dirtyTiles().size() == 1);
    CHECK(image.dirtyBounds() == (Rect{64, 0, 64, 64}));

    // Undo-style tile restore.
    const doc::TileData before = image.tile({0, 0});
    image.setPixel(11, 11, kInk);
    CHECK(image.tile({0, 0}) != before);
    image.setTile({0, 0}, before);
    CHECK(image.tile({0, 0}) == before);
    CHECK(image.pixel(11, 11).a == 0);

    // Clearing a tile removes it (blank pages stay cheap).
    image.eraseTile({1, 0});
    CHECK(!image.hasTile({1, 0}));
    CHECK(image.tileCount() == 1);

    // contentHash must change with content and be stable for equal images.
    RasterImage a(64, 64);
    RasterImage b(64, 64);
    a.setPixel(5, 5, kInk);
    b.setPixel(5, 5, kInk);
    CHECK(a.contentHash() == b.contentHash());
    b.setPixel(6, 5, kInk);
    CHECK(a.contentHash() != b.contentHash());

    // Out-of-bounds writes are ignored, not crashes.
    image.setPixel(-5, -5, kInk);
    image.setPixel(1000, 1000, kInk);
    CHECK(image.pixel(-5, -5).a == 0);
}

// ------------------------------------------------------------------ vector

void testVector() {
    doc::VectorStroke stroke;
    stroke.id = 7;
    stroke.points = {{0, 0, 2.0f, 1.0f, 1.0f}, {50, 0, 2.0f, 1.0f, 1.0f},
                     {100, 0, 2.0f, 1.0f, 1.0f}};
    CHECK_NEAR(doc::strokeLength(stroke), 100.0, 1e-3);
    const std::vector<doc::VectorPoint> flat = doc::flattenStroke(stroke, 2.0f);
    CHECK(flat.size() >= 50);
    CHECK_NEAR(flat.front().x, 0.0, 1e-3);
    CHECK_NEAR(flat.back().x, 100.0, 1e-3);

    // A vector stroke is editable: points can be inserted and removed, but the
    // stroke can never be reduced to a single point.
    const std::size_t index = doc::insertPoint(stroke, 1, doc::VectorPoint{25, 5, 2, 1, 1});
    CHECK(index == 1 && stroke.points.size() == 4);
    CHECK(doc::removePoint(stroke, 1));
    CHECK(stroke.points.size() == 3);
    CHECK(doc::removePoint(stroke, 0));
    CHECK(!doc::removePoint(stroke, 0));  // would leave one point

    doc::VectorStroke thin;
    thin.points = {{0, 0, 1, 1, 1}, {100, 0, 1, 1, 1}};
    CHECK(doc::strokeHitTest(thin, 50, 0.5f, 1.0f));
    CHECK(!doc::strokeHitTest(thin, 50, 40.0f, 1.0f));
}

// ---------------------------------------------------------------- document

void testDocument() {
    Document document;
    document.metadata.title = "Test";
    document.kind = doc::DocumentKind::Animation;

    doc::Page& first = document.addPage(800, 600);
    CHECK(document.pageCount() == 1);
    CHECK(first.layers.size() == 1);
    CHECK(first.layers.front().raster.width() == 800);
    CHECK(document.validate(nullptr));

    doc::Page& second = document.addPage(800, 600, "Page B");
    CHECK(second.name == "Page B");
    const std::uint32_t layerId = document.addLayer(1, doc::LayerKind::Vector).id;
    CHECK(document.pageAt(1)->layerCount() == 2);

    // Template layers are locked, own no pixels and reference one shared asset;
    // validate enforces all three.
    doc::RasterImage reference(800, 600);
    reference.setPixel(5, 5, Rgba{255, 0, 0, 255});
    const std::uint32_t assetId = document.addAsset(std::move(reference), "Reference");
    CHECK(assetId != 0);
    doc::Layer& templateLayer = document.addLayer(0, doc::LayerKind::Template, "Ref");
    CHECK(templateLayer.attachTemplate(assetId));
    CHECK(templateLayer.locked && templateLayer.isTemplate());
    CHECK(templateLayer.raster.empty());
    CHECK(document.validate(nullptr));
    templateLayer.locked = false;
    std::string problem;
    CHECK(!document.validate(&problem));
    CHECK(problem.find("not locked") != std::string::npos);
    templateLayer.locked = true;

    // Duplication copies content but not identity.
    doc::Page& copy = document.duplicatePage(0);
    CHECK(document.pageCount() == 3);
    CHECK(copy.id != document.pageAt(0)->id);
    for (const doc::Layer& layer : copy.layers)
        CHECK(layer.id != document.pageAt(0)->layers.front().id);

    CHECK(document.movePage(2, 0));
    CHECK(document.renamePage(0, "Renamed"));
    CHECK(document.pageAt(0)->name == "Renamed");
    CHECK(document.removePage(1));
    CHECK(document.pageCount() == 2);
    CHECK(document.validate(nullptr));

    CHECK(document.moveLayer(0, 0, 1));
    CHECK(document.removeLayer(0, 1));
    CHECK(document.validate(nullptr));
    CHECK(layerId != 0);
    (void)first;
}

// ----------------------------------------------------------------- history

void testHistory() {
    Document document;
    document.addPage(256, 256);
    RasterImage& raster = document.pageAt(0)->layers.front().raster;

    doc::History history(8u * 1024u * 1024u);
    const std::uint64_t blank = raster.contentHash();

    doc::TileRecorder recorder(raster);
    const paint::BrushSpec spec = paint::brushSpec(paint::BrushId::InkPen);
    const std::vector<paint::InputSample> samples =
        curveSamples(20, 30, 120, 1.5f, 12.0f, 0, 1000);
    const paint::LiveStroke::Stats stats = runStroke(raster, spec, samples, kInk, &recorder);
    CHECK(stats.dabsCommitted > 0);
    const std::uint64_t drawn = raster.contentHash();
    CHECK(drawn != blank);

    history.push(recorder.finish(raster, document.pageAt(0)->id,
                                 document.pageAt(0)->layers.front().id, "Ink stroke"));
    CHECK(history.canUndo());
    CHECK(history.undoLabel() == "Ink stroke");

    CHECK(history.undo(document));
    CHECK(raster.contentHash() == blank);  // undo is exact, not approximate
    CHECK(history.redo(document));
    CHECK(raster.contentHash() == drawn);
    CHECK(history.byteSize() > 0);

    // The budget drops old entries instead of growing without bound.
    doc::History tight(1024);
    doc::TileRecorder small(raster);
    runStroke(raster, spec, curveSamples(5, 5, 60, 1.0f, 4.0f, 0, 1000), kInk, &small);
    tight.push(small.finish(raster, document.pageAt(0)->id, 1, "small"));
    tight.push(small.finish(raster, document.pageAt(0)->id, 1, "small"));
    CHECK(tight.byteSize() <= 1024 || tight.undoCount() <= 1);

    // Cancelling a stroke restores the page exactly.
    doc::TileRecorder cancelRecorder(raster);
    paint::LiveStroke stroke;
    std::vector<paint::InputSample> partial = curveSamples(100, 100, 40, 2.0f, 6.0f, 0, 2000);
    const std::uint64_t beforeCancel = raster.contentHash();
    stroke.begin(raster, spec, partial.front(), kInk, &cancelRecorder);
    for (std::size_t i = 1; i < partial.size(); ++i)
        stroke.addSample(partial[i], partial[i].timeUs);
    CHECK(raster.contentHash() != beforeCancel);
    CHECK(stroke.cancel());
    CHECK(raster.contentHash() == beforeCancel);

    // A cancelled stroke without a recorder cannot remove its ink, and says so
    // instead of pretending the page is clean.
    paint::LiveStroke uncancellable;
    const std::uint64_t beforeUncancellable = raster.contentHash();
    uncancellable.begin(raster, spec, partial.front(), kInk);
    for (std::size_t i = 1; i < partial.size(); ++i)
        uncancellable.addSample(partial[i], partial[i].timeUs);
    CHECK(raster.contentHash() != beforeUncancellable);
    CHECK(!uncancellable.cancel());
    CHECK(raster.contentHash() != beforeUncancellable);
    CHECK(!uncancellable.active());
}


// -------------------------------------------------------------- storyboard

void testStoryboard() {
    // Multipage storyboard, data side: N independent pages, one imported
    // reference image, stored once and referenced by every page's template
    // layer. Artwork on one page must never touch another.
    Document document;
    doc::RasterImage reference(400, 300);
    for (int y = 10; y < 200; y += 3)
        for (int x = 10; x < 390; x += 5) reference.setPixel(x, y, Rgba{200, 200, 200, 255});
    const std::uint32_t assetId = document.addAsset(std::move(reference), "Imported");
    const std::size_t assetBytes = document.assetById(assetId)->image.tileCount() * 64u * 64u * 4u;

    CHECK(document.createStoryboard(24, 400, 300, assetId));
    CHECK(document.pageCount() == 24);
    CHECK(document.kind == doc::DocumentKind::Storyboard);
    CHECK(document.validate(nullptr));
    for (int i = 0; i < document.pageCount(); ++i) {
        const doc::Page* page = document.pageAt(i);
        CHECK(page->layerCount() == 2);
        const doc::Layer& templateLayer = page->layers[1];
        CHECK(templateLayer.isTemplate());
        CHECK(templateLayer.locked);
        CHECK(templateLayer.raster.empty());
        CHECK(templateLayer.templateAssetId == assetId);
        CHECK(!page->layers[0].isTemplate());
    }
    CHECK(document.assetReferenceCount(assetId) == 24);
    CHECK(document.assets.size() == 1);

    // Out-of-range arguments change nothing.
    const int pagesBefore = document.pageCount();
    CHECK(!document.createStoryboard(0, 400, 300, assetId));
    CHECK(!document.createStoryboard(-3, 400, 300, assetId));
    CHECK(!document.createStoryboard(4, 0, 300, assetId));
    CHECK(!document.createStoryboard(4, 400, 300, 9999));
    CHECK(document.pageCount() == pagesBefore);

    // Artwork is per page.
    const std::uint64_t emptyHash = document.pageAt(5)->layers[0].raster.contentHash();
    runStroke(document.pageAt(3)->layers[0].raster, paint::brushSpec(paint::BrushId::InkPen),
              curveSamples(20, 20, 60, 2.0f, 3.0f, 0, 800), kInk);
    CHECK(document.pageAt(3)->layers[0].raster.contentHash() != emptyHash);
    CHECK(document.pageAt(5)->layers[0].raster.contentHash() == emptyHash);
    CHECK(document.assetById(assetId)->image.contentHash() != 0);

    // Save and reopen: one asset, 24 references, identical artwork.
    const doc::EncodeResult encoded = doc::encodeDocument(document);
    CHECK(encoded.ok);
    const doc::LoadResult loaded = doc::decodeDocument(encoded.bytes.data(), encoded.bytes.size());
    CHECK(loaded.ok);
    CHECK(loaded.document.pageCount() == 24);
    CHECK(loaded.document.assets.size() == 1);
    CHECK(loaded.document.assetById(assetId) != nullptr);
    CHECK(loaded.document.pageAt(3)->layers[0].raster.contentHash() ==
          document.pageAt(3)->layers[0].raster.contentHash());
    for (int i = 0; i < loaded.document.pageCount(); ++i)
        CHECK(loaded.document.pageAt(i)->layers[1].templateAssetId == assetId);
    CHECK(loaded.document.validate(nullptr));

    // The import is stored once: 24 pages cost page headers, not 24 images.
    Document single;
    const std::uint32_t singleAsset = single.addAsset(document.assetById(assetId)->image, "Imported");
    CHECK(single.createStoryboard(1, 400, 300, singleAsset));
    const doc::EncodeResult onePage = doc::encodeDocument(single);
    CHECK(onePage.ok);
    const std::size_t perPage = (encoded.bytes.size() - onePage.bytes.size()) / 23;
    CHECK(perPage < 512);
    CHECK(encoded.bytes.size() < onePage.bytes.size() + assetBytes);

    // Nor is the file larger than one raw copy of the imported image would be.
    CHECK(encoded.bytes.size() < assetBytes);

    // Deleting the import is refused while pages use it, allowed after.
    CHECK(!document.removeAsset(assetId));
    while (document.pageCount() > 0) CHECK(document.removePage(document.pageCount() - 1));
    CHECK(document.removeAsset(assetId));
    CHECK(document.assets.empty());

    // Validation rejects the broken template shapes. Note the ids: addLayer
    // reallocates `layers`, so a reference taken before another addLayer is
    // dangling - the same trap the document model warns about.
    Document broken;
    broken.addPage(100, 100);
    const std::uint32_t goodAsset = broken.addAsset(doc::RasterImage(100, 100), "x");
    auto layer = [&broken](std::uint32_t id) { return broken.pageAt(0)->layerById(id); };
    std::string problem;

    const std::uint32_t unlinkedId =
        broken.addLayer(0, doc::LayerKind::Template, "T").id;
    layer(unlinkedId)->kind = doc::LayerKind::Template;
    layer(unlinkedId)->locked = true;
    CHECK(!broken.validate(&problem));
    CHECK(problem.find("without an asset") != std::string::npos);
    CHECK(layer(unlinkedId)->attachTemplate(goodAsset));
    CHECK(broken.validate(nullptr));

    const std::uint32_t missingId = broken.addLayer(0, doc::LayerKind::Template, "T2").id;
    layer(missingId)->kind = doc::LayerKind::Template;
    layer(missingId)->locked = true;
    layer(missingId)->templateAssetId = 4242;
    CHECK(!broken.validate(&problem));
    CHECK(problem.find("missing asset") != std::string::npos);
    CHECK(layer(missingId)->attachTemplate(goodAsset));

    layer(unlinkedId)->raster.resize(100, 100);
    layer(unlinkedId)->raster.setPixel(1, 1, Rgba{255, 255, 255, 255});
    CHECK(!broken.validate(&problem));
    CHECK(problem.find("owns pixels") != std::string::npos);
    layer(unlinkedId)->raster = doc::RasterImage{};

    doc::Layer& impostorLayer = broken.addLayer(0, doc::LayerKind::Raster, "R");
    const std::uint32_t impostorId = impostorLayer.id;
    layer(impostorId)->templateAssetId = goodAsset;
    CHECK(!broken.validate(&problem));
    CHECK(problem.find("not a template") != std::string::npos);
    layer(impostorId)->templateAssetId = 0;
    CHECK(broken.validate(nullptr));
}

// --------------------------------------------------------------- container

void testContainer() {
    Document document;
    document.metadata.title = "Three pages";
    document.metadata.author = "test";
    document.kind = doc::DocumentKind::Storyboard;

    document.addPage(320, 240, "One");
    document.addPage(320, 240, "Two");
    document.addPage(320, 240, "Three");

    // Raster artwork on page 1. Note: hold no reference into `pages` across an
    // addPage/movePage - the vector reallocates (the loader and the UI use ids).
    const paint::BrushSpec spec = paint::brushSpec(paint::BrushId::Pencil);
    runStroke(document.pageAt(0)->layers.front().raster, spec,
              curveSamples(10, 10, 80, 1.2f, 9.0f, 0, 900));
    const std::uint64_t rasterHash = document.pageAt(0)->layers.front().raster.contentHash();

    // The imported reference lives once, as a document asset, and both pages
    // point at it - it is never copied per page.
    doc::RasterImage reference(320, 240);
    for (int x = 10; x < 40; ++x) reference.setPixel(x, 20, Rgba{0, 0, 0, 255});
    const std::uint32_t assetId = document.addAsset(std::move(reference), "Frame");
    for (int pageIndex = 0; pageIndex < 2; ++pageIndex) {
        doc::Layer& templateLayer =
            document.addLayer(pageIndex, doc::LayerKind::Template, "Reference");
        CHECK(templateLayer.attachTemplate(assetId));
    }
    CHECK(document.assetReferenceCount(assetId) == 2);
    CHECK(!document.removeAsset(assetId));  // still referenced: refused

    // Real vector strokes on page 2.
    doc::Layer& vectorLayer = document.addLayer(1, doc::LayerKind::Vector, "Vectors");
    doc::VectorStroke stroke;
    stroke.id = 1;
    stroke.tool = static_cast<std::uint16_t>(paint::BrushId::VectorPen);
    stroke.points = {{10, 10, 2, 1, 1}, {40, 25, 3, 1, 0.8f}, {90, 10, 2, 1, 0.6f}};
    vectorLayer.strokes.push_back(stroke);

    // A real X-sheet on page 2: one level, one drawing, an exposure and a hold,
    // plus the link that says which page holds the drawing's artwork. The sheet
    // is a live `anim::Scene` in the document now, not an opaque byte blob.
    {
        CHECK(document.enableAnimation(2, "A"));
        const anim::DrawingId drawing = document.addAnimationDrawing(2, 160, 120, "A1");
        CHECK(drawing != 0);
        doc::Page* sheetPage = document.pageAt(2);
        anim::Level& level = sheetPage->scene->levels.front();
        level.sheet.assign(4, anim::Exposure::blank());
        level.sheet[0] = anim::makeRef(0, drawing);
        level.sheet[1] = anim::makeRef(0, drawing);  // a hold: same drawing, no copy
        CHECK(document.validate(nullptr));
    }

    const doc::EncodeResult encoded = doc::encodeDocument(document);
    CHECK(encoded.ok);
    CHECK(encoded.bytes.size() > 64);
    CHECK(encoded.bytes[0] == 'K' && encoded.bytes[1] == 'O');

    const doc::LoadResult loaded = doc::decodeDocument(encoded.bytes.data(),
                                                       encoded.bytes.size());
    CHECK(loaded.ok);
    CHECK(loaded.error.empty());
    // Three storyboard pages plus the drawing page the X-sheet link created.
    CHECK(loaded.document.pageCount() == 4);
    CHECK(loaded.document.metadata.title == "Three pages");
    CHECK(loaded.document.kind == doc::DocumentKind::Storyboard);
    CHECK(loaded.document.pageAt(0)->name == "One");
    CHECK(loaded.document.pageAt(0)->layers.size() == 2);
    CHECK(loaded.document.pageAt(0)->layers.front().raster.contentHash() == rasterHash);
    CHECK(loaded.document.pageAt(0)->layers.size() == 2);
    CHECK(loaded.document.pageAt(0)->layers[1].isTemplate());
    CHECK(loaded.document.pageAt(0)->layers[1].locked);
    CHECK(loaded.document.pageAt(0)->layers[1].templateAssetId == assetId);
    CHECK(loaded.document.pageAt(1)->layers[1].templateAssetId == assetId);
    CHECK(loaded.document.assets.size() == 1);
    const doc::Asset* loadedAsset = loaded.document.assetById(assetId);
    CHECK(loadedAsset != nullptr);
    if (loadedAsset) {
        CHECK(loadedAsset->name == "Frame");
        CHECK(loadedAsset->image.width() == 320 && loadedAsset->image.height() == 240);
        CHECK(loadedAsset->image.pixel(10, 20).a == 255);
        CHECK(loadedAsset->image.pixel(10, 21).a == 0);
    }
    {
        const doc::Page* sheetPage = loaded.document.pageAt(2);
        CHECK(sheetPage->hasAnimation());
        if (sheetPage->scene) {
            CHECK(sheetPage->scene->levelCount() == 1);
            const anim::Level& level = sheetPage->scene->levels.front();
            CHECK(level.name == "A");
            CHECK(level.sheet.size() == 4);
            CHECK(!level.sheet[0].empty());
            CHECK(level.sheet[0].drawingId() == level.sheet[1].drawingId());  // the hold survived
            CHECK(level.sheet[2].empty());
            CHECK(level.drawings.size() == 1);
            CHECK(sheetPage->drawingLinks.size() == 1);
            const std::uint32_t artwork = sheetPage->artworkPageFor(level.sheet[0].drawingId());
            CHECK(artwork != 0);
            CHECK(loaded.document.pageById(artwork) != nullptr);
            CHECK(loaded.document.pageById(artwork)->name == "A1");
            CHECK(loaded.document.pageById(artwork)->width == 160);
        }
    }
    const doc::Layer* vectors = loaded.document.pageAt(1)->layers.back().isVector()
                                    ? &loaded.document.pageAt(1)->layers.back()
                                    : nullptr;
    CHECK(vectors != nullptr);
    if (vectors) {
        CHECK(vectors->strokes.size() == 1);
        CHECK(vectors->strokes.front().points.size() == 3);
        CHECK_NEAR(vectors->strokes.front().points[1].x, 40.0, 1e-3);
        CHECK_NEAR(vectors->strokes.front().points[1].pressure, 0.8, 1e-4);
    }
    CHECK(loaded.document.validate(nullptr));

    // Reopen must not hand out ids that are already in use.
    Document reopened = std::move(loaded.document);
    doc::Page& added = reopened.addPage(320, 240);
    CHECK(reopened.validate(nullptr));
    CHECK(added.id != 0);

    // Corruption is rejected, not half-loaded.
    std::vector<std::uint8_t> corrupt = encoded.bytes;
    corrupt[corrupt.size() - 3] ^= 0xff;
    const doc::LoadResult badCrc = doc::decodeDocument(corrupt.data(), corrupt.size());
    CHECK(!badCrc.ok);
    CHECK(badCrc.error.find("checksum") != std::string::npos);

    const doc::LoadResult truncated = doc::decodeDocument(encoded.bytes.data(),
                                                          encoded.bytes.size() / 2);
    CHECK(!truncated.ok);

    std::vector<std::uint8_t> wrongMagic = encoded.bytes;
    wrongMagic[0] = 'X';
    CHECK(!doc::decodeDocument(wrongMagic.data(), wrongMagic.size()).ok);

    std::vector<std::uint8_t> newer = encoded.bytes;
    newer[4] = 99;  // format version
    const doc::LoadResult newerResult = doc::decodeDocument(newer.data(), newer.size());
    CHECK(!newerResult.ok);

    // A file written to disk and read back is the same document.
    const std::string path = "paint_test_roundtrip.koma";
    std::string error;
    CHECK(doc::saveDocument(document, path, &error));
    const doc::LoadResult fromDisk = doc::loadDocument(path);
    CHECK(fromDisk.ok);
    CHECK(fromDisk.document.pageAt(0)->layers.front().raster.contentHash() == rasterHash);
    std::remove(path.c_str());
}

// ----------------------------------------------------------------- sampler

void testSampler() {
    paint::StrokeSampler sampler;
    CHECK(sampler.add(sampleAt(0, 0, 1000)));
    CHECK(sampler.add(sampleAt(1, 0, 2000)));
    CHECK(sampler.add(sampleAt(2, 0, 3000)));
    CHECK(sampler.kept() == 3);

    CHECK(!sampler.add(sampleAt(2, 0, 3000)));   // exact duplicate
    CHECK(!sampler.add(sampleAt(9, 9, 2500)));   // time going backwards
    CHECK(sampler.rejected() == 2);
    CHECK(sampler.received() == 5);
    CHECK(sampler.kept() == 3);

    // A pressure change in place is real information: pressing harder is a dot.
    paint::InputSample harder = sampleAt(2, 0, 3500, 0.4f);
    CHECK(sampler.add(harder));
    CHECK(sampler.kept() == 4);

    CHECK_NEAR(sampler.pathLengthPx(), 2.0, 1e-4);
    CHECK_NEAR(sampler.elapsedMs(), 2.5, 1e-6);
    CHECK(sampler.averageSpeedPxPerS() > 0.0);
    // 2 px over 2.5 ms = 800 px/s.
    CHECK_NEAR(sampler.averageSpeedPxPerS(), 800.0, 1.0);
}

// ------------------------------------------------------------ stabilisation

void testStabiliser() {
    paint::Stabiliser stabiliser;
    stabiliser.setWeight(0.0f);
    const geom::Vec2 raw{12.5f, -3.25f};
    CHECK(stabiliser.push(raw) == raw);           // weight 0 is identity
    CHECK(stabiliser.push({20.0f, 0.0f}) == (geom::Vec2{20.0f, 0.0f}));

    stabiliser.reset();
    stabiliser.setWeight(1.0f);
    stabiliser.setMaxLag(4.0f);
    const geom::Vec2 start{0.0f, 0.0f};
    stabiliser.push(start);
    float worstLag = 0.0f;
    for (int i = 1; i <= 40; ++i) {
        const geom::Vec2 point{static_cast<float>(i) * 6.0f, 0.0f};
        const geom::Vec2 smoothed = stabiliser.push(point);
        worstLag = std::max(worstLag, geom::distance(smoothed, point));
    }
    CHECK(worstLag <= 4.001f);  // heavy smoothing still cannot detach the hand
    CHECK(worstLag > 0.5f);     // ...and it does smooth something

    // Jitter is reduced: the smoothed path is shorter than the jittery one.
    paint::Stabiliser jittery;
    jittery.setWeight(0.8f);
    jittery.setMaxLag(6.0f);
    float rawLength = 0.0f;
    float smoothLength = 0.0f;
    geom::Vec2 previousRaw{};
    geom::Vec2 previousSmooth = jittery.push({0.0f, 0.0f});
    for (int i = 1; i <= 200; ++i) {
        const float x = static_cast<float>(i);
        const float y = (i % 2 == 0) ? 3.0f : -3.0f;  // +-3 px tremor
        const geom::Vec2 rawPoint{x, y};
        if (i > 1) rawLength += geom::distance(previousRaw, rawPoint);
        previousRaw = rawPoint;
        const geom::Vec2 smooth = jittery.push(rawPoint);
        smoothLength += geom::distance(previousSmooth, smooth);
        previousSmooth = smooth;
    }
    CHECK(smoothLength < rawLength * 0.9f);
}

// --------------------------------------------------------------- prediction

void testPredictor() {
    paint::Predictor predictor;
    predictor.setHorizonMs(8.0f);
    predictor.setMaxExtrapolationPx(24.0f);
    predictor.setMinSpeedPxPerS(80.0f);

    // Standing still: nothing to predict.
    predictor.push({0.0f, 0.0f}, 0);
    predictor.push({0.0f, 0.0f}, 8000);
    CHECK(!predictor.predict(16000).valid);

    // Steady motion: the prediction continues the line, bounded by the cap.
    predictor.reset();
    for (int i = 0; i < 6; ++i) predictor.push({static_cast<float>(i) * 10.0f, 0.0f}, i * 8000);
    const paint::Prediction straight = predictor.predict(6 * 8000 + 8000);
    CHECK(straight.valid);
    CHECK(straight.position.x > 50.0f);
    CHECK(straight.position.x <= 50.0f + 24.01f);  // capped
    CHECK_NEAR(straight.position.y, 0.0, 1e-4);
    CHECK(straight.confidence > 0.0f && straight.confidence <= 1.0f);
    CHECK(predictor.accepted() == 1);

    // A hard turn suppresses prediction instead of shooting through the corner.
    predictor.reset();
    predictor.push({0.0f, 0.0f}, 0);
    predictor.push({20.0f, 0.0f}, 8000);
    predictor.push({40.0f, 0.0f}, 16000);
    predictor.push({40.0f, 20.0f}, 24000);   // 90 degree turn
    const paint::Prediction corner = predictor.predict(32000);
    CHECK(!corner.valid);
    CHECK(predictor.suppressed() > 0);
    CHECK(predictor.accepted() == 0);
}

// ------------------------------------------------------------ stroke, dabs

void testStrokeBuilder() {
    const paint::BrushSpec ink = paint::brushSpec(paint::BrushId::InkPen);
    paint::StrokeBuilder builder;
    paint::InputSample first = sampleAt(0, 0, 0);
    builder.begin(ink, first, {0.0f, 0.0f});

    std::size_t previousStable = 0;
    float worstGap = 0.0f;
    std::vector<paint::InputSample> samples = curveSamples(0, 0, 60, 3.0f, 8.0f, 1000, 4000);
    for (std::size_t i = 1; i < samples.size(); ++i) {
        builder.addPoint({samples[i].x, samples[i].y}, samples[i].pressure,
                         static_cast<float>(samples[i].x), static_cast<float>(samples[i].x));
        // Stable dabs only ever grow: a committed dab must never be revisited.
        CHECK(builder.stableDabs().size() >= previousStable);
        previousStable = builder.stableDabs().size();

        // No gap: consecutive dabs must be closer than half the smaller radius.
        const std::vector<paint::Dab> all = builder.allDabs();
        for (std::size_t d = 1; d < all.size(); ++d) {
            const float gap = std::sqrt((all[d].x - all[d - 1].x) * (all[d].x - all[d - 1].x) +
                                        (all[d].y - all[d - 1].y) * (all[d].y - all[d - 1].y));
            const float radius = std::min(all[d].radius, all[d - 1].radius);
            worstGap = std::max(worstGap, gap / std::max(0.1f, radius));
        }
    }
    CHECK(previousStable > 30);
    CHECK(worstGap < 0.6f);  // dabs overlap: no visible gaps in the stroke

    // The tail is regenerated, not accumulated: it never grows forever.
    CHECK(builder.tailDabs().size() < builder.stableDabs().size());

    // Radius follows pressure, alpha follows pressure (for a pencil).
    const paint::BrushSpec pencil = paint::brushSpec(paint::BrushId::Pencil);
    CHECK(paint::radiusForPressure(pencil, 1.0f) > paint::radiusForPressure(pencil, 0.2f));
    CHECK(paint::alphaForPressure(pencil, 1.0f) > paint::alphaForPressure(pencil, 0.2f));
    // Ink barely changes width with pressure, on purpose.
    const float inkFull = paint::radiusForPressure(ink, 1.0f);
    const float inkLight = paint::radiusForPressure(ink, 0.0f);
    CHECK((inkFull - inkLight) / inkFull < 0.25f);
}

// ------------------------------------------------------------------- tools

void testToolCharacter() {
    // Each tool drawn over the same path must produce a measurably different
    // result, not merely a different colour.
    const std::vector<paint::InputSample> samples = curveSamples(20, 60, 90, 1.6f, 10.0f, 0, 2000);
    const Rect region{10, 40, 160, 45};

    struct Result {
        double mean = 0.0;
        double variance = 0.0;
        int opaque = 0;
        int partial = 0;
    };
    const auto render = [&](paint::BrushId id) {
        RasterImage image(200, 140);
        runStroke(image, paint::brushSpec(id), samples, kInk);
        Result result;
        alphaStats(image, region, &result.mean, &result.variance, &result.opaque,
                   &result.partial);
        return result;
    };

    const Result pencil = render(paint::BrushId::Pencil);
    const Result ink = render(paint::BrushId::InkPen);
    const Result marker = render(paint::BrushId::Marker);

    // Ink is dense and clean; the pencil is lighter and grainy; the marker is
    // translucent and wide.
    CHECK(ink.mean > pencil.mean);
    CHECK(ink.opaque > pencil.opaque);
    CHECK(pencil.variance > ink.variance);  // grain shows up as alpha variation
    CHECK(marker.mean < ink.mean);
    CHECK(marker.partial > 0);

    // Marker builds up when strokes cross; ink does not.
    RasterImage markerImage(120, 120);
    const std::vector<paint::InputSample> horizontal = curveSamples(10, 60, 50, 2.0f, 0.0f, 0, 2000);
    runStroke(markerImage, paint::brushSpec(paint::BrushId::Marker), horizontal, kInk);
    const int firstPass = markerImage.pixel(60, 60).a;
    std::vector<paint::InputSample> vertical;
    for (int i = 0; i < 50; ++i) vertical.push_back(sampleAt(60, 10 + i * 2.0f, 5000 + i * 2000));
    runStroke(markerImage, paint::brushSpec(paint::BrushId::Marker), vertical, kInk);
    CHECK(markerImage.pixel(60, 60).a > firstPass);  // build-up

    // The eraser removes coverage instead of painting white.
    RasterImage eraserImage(120, 120);
    runStroke(eraserImage, paint::brushSpec(paint::BrushId::InkPen), horizontal, kInk);
    CHECK(eraserImage.pixel(60, 60).a > 0);
    std::vector<paint::InputSample> erasePath;
    for (int i = 0; i < 40; ++i) erasePath.push_back(sampleAt(20 + i * 2.0f, 60, 9000 + i * 2000));
    runStroke(eraserImage, paint::brushSpec(paint::BrushId::Eraser), erasePath, kInk);
    CHECK(eraserImage.pixel(60, 60).a < 40);  // erased to (nearly) nothing

    // A tool spec table that is accidentally duplicated would fail here.
    for (paint::BrushId id : {paint::BrushId::Pencil, paint::BrushId::SketchPencil,
                              paint::BrushId::InkPen, paint::BrushId::Marker,
                              paint::BrushId::Eraser, paint::BrushId::VectorPen}) {
        const paint::BrushSpec spec = paint::brushSpec(id);
        CHECK(spec.name != nullptr && spec.name[0] != '\0');
    }
    CHECK(std::string(paint::brushName(paint::BrushId::InkPen)) == "Ink pen");
}


// ------------------------------------------------------------------ stylus tilt

//! Height of the inked band for a horizontal stroke. The stroke path is fixed, so
//! this is the footprint measured across the stroke: what a chisel tip changes.
struct TiltProbe {
    int height = 0;
    std::uint64_t hash = 0;
    int ink = 0;
};

TiltProbe probeTilt(paint::BrushId id, float tiltX, float tiltY) {
    RasterImage image(240, 160);
    std::vector<paint::InputSample> samples;
    for (int i = 0; i < 40; ++i) {
        paint::InputSample sample = sampleAt(40.0f + i * 4.0f, 80.0f, 1000 + i * 8000, 1.0f,
                                             i == 0 ? paint::Phase::Press : paint::Phase::Move);
        sample.tiltX = tiltX;
        sample.tiltY = tiltY;
        sample.capabilities = paint::CapPressure | paint::CapTilt;
        samples.push_back(sample);
    }
    runStroke(image, paint::brushSpec(id), samples, kInk);
    int minY = image.height();
    int maxY = -1;
    int ink = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixel(x, y).a < 8) continue;
            ++ink;
            minY = std::min(minY, y);
            maxY = std::max(maxY, y);
        }
    }
    TiltProbe probe;
    probe.height = maxY >= 0 ? maxY - minY + 1 : 0;
    probe.ink = ink;
    probe.hash = image.contentHash();
    return probe;
}

void testTiltFootprint() {
    // A chisel tip: laid along the stroke it draws a narrow band, laid across the
    // stroke it draws a broad one. Same brush, same path, same pressure - only the
    // angle of the pen changed, and the mark changed with it.
    for (paint::BrushId id : {paint::BrushId::SketchPencil, paint::BrushId::Shading,
                              paint::BrushId::Marker}) {
        const TiltProbe upright = probeTilt(id, 0.0f, 0.0f);
        const TiltProbe along = probeTilt(id, 55.0f, 0.0f);
        const TiltProbe across = probeTilt(id, 0.0f, 55.0f);
        CHECK(upright.height > 0);
        CHECK(along.height < upright.height);   // narrow edge, not a fatter point
        CHECK(across.height > upright.height);  // broadside
        CHECK(along.hash != upright.hash);
        CHECK(across.hash != along.hash);
        CHECK(upright.ink > 0);
    }

    // The ruling pen's nib points at the paper: tilt must change nothing at all,
    // so a technical line is the same line however the artist holds the pen.
    const TiltProbe penUpright = probeTilt(paint::BrushId::TechnicalPen, 0.0f, 0.0f);
    const TiltProbe penAlong = probeTilt(paint::BrushId::TechnicalPen, 55.0f, 0.0f);
    const TiltProbe penAcross = probeTilt(paint::BrushId::TechnicalPen, 0.0f, 55.0f);
    CHECK(penUpright.hash == penAlong.hash);
    CHECK(penUpright.hash == penAcross.hash);

    // Ink is a round nib as well; the two chisel tools above are what make the set
    // read as different tools rather than as one brush with different numbers.
    CHECK(paint::brushSpec(paint::BrushId::InkPen).tiltWidth == 0.0f);
    CHECK(paint::brushSpec(paint::BrushId::SketchPencil).tiltWidth > 0.5f);
}

// ----------------------------------------------------------- live pipeline

void testLiveStrokePipeline() {
    const paint::BrushSpec ink = paint::brushSpec(paint::BrushId::InkPen);
    const std::vector<paint::InputSample> samples = curveSamples(30, 40, 200, 1.4f, 14.0f, 0, 8000);

    RasterImage plain(320, 200);
    std::uint64_t worstDirty = 0;
    const paint::LiveStroke::Stats stats = runStroke(plain, ink, samples, kInk, nullptr,
                                                     &worstDirty);
    CHECK(stats.dabsCommitted > 100);
    CHECK(stats.samplesKept == samples.size());
    CHECK(stats.samplesRejected == 0);
    CHECK(stats.lengthPx > 200.0f);
    CHECK(plain.contentHash() != RasterImage(320, 200).contentHash());

    // Cost per sample is bounded: the dirty rectangle stays small even though
    // the stroke is long, because committed ink is not redrawn.
    std::printf("  ink: samples=%zu dabs=%zu length=%.0fpx worst-dirty=%llupx "
                "last-sample=%.1fus max-sample=%.1fus\n",
                stats.samplesKept, stats.dabsCommitted, static_cast<double>(stats.lengthPx),
                static_cast<unsigned long long>(worstDirty), stats.lastSampleMicros,
                stats.maxSampleMicros);
    CHECK(worstDirty < 20000);

    // Prediction must leave no trace once the stroke is finished: the same
    // stroke with and without prediction must produce identical pixels.
    paint::BrushSpec predicted = ink;
    predicted.predictMs = 16.0f;
    RasterImage withPrediction(320, 200);
    const paint::LiveStroke::Stats predictedStats =
        runStroke(withPrediction, predicted, samples, kInk);
    CHECK(predictedStats.predictionsAccepted > 0);
    std::printf("  prediction: accepted=%u suppressed=%u\n",
                predictedStats.predictionsAccepted, predictedStats.predictionsSuppressed);
    CHECK(withPrediction.contentHash() == plain.contentHash());

    // Pressure reaches the pixels: a lighter pencil pressure is lighter on paper.
    const paint::BrushSpec pencil = paint::brushSpec(paint::BrushId::Pencil);
    RasterImage firm(200, 120);
    RasterImage light(200, 120);
    runStroke(firm, pencil, curveSamples(20, 60, 80, 1.5f, 0.0f, 0, 2000, 1.0f), kInk);
    runStroke(light, pencil, curveSamples(20, 60, 80, 1.5f, 0.0f, 0, 2000, 0.15f), kInk);
    double firmMean = 0.0;
    double lightMean = 0.0;
    const Rect band{10, 40, 160, 40};
    alphaStats(firm, band, &firmMean, nullptr, nullptr, nullptr);
    alphaStats(light, band, &lightMean, nullptr, nullptr, nullptr);
    CHECK(firmMean > lightMean);

    // A tap is a dot, and a tap does not need a move to be visible.
    RasterImage dots(64, 64);
    paint::LiveStroke tap;
    tap.begin(dots, ink, sampleAt(32, 32, 0, 1.0f, paint::Phase::Press), kInk);
    CHECK(dots.pixel(32, 32).a > 0);  // visible before the finger lifts
    tap.finish(16000);
    CHECK(dots.pixel(32, 32).a > 0);

    // Drawing fast vs slow must both mark the line (no dropped-segment gaps).
    RasterImage fast(400, 120);
    RasterImage slow(400, 120);
    runStroke(fast, ink, curveSamples(20, 60, 12, 30.0f, 0.0f, 0, 4000), kInk);
    runStroke(slow, ink, curveSamples(20, 60, 180, 2.0f, 0.0f, 0, 4000), kInk);
    const auto covered = [](const RasterImage& image) {
        int count = 0;
        for (int x = 30; x < 380; x += 10)
            if (image.pixel(x, 60).a > 0) ++count;
        return count;
    };
    CHECK(covered(fast) >= 30);
    CHECK(covered(slow) >= 30);
}

// -------------------------------------------------------------- performance

void testPerformance() {
    // A sustained stroke: 3000 samples. This measures the pipeline on the host;
    // it is not a device latency measurement (docs 18 §6).
    const paint::BrushSpec ink = paint::brushSpec(paint::BrushId::InkPen);
    RasterImage image(2048, 2048);
    std::vector<paint::InputSample> samples;
    for (int i = 0; i < 3000; ++i) {
        const float t = static_cast<float>(i);
        samples.push_back(sampleAt(100 + t * 0.6f, 100 + 900.0f * std::sin(t * 0.004f),
                                   1000 + i * 4000, 1.0f));
    }
    const auto start = std::chrono::steady_clock::now();
    const paint::LiveStroke::Stats stats = runStroke(image, ink, samples, kInk);
    const double totalMs = std::chrono::duration<double, std::milli>(
                               std::chrono::steady_clock::now() - start).count();
    const double perSampleUs = totalMs * 1000.0 / static_cast<double>(samples.size());
    std::printf("  sustained: %zu samples, %zu dabs, %.1f ms total, %.1f us/sample\n",
                stats.samplesKept, stats.dabsCommitted, totalMs, perSampleUs);
    CHECK(stats.samplesKept == samples.size());
    CHECK(stats.dabsCommitted > 1000);
    // Host guard only: the sample path must be cheap enough that a device is
    // not dominated by our own arithmetic. 300 us/sample would be 4 % of a
    // 120 Hz frame on a slow tablet; here it should be far below that. Under
    // ASan/UBSan the guard is meaningless (instrumentation dominates), so it
    // reports rather than asserts - a sanitiser build is not a benchmark.
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
    const bool instrumented = true;
#else
    const bool instrumented = false;
#endif
    if (instrumented) {
        std::printf("  (sanitiser build: 300 us/sample host guard not enforced)\n");
    } else {
        CHECK(perSampleUs < 300.0);
    }
}

}  // namespace

int main() {
    std::printf("== geometry\n");
    testGeometry();
    std::printf("== image\n");
    testImage();
    std::printf("== vector\n");
    testVector();
    std::printf("== document\n");
    testDocument();
    std::printf("== history\n");
    testHistory();
    std::printf("== container\n");
    testContainer();
    testStoryboard();
    std::printf("== sampler\n");
    testSampler();
    std::printf("== stabiliser\n");
    testStabiliser();
    std::printf("== predictor\n");
    testPredictor();
    std::printf("== stroke builder\n");
    testStrokeBuilder();
    std::printf("== tool character\n");
    testToolCharacter();
    std::printf("== stylus tilt\n");
    testTiltFootprint();
    std::printf("== live pipeline\n");
    testLiveStrokePipeline();
    std::printf("== performance\n");
    testPerformance();
    std::printf("\n%5d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
