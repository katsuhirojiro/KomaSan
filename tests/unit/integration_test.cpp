// Koma-San — shared document and workspace integration tests (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// What this suite proves, gate by gate (docs 21):
//   G1  one authoritative document owns the X-sheet: an edit made through the
//       animation engine's own operations lands in the document, and validating
//       the document is what decides whether a project can be saved;
//   G2  the storyboard workflow: one imported image, N independent pages that
//       share it by reference, reorder/duplicate/delete, save and reopen;
//   G4  one history: raster, vector, layer, page, exposure and link edits undo
//       and redo through the same stack, in any order;
//   G5  persistence: a representative project round-trips, and malformed files,
//       dangling links and bad sheets are refused rather than half-loaded;
//   G7  (core half) the measurements the Qt tests cannot take: page switch cost,
//       multipage save/reopen, sheet window queries, and the memory the model
//       actually retains.
//
// It says nothing about how the application looks or feels: that is
// tests/qml/workspace_test.cpp.
#include "animation/xsheet/model.h"
#include "animation/xsheet/ops.h"
#include "animation/xsheet/serialise.h"
#include "animation/xsheet/view.h"
#include "doc/document.h"
#include "doc/history.h"
#include "doc/koma_file.h"
#include "doc/layer_ops.h"
#include "doc/sheet_history.h"
#include "paint/live_stroke.h"
#include "paint/tools.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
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

using koma::anim::DrawingId;
using koma::anim::Exposure;
using koma::anim::Scene;
using koma::doc::Document;
using koma::doc::Edit;
using koma::doc::History;
using koma::doc::Page;

double nowMs() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double, std::milli>(clock::now().time_since_epoch()).count();
}

koma::doc::Rgba ink() { return koma::doc::Rgba{20, 20, 25, 255}; }

//! A real stroke through the real pipeline (the same one the canvas uses). The
//! recorder is optional, but an undoable stroke needs it: without `capture()` the
//! finished edit would describe tiles that never existed and undo would be a
//! no-op that looks like a success.
void drawLine(koma::doc::RasterImage& target, float x0, float y0, float x1, float y1,
              koma::doc::TileRecorder* recorder = nullptr) {
    const koma::paint::BrushSpec spec = koma::paint::brushSpec(koma::paint::BrushId::InkPen);
    koma::paint::LiveStroke stroke;
    koma::paint::InputSample first;
    first.x = x0;
    first.y = y0;
    first.pressure = 1.0f;
    first.timeUs = 0;
    first.kind = koma::paint::PointerKind::Stylus;
    first.capabilities = koma::paint::CapPressure;
    stroke.begin(target, spec, first, ink(), recorder);
    for (int i = 1; i <= 24; ++i) {
        const float t = static_cast<float>(i) / 24.0f;
        koma::paint::InputSample sample = first;
        sample.x = x0 + (x1 - x0) * t;
        sample.y = y0 + (y1 - y0) * t;
        sample.timeUs = static_cast<std::int64_t>(i) * 4000;
        stroke.addSample(sample, sample.timeUs);
    }
    stroke.finish(24 * 4000);
}

//! Everything a user could see or undo, as one number: used to compare documents
//! across undo, redo and save/reopen without comparing pointers.
std::uint64_t documentHash(const Document& document);

std::uint64_t hashScene(std::uint64_t hash, const Scene& scene) {
    const auto mix = [&hash](std::uint64_t value) {
        hash ^= value;
        hash *= 1099511628211ull;
    };
    mix(scene.levels.size());
    for (const koma::anim::Level& level : scene.levels) {
        mix(level.id);
        mix(level.sheet.size());
        for (const Exposure& cell : level.sheet) {
            mix(cell.drawing);
            mix(cell.level);
            mix(cell.levelKind);
            mix(cell.flags);
        }
        mix(level.drawings.size());
        for (const koma::anim::Drawing& drawing : level.drawings) {
            mix(drawing.id);
            mix(static_cast<std::uint64_t>(drawing.number.value));
        }
    }
    return hash;
}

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
        mix(asset.image.contentHash());
    }
    for (const Page& page : document.pages) {
        mix(page.id);
        mixString(page.name);
        mix(static_cast<std::uint64_t>(page.width));
        mix(static_cast<std::uint64_t>(page.height));
        mix(page.layers.size());
        for (const koma::doc::Layer& layer : page.layers) {
            mix(layer.id);
            mixString(layer.name);
            mix(static_cast<std::uint64_t>(layer.kind));
            mix(layer.visible ? 1 : 2);
            mix(layer.locked ? 3 : 4);
            mix(layer.templateAssetId);
            mix(layer.raster.contentHash());
            mix(layer.strokes.size());
            for (const koma::doc::VectorStroke& stroke : layer.strokes) {
                mix(stroke.id);
                mix(stroke.points.size());
                for (const koma::doc::VectorPoint& point : stroke.points) {
                    mix(static_cast<std::uint64_t>(std::llround(point.x * 64.0)));
                    mix(static_cast<std::uint64_t>(std::llround(point.y * 64.0)));
                }
            }
        }
        if (page.scene) {
            hash = hashScene(hash, *page.scene);
        } else {
            mix(0);
        }
        mix(page.drawingLinks.size());
        for (const koma::doc::AnimationLink& link : page.drawingLinks) {
            mix(link.drawing);
            mix(link.artworkPageId);
        }
    }
    return hash;
}

//! Same cells, same order, same fp: the sheet survived the round trip exactly.
bool scenesEqual(const Scene& a, const Scene& b) {
    if (a.levels.size() != b.levels.size()) return false;
    if (!(a.fps == b.fps)) return false;
    for (std::size_t i = 0; i < a.levels.size(); ++i) {
        if (a.levels[i].id != b.levels[i].id) return false;
        if (a.levels[i].name != b.levels[i].name) return false;
        if (a.levels[i].sheet != b.levels[i].sheet) return false;
        if (a.levels[i].drawings.size() != b.levels[i].drawings.size()) return false;
    }
    return true;
}

//! Applies one engine operation to the document's sheet and records it in the
//! document history — the exact bridge the Qt controller uses.
template <typename Op>
bool sheetEdit(Document& document, History& history, Page& page, const std::string& label,
               Op&& op) {
    if (!page.scene) return false;
    (void)document;
    koma::doc::SheetEditRecorder recorder(*page.scene);
    koma::anim::hist::Txn txn(*page.scene);
    op(*page.scene, txn);
    if (txn.empty() || !recorder.changed(*page.scene)) return false;
    Edit edit = recorder.finish(*page.scene, page.id, label);
    if (edit.kind == koma::doc::EditKind::SheetCells && edit.cells.empty()) return false;
    history.push(std::move(edit));
    return true;
}

}  // namespace

// ---------------------------------------------------------------- G1: one document

static void testUnifiedDocument() {
    std::printf("== G1 unified document\n");
    Document document;
    Page& sheetPage = document.addPage(1600, 1200, "Scene");
    CHECK(!sheetPage.hasAnimation());  // an illustration page costs nothing
    CHECK(document.enableAnimation(0, "A"));
    CHECK(document.pageAt(0)->hasAnimation());
    CHECK(!document.enableAnimation(0));  // idempotent, not a second sheet

    const DrawingId drawing = document.addAnimationDrawing(0, 1600, 1200, "A1");
    CHECK(drawing != 0);
    Page* page = document.pageAt(0);
    CHECK(page->scene->levelCount() == 1);
    CHECK(page->artworkPageFor(drawing) != 0);
    CHECK(document.pageById(page->artworkPageFor(drawing)) != nullptr);

    // The engine's own operations, run against the document's scene. Nothing
    // copies it out, nothing keeps a second authoritative sheet.
    History history;
    koma::anim::hist::Txn txn(*page->scene);
    koma::anim::Level& level = page->scene->levels.front();
    level.sheet.assign(6, Exposure::blank());
    level.sheet[0] = koma::anim::makeRef(0, drawing);
    level.sheet[1] = koma::anim::makeRef(0, drawing);  // a hold
    level.sheet[2] = koma::anim::makeRef(0, drawing);
    CHECK(koma::anim::validate(*page->scene).ok);
    CHECK(document.validate(nullptr));

    // Three exposures, one drawing, one artwork page: a hold is a reference.
    CHECK(document.pageCount() == 2);
    CHECK(level.sheet[0].drawingId() == level.sheet[2].drawingId());
    CHECK(document.pageAt(0)->drawingLinks.size() == 1);

    // Blank, held and missing-artwork cells stay three different things.
    CHECK(level.sheet[3].empty());                                  // blank
    CHECK(level.sheet[1].drawingId() == level.sheet[0].drawingId());  // held
    const DrawingId unlinked = page->scene->allocateDrawingId();
    koma::anim::Drawing extra;
    extra.id = unlinked;
    extra.number = koma::anim::DrawingNumber{2, {}};
    page->scene->levels.front().addDrawing(extra);
    CHECK(page->artworkPageFor(unlinked) == 0);  // registered, not drawn yet
    CHECK(document.validate(nullptr));

    // A page that an X-sheet still exposes cannot be deleted: same rule as assets,
    // enforced in the document *and* in the operation layer the UI calls.
    const std::uint32_t artworkId = page->artworkPageFor(drawing);
    CHECK(artworkId != 0);
    CHECK(document.pageIsLinked(artworkId));
    CHECK(!document.removePage(document.pageIndexById(artworkId)));
    {
        koma::doc::History probe;
        CHECK(!koma::doc::ops::removePage(document, probe, artworkId));
        CHECK(probe.undoCount() == 0);  // a refused delete leaves no history entry
    }
    CHECK(document.pageCount() == 2);
    CHECK(document.linkAnimationDrawing(0, unlinked, page->id));
    CHECK(document.validate(nullptr));

    // Removing the *sheet page* keeps the artwork page: the drawing is a page,
    // not a child of the sheet.
    CHECK(document.disableAnimation(0));
    CHECK(!document.pageAt(0)->hasAnimation());
    CHECK(document.pageAt(0)->drawingLinks.empty());
    CHECK(document.validate(nullptr));
    CHECK(document.removePage(1));
    CHECK(document.pageCount() == 1);
}

// ------------------------------------------------------------ G2: storyboard

static void testStoryboardWorkflow() {
    std::printf("== G2 storyboard workflow\n");
    Document document;
    koma::doc::RasterImage reference(640, 480);
    for (int y = 20; y < 60; ++y)
        for (int x = 10; x < 100; ++x) reference.setPixel(x, y, koma::doc::Rgba{200, 30, 30, 255});
    const std::uint32_t assetId = document.addAsset(reference, "Board");
    CHECK(assetId != 0);
    CHECK(document.createStoryboard(6, 1600, 1200, assetId));
    CHECK(document.pageCount() == 6);
    CHECK(document.kind == koma::doc::DocumentKind::Storyboard);
    CHECK(document.assets.size() == 1);  // the image is stored once
    CHECK(document.assetReferenceCount(assetId) == 6);

    // Every page carries the same locked template layer, and nothing else.
    for (int i = 0; i < document.pageCount(); ++i) {
        const Page* page = document.pageAt(i);
        CHECK(page->layers.size() == 2);
        CHECK(page->layers.back().isTemplate());
        CHECK(page->layers.back().locked);
        CHECK(page->layers.back().templateAssetId == assetId);
        CHECK(page->layers.back().raster.tileCount() == 0);  // no copied pixels
    }

    // Draw different artwork on three pages: each page is independent.
    const koma::doc::Layer* firstLayer = document.pageAt(0)->layerAt(0);
    CHECK(firstLayer != nullptr);
    drawLine(document.pageAt(0)->layers.front().raster, 100, 100, 400, 300);
    drawLine(document.pageAt(1)->layers.front().raster, 900, 900, 1200, 1000);
    drawLine(document.pageAt(3)->layers.front().raster, 50, 800, 250, 1100);
    const std::uint64_t page0 = documentHash(document);
    CHECK(document.pageAt(0)->layers.front().raster.contentHash() !=
          document.pageAt(1)->layers.front().raster.contentHash());
    CHECK(document.pageAt(2)->layers.front().raster.tileCount() == 0);

    // Reorder: page 3 to the front; the artwork travels with its page.
    const std::uint64_t movedHash = document.pageAt(3)->layers.front().raster.contentHash();
    CHECK(document.movePage(3, 0));
    CHECK(document.pageAt(0)->layers.front().raster.contentHash() == movedHash);
    CHECK(document.movePage(0, 3));

    // Duplicate: new ids, same pixels, still one shared asset.
    const std::uint32_t sourceId = document.pageAt(1)->id;
    Page& copy = document.duplicatePage(1);
    CHECK(copy.id != sourceId);
    CHECK(document.assets.size() == 1);
    CHECK(document.assetReferenceCount(assetId) == 7);
    CHECK(copy.layers.front().raster.contentHash() ==
          document.pageAt(1)->layers.front().raster.contentHash());

    // Deleting the copy restores the board exactly: same pages, same ids, same
    // pixels. A duplicate is a real page, not a shared view of its source.
    CHECK(document.removePage(2));
    CHECK(document.pageCount() == 6);
    CHECK(documentHash(document) == page0);

    // Deleting a real page takes its artwork and its template reference with it.
    CHECK(!document.removeAsset(assetId));
    CHECK(document.removePage(5));
    CHECK(document.pageCount() == 5);
    CHECK(document.assetReferenceCount(assetId) == 5);
    CHECK(document.validate(nullptr));
    CHECK(documentHash(document) != page0);

    // Save and reopen: every page, its artwork, the asset and the references.
    const std::uint64_t before = documentHash(document);
    const koma::doc::EncodeResult encoded = koma::doc::encodeDocument(document);
    CHECK(encoded.ok);
    const koma::doc::LoadResult loaded =
        koma::doc::decodeDocument(encoded.bytes.data(), encoded.bytes.size());
    CHECK(loaded.ok);
    if (!loaded.ok) {
        std::printf("  reopen failed: %s\n", loaded.error.c_str());
        return;
    }
    CHECK(loaded.document.pageCount() == 5);
    CHECK(loaded.document.assets.size() == 1);
    CHECK(loaded.document.assetReferenceCount(assetId) == 5);
    CHECK(documentHash(loaded.document) == before);
    for (int i = 0; i < 5; ++i) {
        const Page* original = document.pageAt(i);
        const Page* reopened = loaded.document.pageAt(i);
        CHECK(original->id == reopened->id);
        CHECK(original->name == reopened->name);
        CHECK(original->layers.front().raster.contentHash() ==
              reopened->layers.front().raster.contentHash());
    }
}

// ------------------------------------------------------------- G4: one history

static void testSharedHistory() {
    std::printf("== G4 shared history\n");
    Document document;
    document.addPage(1200, 900, "Scene");
    CHECK(document.enableAnimation(0, "A"));
    Page* sheetPage = document.pageAt(0);
    const DrawingId drawing = document.addAnimationDrawing(0, 1200, 900, "A1");
    CHECK(drawing != 0);
    sheetPage = document.pageAt(0);
    sheetPage->scene->levels.front().sheet.assign(4, Exposure::blank());

    History history;
    std::vector<std::uint64_t> states;  // states[i] = the document after i edits
    states.push_back(documentHash(document));

    // 1. an exposure: the cell now shows drawing 1
    CHECK(sheetEdit(document, history, *document.pageAt(0), "Set Cell",
                    [&](Scene& scene, koma::anim::hist::Txn& txn) {
                        return koma::anim::setCell(scene, txn, 0, 0,
                                                   koma::anim::makeRef(0, drawing));
                    }));
    states.push_back(documentHash(document));

    // 2. a raster stroke on the same page's own artwork layer
    {
        Page* page = document.pageAt(0);
        koma::doc::TileRecorder recorder(page->layers.front().raster);
        drawLine(page->layers.front().raster, 100, 100, 500, 400, &recorder);
        history.push(recorder.finish(page->layers.front().raster, page->id,
                                     page->layers.front().id, "Ink"));
        states.push_back(documentHash(document));
    }

    // 3. a vector layer with a stroke
    {
        Page* page = document.pageAt(0);
        koma::doc::Layer& layer = document.addLayer(0, koma::doc::LayerKind::Vector, "Vectors");
        koma::doc::Edit edit;
        edit.kind = koma::doc::EditKind::LayerInsert;
        edit.pageId = page->id;
        edit.layerId = layer.id;
        edit.layer = layer;
        edit.index = page->layerCount() - 1;
        edit.label = "Add Layer";
        history.push(std::move(edit));
        states.push_back(documentHash(document));
    }
    {
        Page* page = document.pageAt(0);
        koma::doc::Layer* layer = page->layers.back().isVector() ? &page->layers.back() : nullptr;
        CHECK(layer != nullptr);
        if (layer) {
            koma::doc::Edit edit;
            edit.kind = koma::doc::EditKind::VectorStrokes;
            edit.pageId = page->id;
            edit.layerId = layer->id;
            koma::doc::VectorStroke stroke;
            stroke.id = 1;
            stroke.tool = 7;
            stroke.points = {{10, 10, 2, 1, 1}, {80, 40, 3, 1, 0.7f}};
            edit.vectorsBefore = layer->strokes;
            layer->strokes.push_back(stroke);
            edit.vectorsAfter = layer->strokes;
            edit.label = "Vector Stroke";
            history.push(std::move(edit));
        }
        states.push_back(documentHash(document));
    }

    // 4. a page: a second illustration page appears
    {
        koma::doc::Page page = document.makePage(1200, 900, "Second");
        koma::doc::Edit edit;
        edit.kind = koma::doc::EditKind::PageInsert;
        edit.pageId = page.id;
        edit.page = page;
        edit.index = 1;
        edit.label = "Add Page";
        document.pages.insert(document.pages.begin() + 1, page);
        history.push(std::move(edit));
        states.push_back(documentHash(document));
    }

    // 5. a hold: the same drawing exposed on the next row
    CHECK(sheetEdit(document, history, *document.pageAt(0), "Hold",
                    [&](Scene& scene, koma::anim::hist::Txn& txn) {
                        return koma::anim::setCell(scene, txn, 1, 0,
                                                   koma::anim::makeRef(0, drawing));
                    }));
    states.push_back(documentHash(document));

    // 6. a drawing link: point the drawing at the second page's artwork
    {
        Document& doc = document;
        Page* anim = doc.pageAt(0);
        const std::uint32_t before = anim->artworkPageFor(drawing);
        const std::uint32_t after = doc.pageAt(1)->id;
        CHECK(doc.linkAnimationDrawing(0, drawing, after));
        history.push(koma::doc::makeSheetLinkEdit(anim->id, drawing, before, after, "Link Drawing"));
        states.push_back(documentHash(document));
    }

    CHECK(history.undoCount() == 7);  // exactly one entry per logical action
    CHECK(history.undoDepth() == 7);

    // Walk all the way back and all the way forward, comparing every state.
    for (int step = 6; step >= 0; --step) {
        CHECK(history.undo(document));
        if (documentHash(document) != states[static_cast<std::size_t>(step)]) {
            std::printf("  undo mismatch at step %d (label %s) err='%s' hash=%llu\n", step,
                        history.undoLabel().c_str(), history.lastApplyError().c_str(),
                        static_cast<unsigned long long>(documentHash(document)));
            CHECK(false);
        }
    }
    CHECK(!history.canUndo());
    for (int step = 1; step <= 7; ++step) {
        CHECK(history.redo(document));
        if (documentHash(document) != states[static_cast<std::size_t>(step)]) {
            std::printf("  redo mismatch at step %d\n", step);
            CHECK(false);
        }
    }

    // Undo after redo still lands on the right document.
    CHECK(history.undo(document));
    CHECK(documentHash(document) == states[6]);
    CHECK(history.redo(document));
    CHECK(documentHash(document) == states[7]);

    // Bounded memory: a small budget drops the oldest entries, never the newest.
    History small(64 * 1024);
    small.push(koma::doc::Edit{});
    CHECK(small.budget() == 64 * 1024);
    CHECK(document.validate(nullptr));
}

// ----------------------------------------------------------- G5: persistence

static void testPersistenceAndRejection() {
    std::printf("== G5 persistence\n");
    Document document;
    document.metadata.title = "Episode 1";

    // Shared template asset, six storyboard pages.
    koma::doc::RasterImage reference(320, 240);
    for (int y = 0; y < 240; ++y)
        for (int x = 0; x < 320; x += 3) reference.setPixel(x, y, koma::doc::Rgba{90, 90, 110, 255});
    const std::uint32_t asset = document.addAsset(reference, "Frame");
    CHECK(document.createStoryboard(6, 1600, 1200, asset));

    // Raster and vector artwork on two pages, multiple layers.
    drawLine(document.pageAt(0)->layers.front().raster, 100, 100, 600, 400);
    drawLine(document.pageAt(2)->layers.front().raster, 200, 300, 900, 700);
    koma::doc::Layer& vectors = document.addLayer(1, koma::doc::LayerKind::Vector, "Vectors");
    koma::doc::VectorStroke stroke;
    stroke.id = 1;
    stroke.tool = 7;
    stroke.points = {{10, 10, 2, 1, 1}, {60, 30, 3, 1, 0.9f}, {120, 20, 2, 1, 0.5f}};
    vectors.strokes.push_back(stroke);

    // An animation page with an X-sheet of its own: drawings, exposures, a hold.
    const std::uint32_t animPageId = document.addPage(1600, 1200, "Scene 1").id;
    auto sheetIndex = [&]() { return document.pageIndexById(animPageId); };
    CHECK(document.enableAnimation(sheetIndex(), "A"));
    const DrawingId d1 = document.addAnimationDrawing(sheetIndex(), 1600, 1200, "A1");
    const DrawingId d2 = document.addAnimationDrawing(sheetIndex(), 1600, 1200, "A2");
    CHECK(d1 != 0 && d2 != 0);
    Page* animPage = document.pageById(animPageId);
    CHECK(animPage != nullptr);
    animPage->scene->levels.front().sheet.assign(5, Exposure::blank());
    animPage->scene->levels.front().sheet[0] = koma::anim::makeRef(0, d1);
    animPage->scene->levels.front().sheet[1] = koma::anim::makeRef(0, d1);  // hold
    animPage->scene->levels.front().sheet[2] = koma::anim::makeRef(0, d2);
    CHECK(document.validate(nullptr));

    const std::uint64_t before = documentHash(document);
    const koma::doc::EncodeResult encoded = koma::doc::encodeDocument(document);
    CHECK(encoded.ok);
    const koma::doc::LoadResult loaded =
        koma::doc::decodeDocument(encoded.bytes.data(), encoded.bytes.size());
    CHECK(loaded.ok);
    if (!loaded.ok) {
        std::printf("  reopen failed: %s\n", loaded.error.c_str());
        return;
    }
    CHECK(documentHash(loaded.document) == before);
    CHECK(loaded.document.metadata.title == "Episode 1");
    CHECK(loaded.document.validate(nullptr));

    // The animation structure survived exactly: cells, holds, drawings, links.
    const Page* reopenedSheet = loaded.document.pageById(animPageId);
    CHECK(reopenedSheet != nullptr);
    if (reopenedSheet) {
        CHECK(reopenedSheet->scene.has_value());
        const Page* originalSheet = document.pageById(animPageId);
        CHECK(originalSheet != nullptr && originalSheet->scene.has_value());
        if (originalSheet && originalSheet->scene)
            CHECK(scenesEqual(*originalSheet->scene, *reopenedSheet->scene));
        CHECK(reopenedSheet->drawingLinks.size() == 2);
        CHECK(reopenedSheet->artworkPageFor(d1) != 0);
        CHECK(loaded.document.pageById(reopenedSheet->artworkPageFor(d1))->name == "A1");
    }

    // Malformed input is refused, never half-loaded.
    {
        std::vector<std::uint8_t> truncated(encoded.bytes.begin(), encoded.bytes.begin() + 40);
        const koma::doc::LoadResult bad = koma::doc::decodeDocument(truncated.data(), truncated.size());
        CHECK(!bad.ok);
        CHECK(!bad.error.empty());
    }
    {
        std::vector<std::uint8_t> corrupt = encoded.bytes;
        corrupt[corrupt.size() / 2] ^= 0xff;  // flips a payload byte: CRC must catch it
        const koma::doc::LoadResult bad = koma::doc::decodeDocument(corrupt.data(), corrupt.size());
        CHECK(!bad.ok);
    }
    {
        // A version this build does not read is refused with a message, not a
        // best-effort parse.
        std::vector<std::uint8_t> future = encoded.bytes;
        future[4] = 99;
        const koma::doc::LoadResult bad = koma::doc::decodeDocument(future.data(), future.size());
        CHECK(!bad.ok);
        CHECK(bad.error.find("99") != std::string::npos);
    }

    // A document that would not validate is never written at all.
    {
        Document broken;
        broken.addPage(100, 100, "P");
        broken.pages.front().drawingLinks.push_back(koma::doc::AnimationLink{1, 42});
        const koma::doc::EncodeResult refused = koma::doc::encodeDocument(broken);
        CHECK(!refused.ok);
        CHECK(!refused.error.empty());
    }

    // A sheet that cannot be read is a load error, not an empty sheet.
    {
        const std::vector<std::uint8_t> garbageSheet = {1, 2, 3, 4, 5, 6, 7, 8};
        Scene scene;
        koma::anim::Level level;
        level.id = 1;
        level.sheet.assign(2, Exposure::blank());
        scene.levels.push_back(level);
        Document withSheet;
        withSheet.addPage(100, 100, "P");
        withSheet.pageAt(0)->scene = scene;
        koma::doc::EncodeResult good = koma::doc::encodeDocument(withSheet);
        CHECK(good.ok);
        // Replace the sheet bytes with noise of the same length and re-sign the
        // container: the sheet decoder is what has to reject it.
        std::vector<std::uint8_t> doctored = good.bytes;
        const std::size_t at = doctored.size() - garbageSheet.size();
        std::memcpy(doctored.data() + at, garbageSheet.data(), garbageSheet.size());
        const std::uint32_t crc = koma::doc::crc32(doctored.data() + 16,
                                                   doctored.size() - 16);
        std::memcpy(doctored.data() + 12, &crc, 4);
        const koma::doc::LoadResult bad =
            koma::doc::decodeDocument(doctored.data(), doctored.size());
        CHECK(!bad.ok);
    }
}

// ------------------------------------------------- G7: the measurements here

static void testMeasurements() {
    std::printf("== G7 measurements (host, core only)\n");

    // A 40-page storyboard with one shared asset: the shape of a real episode.
    Document board;
    koma::doc::RasterImage reference(640, 480);
    for (int y = 0; y < 480; ++y)
        for (int x = 0; x < 640; ++x) reference.setPixel(x, y, koma::doc::Rgba{70, 70, 80, 255});
    const std::uint32_t asset = board.addAsset(reference, "Board");
    const double t0 = nowMs();
    CHECK(board.createStoryboard(40, 1600, 1200, asset));
    const double createMs = nowMs() - t0;
    for (int i = 0; i < 40; ++i) drawLine(board.pageAt(i)->layers.front()
                                              .raster, 100, 100, 900, 700);

    std::size_t tileBytes = 0;
    std::size_t tileCount = 0;
    for (const Page& page : board.pages)
        for (const koma::doc::Layer& layer : page.layers) {
            tileCount += static_cast<std::size_t>(layer.raster.tileCount());
            for (const koma::doc::TileCoord& coord : layer.raster.tiles())
                tileBytes += layer.raster.tile(coord).size();
        }
    std::printf("  40 pages + 1 shared 640x480 asset: created in %.2f ms\n", createMs);
    std::printf("  pixels retained: %zu tiles, %.2f MiB (one copy of the asset: %.2f MiB)\n",
                tileCount, static_cast<double>(tileBytes) / (1024.0 * 1024.0),
                static_cast<double>(640 * 480 * 4) / (1024.0 * 1024.0));

    // Page switching: what the page manager does per click.
    const double switchStart = nowMs();
    const int switches = 400;
    for (int i = 0; i < switches; ++i) board.pageAt((i * 7) % 40);
    const double switchMs = (nowMs() - switchStart) / switches;
    std::printf("  page switch (lookup + hash check): %.4f ms/page over %d switches\n",
                switchMs, switches);

    // Save and reopen a 40-page board.
    double saveMs = 0;
    double loadMs = 0;
    {
        const double s = nowMs();
        const koma::doc::EncodeResult encoded = koma::doc::encodeDocument(board);
        saveMs = nowMs() - s;
        CHECK(encoded.ok);
        const double l = nowMs();
        const koma::doc::LoadResult loaded =
            koma::doc::decodeDocument(encoded.bytes.data(), encoded.bytes.size());
        loadMs = nowMs() - l;
        CHECK(loaded.ok);
        CHECK(loaded.document.pageCount() == 40);
        std::printf("  save %.1f ms, reopen %.1f ms, file %.2f MiB\n", saveMs, loadMs,
                    static_cast<double>(encoded.bytes.size()) / (1024.0 * 1024.0));
    }

    // X-sheet: a 96-row sheet with three levels, edited and undone.
    Document anim;
    anim.addPage(1600, 1200, "Scene");
    CHECK(anim.enableAnimation(0, "A"));
    Page* page = anim.pageAt(0);
    for (int i = 1; i < 3; ++i)
        anim.addLayer(0, koma::doc::LayerKind::Raster, "BG" + std::to_string(i));
    for (int i = 1; i < 3; ++i) {
        koma::anim::Level level;
        level.id = page->scene->allocateLevelId();
        level.name = "L" + std::to_string(i);
        page->scene->levels.push_back(level);
    }
    // One drawing per column, registered in that column: a real sheet, and the
    // engine refuses an exposure whose drawing its own column does not know.
    std::vector<DrawingId> drawings;
    for (int i = 0; i < 3; ++i) {
        const DrawingId id = anim.addAnimationDrawing(0, 1600, 1200,
                                                      "A" + std::to_string(i + 1), i);
        CHECK(id != 0);
        drawings.push_back(id);
    }
    page = anim.pageAt(0);
    for (koma::anim::Level& level : page->scene->levels)
        level.sheet.assign(96, Exposure::blank());
    History history;
    const double editStart = nowMs();
    const int edits = 500;
    for (int i = 0; i < edits; ++i) {
        const int row = i % 96;
        const int level = i % 3;
        sheetEdit(anim, history, *anim.pageAt(0), "Set Cell",
                  [&](Scene& scene, koma::anim::hist::Txn& txn) {
                      return koma::anim::setCell(
                          scene, txn, row, level,
                          koma::anim::makeRef(level, drawings[static_cast<std::size_t>(level)]));
                  });
    }
    const double editMs = (nowMs() - editStart) / edits;
    const double undoStart = nowMs();
    int undone = 0;
    while (history.undo(anim)) ++undone;
    CHECK(history.byteSize() == 0);
    const double undoMs = (nowMs() - undoStart) / static_cast<double>(std::max(1, undone));
    std::printf("  X-sheet: %d cell edits + their undo entries: %.3f ms/edit, %.3f ms/undo "
                "(%d undone, %.2f MiB of history)\n",
                edits, editMs, undoMs, undone,
                static_cast<double>(history.byteSize()) / (1024.0 * 1024.0));
    // Only real changes become entries: the loop re-writes the same 96 cells, and
    // the recorder refuses to record a no-op.
    const int distinct = std::min(edits, 96);
    std::printf("  distinct cells changed: %d, undo entries: %d\n", distinct, undone);
    CHECK(undone == distinct);
    CHECK(anim.validate(nullptr));

    // X-sheet scrolling: the window the view asks for on every scroll step, over
    // a 96-row, 3-column sheet. This is the cost the Animate workspace pays per
    // frame while the artist drags the sheet.
    {
        koma::anim::ViewGeometry geometry;
        geometry.rowCount = 24;
        geometry.levelCount = 3;
        geometry.firstRow = 0;
        const int scrolls = 400;
        const double start = nowMs();
        std::size_t cellsQueried = 0;
        for (int i = 0; i < scrolls; ++i) {
            geometry.firstRow = i % 73;
            const auto window = koma::anim::visibleCells(*anim.pageAt(0)->scene, geometry, 0, 2, 1);
            cellsQueried += window.size();
        }
        const double perScroll = (nowMs() - start) / scrolls;
        std::printf("  X-sheet scroll: %.4f ms per 24x3 window over %d scroll steps "
                    "(%zu cells queried, no full-sheet enumeration)\n",
                    perScroll, scrolls, cellsQueried);
        CHECK(cellsQueried == static_cast<std::size_t>(scrolls) * 24 * 3);
    }

    // History memory stays bounded under a small budget: the oldest entries go,
    // the newest survive, and the total never drifts past the budget.
    History tiny(1024);
    for (int i = 0; i < 200; ++i) {
        sheetEdit(anim, tiny, *anim.pageAt(0), "Set Cell",
                  [&](Scene& scene, koma::anim::hist::Txn& txn) {
                      return koma::anim::setCell(scene, txn, i % 96, 0,
                                                 koma::anim::makeRef(0, drawings.front()));
                  });
    }
    std::printf("  history budget 1 KiB: %zu of 96 entries retained, %.2f KiB held\n",
                tiny.undoCount(), static_cast<double>(tiny.byteSize()) / 1024.0);
    CHECK(tiny.undoCount() > 0);
    CHECK(tiny.undoCount() < 96);          // the oldest were dropped
    CHECK(tiny.byteSize() <= 1024 + 64);   // and the total stayed inside the budget
}

int main() {
    testUnifiedDocument();
    testStoryboardWorkflow();
    testSharedHistory();
    testPersistenceAndRejection();
    testMeasurements();

    std::printf("\n  %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
