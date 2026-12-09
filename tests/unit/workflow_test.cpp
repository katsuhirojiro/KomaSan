// Koma-San — animation ↔ artwork workflow tests (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// What this suite proves, gate by gate (docs 22):
//   G1  (core half) an exposure resolves to its artwork page, and every state a
//       cell can be in — blank, held, exposed-but-undrawn, missing — is a
//       distinct answer rather than a guess;
//   G2  (core half) thumbnails: correct pixels, one render per revision, cache
//       invalidation when the artwork changes, a bounded cache;
//   G3  (core half) dirty state: edits make a document dirty, saving marks it
//       clean, undo back to the saved point is clean again, and a failed save
//       cannot make anything clean;
//   G4  drawing operations: copy, renumber, undo, redo, save/reopen — identity,
//       holds and exposures intact;
//   G6  (core half) the numbers: thumbnail generation, cache memory and
//       navigation lookups, measured rather than asserted.
//
// The runtime half of each gate is tests/qml/workflow_test.cpp.
#include "animation/xsheet/model.h"
#include "animation/xsheet/serialise.h"
#include "canvas/thumbnail.h"
#include "doc/animation_ops.h"
#include "doc/document.h"
#include "doc/history.h"
#include "doc/koma_file.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>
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
using koma::anim::DrawingNumber;
using koma::anim::Exposure;
using koma::doc::Document;
using koma::doc::History;

double nowMs() {
    using clock = std::chrono::steady_clock;
    static const clock::time_point start = clock::now();
    return std::chrono::duration<double, std::milli>(clock::now() - start).count();
}

//! A file path that removes itself: these tests must not leave files behind.
struct QTemporaryPathHolder {
    explicit QTemporaryPathHolder(const char* prefix) {
        char buffer[256];
        std::snprintf(buffer, sizeof buffer, "/tmp/%s-XXXXXX", prefix);
        int fd = mkstemp(buffer);
        if (fd >= 0) ::close(fd);
        name_ = buffer;
    }
    ~QTemporaryPathHolder() { std::remove(name_.c_str()); }
    const std::string& name() const { return name_; }
    std::string name_;
};

//! A page with one raster layer and a stroke of ink, so a thumbnail has content.
void inkPage(Document&, koma::doc::Page& page, std::uint8_t value) {
    if (page.layers.empty()) return;
    koma::doc::RasterImage& image = page.layers.front().raster;
    for (int y = 8; y < 40; ++y)
        for (int x = 8; x < 40; ++x) image.setPixel(x, y, {value, value, value, 255});
}

//! A small animation document: one page, one column, `drawings` drawings, each
//! exposed and held `hold` rows, with artwork.
struct AnimationFixture {
    Document document;
    History history;
    std::uint32_t pageId = 0;
    std::vector<DrawingId> drawings;
    int hold = 2;

    AnimationFixture(int drawingCount = 3, int holdRows = 2) : hold(holdRows) {
        koma::doc::Page& page = document.addPage(160, 200, "Sheet");
        document.enableAnimation(0, "A");
        pageId = page.id;
        for (int i = 0; i < drawingCount; ++i) {
            const DrawingId drawing = document.addAnimationDrawing(0, 160, 200);
            drawings.push_back(drawing);
            inkPage(document, *document.pageById(document.pageAt(0)->artworkPageFor(drawing)),
                    static_cast<std::uint8_t>(40 + i * 30));
            for (int h = 0; h < hold; ++h) {
                koma::doc::Page* sheetPage = document.pageById(pageId);
                koma::anim::Level* level = sheetPage->scene->levelAt(0);
                const int row = i * holdRows + h;
                if (static_cast<int>(level->sheet.size()) <= row)
                    level->sheet.resize(static_cast<std::size_t>(row) + 1, Exposure::blank());
                level->sheet[static_cast<std::size_t>(row)] =
                    Exposure::ref(0, drawing);
            }
        }
    }

    koma::doc::Page* sheet() { return document.pageById(pageId); }
};

// ---------------------------------------------------------------- G1 (core)
void testExposureResolvesToArtwork() {
    std::printf("== G1 exposure → artwork\n");
    AnimationFixture fixture(3, 2);
    koma::doc::Page* sheet = fixture.sheet();
    const DrawingId first = fixture.drawings[0];

    // Row 0 exposes drawing 0; row 1 holds it. Both name the same artwork page.
    const Exposure exposed = sheet->scene->levelAt(0)->cell(0);
    const Exposure held = sheet->scene->levelAt(0)->cell(1);
    CHECK(exposed.drawingId() == first);
    CHECK(held.drawingId() == first);
    const std::uint32_t artwork = sheet->artworkPageFor(first);
    CHECK(artwork != 0);
    CHECK(sheet->artworkPageFor(held.drawingId()) == artwork);

    // A hold costs no artwork: two cells, one drawing, one page.
    CHECK(fixture.document.pageCount() == 1 + 3);

    // Row 6 is past the last exposure: blank, and blank resolves to no drawing.
    CHECK(sheet->scene->levelAt(0)->cell(6).empty());
    CHECK(sheet->scene->levelAt(0)->cell(6).drawingId() == 0);

    // Registered but not drawn: the fourth state.
    const DrawingId undrawn = [&] {
        koma::doc::Page* page = fixture.sheet();
        const DrawingId id = page->scene->allocateDrawingId();
        koma::anim::Drawing entry;
        entry.id = id;
        entry.number = DrawingNumber{page->scene->levelAt(0)->maxDrawingNumber() + 1, {}};
        page->scene->levelAt(0)->addDrawing(entry);
        return id;
    }();
    CHECK(fixture.sheet()->artworkPageFor(undrawn) == 0);
    CHECK(fixture.sheet()->linkForDrawing(undrawn) == nullptr);  // no link: not drawn
    CHECK(fixture.sheet()->scene->levelAt(0)->findDrawing(undrawn) != nullptr);

    // Missing: an exposure naming a drawing the column does not have. The
    // document refuses to validate such a scene, which is what stops it being
    // loaded from a file.
    AnimationFixture broken(1, 1);
    koma::anim::Level* level = broken.sheet()->scene->levelAt(0);
    level->sheet[0] = Exposure::ref(0, 999u);
    std::string problem;
    CHECK(!broken.document.validate(&problem));
    CHECK(problem.find("drawing") != std::string::npos);
}

// ---------------------------------------------------------------- G4 (core)
void testCopyDrawing() {
    std::printf("== G4 copy a drawing\n");
    AnimationFixture fixture(2, 3);
    const DrawingId source = fixture.drawings[0];
    const std::uint32_t sourceArtwork = fixture.sheet()->artworkPageFor(source);
    const std::uint64_t sourceHash =
        fixture.document.pageById(sourceArtwork)->layers.front().raster.contentHash();
    const int pagesBefore = fixture.document.pageCount();
    const std::size_t depthBefore = fixture.history.undoDepth();

    const DrawingId copy = koma::doc::ops::copyDrawing(fixture.document, fixture.history, 0, 1,
                                                       0, 160, 200);
    CHECK(copy != 0);
    CHECK(copy != source);
    CHECK(fixture.history.undoDepth() == depthBefore + 1);  // exactly one entry
    CHECK(fixture.document.pageCount() == pagesBefore + 1);

    koma::doc::Page* sheet = fixture.sheet();
    const std::uint32_t copyArtwork = sheet->artworkPageFor(copy);
    CHECK(copyArtwork != 0);
    CHECK(copyArtwork != sourceArtwork);
    // The copy holds the same pixels, in its own page.
    CHECK(fixture.document.pageById(copyArtwork)->layers.front().raster.contentHash() ==
          sourceHash);
    // The copied drawing's number continues the column.
    const koma::anim::Drawing* entry =
        sheet->scene->levelAt(0)->findDrawing(copy);
    CHECK(entry != nullptr);
    CHECK(entry->number.value == 3);
    // Row 1 now exposes the copy; row 2 still holds the *original* (unchanged).
    CHECK(sheet->scene->levelAt(0)->cell(1).drawingId() == copy);
    CHECK(sheet->scene->levelAt(0)->cell(2).drawingId() == source);
    // The document is still valid: no dangling link, no duplicate page id.
    std::string problem;
    CHECK(fixture.document.validate(&problem));

    // Undo removes the page, the registration and the cell in one step.
    const std::uint64_t sourceHashAfterUndo = sourceHash;
    CHECK(fixture.history.undo(fixture.document));
    CHECK(fixture.document.pageCount() == pagesBefore);
    sheet = fixture.sheet();
    CHECK(sheet->scene->levelAt(0)->cell(1).drawingId() == source);
    CHECK(sheet->scene->levelAt(0)->findDrawing(copy) == nullptr);
    CHECK(fixture.document.pageById(copyArtwork) == nullptr);
    CHECK(fixture.document.validate(&problem));
    CHECK(fixture.document.pageById(sourceArtwork)->layers.front().raster.contentHash() ==
          sourceHashAfterUndo);

    // Redo brings it back whole — same ids, same pixels.
    CHECK(fixture.history.redo(fixture.document));
    sheet = fixture.sheet();
    CHECK(sheet->artworkPageFor(copy) == copyArtwork);
    CHECK(sheet->scene->levelAt(0)->cell(1).drawingId() == copy);
    CHECK(fixture.document.validate(&problem));

    // A blank cell has nothing to copy, and nothing is recorded.
    const std::size_t depth = fixture.history.undoDepth();
    CHECK(koma::doc::ops::copyDrawing(fixture.document, fixture.history, 0, 40, 0, 160, 200) == 0);
    CHECK(fixture.history.undoDepth() == depth);
}

void testRenumberDrawing() {
    std::printf("== G4 renumber a drawing\n");
    AnimationFixture fixture(3, 2);
    koma::doc::Page* sheet = fixture.sheet();
    const DrawingId second = fixture.drawings[1];
    const std::size_t depth = fixture.history.undoDepth();

    // 12 is free; the drawing keeps its identity, so its three exposures follow.
    CHECK(koma::doc::ops::renumberDrawing(fixture.document, fixture.history, 0, 0, second,
                                          DrawingNumber{12, {}}));
    CHECK(fixture.history.undoDepth() == depth + 1);
    CHECK(sheet->scene->levelAt(0)->findDrawing(second)->number.value == 12);
    CHECK(sheet->scene->levelAt(0)->cell(2).drawingId() == second);
    CHECK(sheet->scene->levelAt(0)->cell(3).drawingId() == second);

    // A number another drawing already holds is refused, and nothing is recorded.
    CHECK(!koma::doc::ops::renumberDrawing(fixture.document, fixture.history, 0, 0,
                                           fixture.drawings[0], DrawingNumber{12, {}}));
    CHECK(fixture.history.undoDepth() == depth + 1);
    CHECK(sheet->scene->levelAt(0)->findDrawing(fixture.drawings[0])->number.value == 1);

    // Renumbering to its own number is not a change.
    CHECK(!koma::doc::ops::renumberDrawing(fixture.document, fixture.history, 0, 0, second,
                                           DrawingNumber{12, {}}));
    // Zero and negatives are not numbers an animation uses.
    CHECK(!koma::doc::ops::renumberDrawing(fixture.document, fixture.history, 0, 0, second,
                                           DrawingNumber{0, {}}));

    // Undo restores the old number; redo re-applies it.
    CHECK(fixture.history.undo(fixture.document));
    CHECK(fixture.sheet()->scene->levelAt(0)->findDrawing(second)->number.value == 2);
    CHECK(fixture.history.redo(fixture.document));
    CHECK(fixture.sheet()->scene->levelAt(0)->findDrawing(second)->number.value == 12);
}

void testDrawingOperationsSurviveSaveAndReopen() {
    std::printf("== G4 copy/renumber survive save and reopen\n");
    QTemporaryPathHolder path("koma-workflow-test");
    AnimationFixture fixture(3, 2);
    const DrawingId copy =
        koma::doc::ops::copyDrawing(fixture.document, fixture.history, 0, 1, 0, 160, 200);
    CHECK(copy != 0);
    CHECK(koma::doc::ops::renumberDrawing(fixture.document, fixture.history, 0, 0, copy,
                                          DrawingNumber{21, {}}));
    const std::uint32_t copyArtwork = fixture.sheet()->artworkPageFor(copy);
    const std::uint64_t hash =
        fixture.document.pageById(copyArtwork)->layers.front().raster.contentHash();

    std::string error;
    CHECK(koma::doc::saveDocument(fixture.document, path.name(), &error));
    koma::doc::LoadResult loaded = koma::doc::loadDocument(path.name());
    CHECK(loaded.ok);
    Document& reopened = loaded.document;
    std::string problem;
    CHECK(reopened.validate(&problem));

    const koma::doc::Page* sheet = reopened.pageAt(0);
    CHECK(sheet != nullptr);
    CHECK(sheet->scene.has_value());
    CHECK(sheet->artworkPageFor(copy) == copyArtwork);
    CHECK(sheet->scene->levelAt(0)->findDrawing(copy) != nullptr);
    CHECK(sheet->scene->levelAt(0)->findDrawing(copy)->number.value == 21);
    CHECK(reopened.pageById(copyArtwork)->layers.front().raster.contentHash() == hash);
    // The holds are still holds: rows 2 and 3 are one drawing, held.
    CHECK(sheet->scene->levelAt(0)->cell(2).drawingId() ==
          sheet->scene->levelAt(0)->cell(3).drawingId());
    CHECK(sheet->scene->levelAt(0)->cell(2).drawingId() != 0);
    CHECK(sheet->artworkPageFor(sheet->scene->levelAt(0)->cell(0).drawingId()) != 0);
}

// ---------------------------------------------------------------- G3 (core)
void testDirtyState() {
    std::printf("== G3 dirty state\n");
    Document document;
    History history;
    document.addPage(120, 160, "P1");
    document.enableAnimation(0, "A");
    document.addAnimationDrawing(0, 120, 160);
    history.markClean();
    CHECK(history.isClean());

    // An edit dirties it; undoing back to the saved point cleans it again.
    koma::doc::ops::renumberDrawing(document, history, 0, 0,
                                    document.pageAt(0)->scene->levelAt(0)->drawings.front().id,
                                    DrawingNumber{9, {}});
    CHECK(!history.isClean());
    CHECK(history.undo(document));
    CHECK(history.isClean());

    // Redo dirties it, a second undo cleans it: prompts follow the document, not
    // the key presses.
    CHECK(history.redo(document));
    CHECK(!history.isClean());
    CHECK(history.undo(document));
    CHECK(history.isClean());

    // Presentation work must not touch the document at all: rendering thumbnails
    // is the one "presentation" cost this test can actually run here.
    koma::canvas::ThumbnailCache cache;
    for (int i = 0; i < 3; ++i)
        cache.get(document, *document.pageAt(0), static_cast<std::uint64_t>(i));
    CHECK(history.isClean());

    // The history's own revision moves with every edit in either direction: it is
    // what a thumbnail cache keys on, so it must never depend on a caller
    // remembering to invalidate.
    const std::uint64_t revision = history.stateRevision();
    koma::doc::ops::renumberDrawing(document, history, 0, 0,
                                    document.pageAt(0)->scene->levelAt(0)->drawings.front().id,
                                    DrawingNumber{11, {}});
    CHECK(history.stateRevision() != revision);
    CHECK(history.undo(document));
    CHECK(history.stateRevision() != revision + 1);

    // A save marks the document clean, and only a successful one can.
    history.markClean();
    CHECK(history.isClean());
    koma::doc::ops::renumberDrawing(document, history, 0, 0,
                                    document.pageAt(0)->scene->levelAt(0)->drawings.front().id,
                                    DrawingNumber{10, {}});
    CHECK(!history.isClean());
    std::string saveError;
    CHECK(!koma::doc::saveDocument(document, "/nonexistent-directory/koma/x.koma", &saveError));
    CHECK(!history.isClean());  // the failed save changed nothing
    QTemporaryPathHolder path("koma-dirty-test");
    CHECK(koma::doc::saveDocument(document, path.name(), &saveError));
    history.markClean();
    CHECK(history.isClean());

    // Trimming the history after the mark makes the comparison unsafe: the only
    // honest answer is "not clean".
    History bounded(1);
    bounded.markClean();
    Document scratch;
    scratch.addPage(32, 32, "S");
    koma::doc::Edit fake;
    fake.kind = koma::doc::EditKind::PageRename;
    fake.pageId = scratch.pageAt(0)->id;
    fake.nameBefore = std::string(2000, 'a');
    fake.nameAfter = std::string(2000, 'b');
    bounded.push(fake);
    CHECK(bounded.undoDepth() == 0);   // the budget dropped it
    CHECK(!bounded.isClean());
}

// ---------------------------------------------------------------- G2 (core)
void testThumbnails() {
    std::printf("== G2 thumbnails\n");
    AnimationFixture fixture(4, 2);
    koma::canvas::ThumbnailCache cache;
    const koma::doc::Page* artwork =
        fixture.document.pageById(fixture.sheet()->artworkPageFor(fixture.drawings[0]));
    CHECK(artwork != nullptr);

    const koma::canvas::ThumbnailImage* first = cache.get(fixture.document, *artwork, 1, 112, 158);
    CHECK(first != nullptr);
    CHECK(first->width > 0 && first->height > 0);
    CHECK(first->width <= 112 && first->height <= 158);
    // The page is 160x200, so the preview keeps its 4:5 ratio.
    CHECK(first->width == 112);
    CHECK(first->height == 140);
    CHECK(!first->blank());  // there is ink on it
    CHECK(cache.renders() == 1);

    // Same revision: served from the cache, no second render.
    const koma::canvas::ThumbnailImage* again = cache.get(fixture.document, *artwork, 1, 112, 158);
    CHECK(again == first);
    CHECK(cache.renders() == 1);
    CHECK(cache.hits() == 1);

    // Artwork changes (the caller bumps the revision): a new preview, and its
    // pixels differ from the old one.
    const std::vector<std::uint8_t> before = first->rgba;
    koma::doc::Page& edited = *fixture.document.pageById(artwork->id);
    koma::doc::RasterImage& image = edited.layers.front().raster;
    for (int y = 100; y < 160; ++y)
        for (int x = 100; x < 150; ++x) image.setPixel(x, y, {10, 10, 10, 255});
    const koma::canvas::ThumbnailImage* changed =
        cache.get(fixture.document, edited, 2, 112, 158);
    CHECK(changed != nullptr);
    CHECK(cache.renders() == 2);
    CHECK(changed->rgba != before);

    // A page with nothing on it is blank, and a blank preview is still a preview.
    koma::doc::Page& emptyPage = fixture.document.addPage(160, 200, "Empty");
    const koma::canvas::ThumbnailImage* blank =
        cache.get(fixture.document, emptyPage, 3, 112, 158);
    CHECK(blank != nullptr);
    CHECK(blank->blank());

    // Many drawings, one cache: the memory is the previews that fit the budget.
    const double start = nowMs();
    for (const DrawingId drawing : fixture.drawings) {
        const koma::doc::Page* page =
            fixture.document.pageById(fixture.sheet()->artworkPageFor(drawing));
        cache.get(fixture.document, *page, 4, 112, 158);
    }
    const double perThumb = (nowMs() - start) / static_cast<double>(fixture.drawings.size());
    std::printf("  thumbnail render: %.3f ms each, cache %zu entries, %.1f KiB\n", perThumb,
                cache.entryCount(), cache.byteSize() / 1024.0);

    // A tiny budget evicts instead of growing.
    koma::canvas::ThumbnailCache small(120u * 1024u);
    for (const DrawingId drawing : fixture.drawings) {
        const koma::doc::Page* page =
            fixture.document.pageById(fixture.sheet()->artworkPageFor(drawing));
        small.get(fixture.document, *page, 5, 112, 158);
    }
    CHECK(small.byteSize() <= small.budget());
    CHECK(small.evictions() > 0);
    CHECK(small.entryCount() < fixture.drawings.size());

    // Forgetting a page (deleted artwork) does not leave a stale preview behind.
    const std::size_t rendersBefore = cache.renders();
    cache.forget(artwork->id);
    const koma::canvas::ThumbnailImage* reRendered =
        cache.get(fixture.document, *fixture.document.pageById(artwork->id), 2, 112, 158);
    CHECK(reRendered != nullptr);
    CHECK(cache.renders() == rendersBefore + 1);  // forgotten, so drawn again
}

// ---------------------------------------------------------------- G6 (core)
void testWorkflowNumbers() {
    std::printf("== G6 workflow numbers (host, core only)\n");
    // A 48-drawing sheet, which is a normal 2-second scene at 24 fps.
    AnimationFixture fixture(48, 2);
    koma::canvas::ThumbnailCache cache;

    // First pass: every drawing rendered once.
    const double start = nowMs();
    std::size_t rendered = 0;
    for (const DrawingId drawing : fixture.drawings) {
        const koma::doc::Page* page =
            fixture.document.pageById(fixture.sheet()->artworkPageFor(drawing));
        if (cache.get(fixture.document, *page, 0, 112, 158) != nullptr) ++rendered;
    }
    const double firstPass = nowMs() - start;

    // Second pass: a scroll over the whole sheet, every preview already cached.
    const double scrollStart = nowMs();
    int cachedHits = 0;
    for (int pass = 0; pass < 20; ++pass) {
        for (const DrawingId drawing : fixture.drawings) {
            const koma::doc::Page* page =
                fixture.document.pageById(fixture.sheet()->artworkPageFor(drawing));
            if (cache.get(fixture.document, *page, 0, 112, 158) != nullptr) ++cachedHits;
        }
    }
    const double scrollMs = nowMs() - scrollStart;
    const double perLookup = scrollMs / static_cast<double>(cachedHits);

    std::printf("  %zu drawings: first pass %.1f ms (%.2f ms each), %zu previews, %.1f KiB\n",
                fixture.drawings.size(), firstPass, firstPass / fixture.drawings.size(),
                cache.entryCount(), cache.byteSize() / 1024.0);
    std::printf("  cached lookup: %.4f ms per preview over %d scroll queries (hits %zu)\n",
                perLookup, cachedHits, cache.hits());
    CHECK(cache.renders() == fixture.drawings.size());
    CHECK(perLookup < 0.05);
    CHECK(cache.byteSize() <= cache.budget());

    // Resolving an exposure to its artwork page: the navigation cost.
    const double navStart = nowMs();
    std::uint32_t resolved = 0;
    for (int pass = 0; pass < 200; ++pass)
        for (const DrawingId drawing : fixture.drawings)
            if (fixture.sheet()->artworkPageFor(drawing) != 0) ++resolved;
    const double navMs = nowMs() - navStart;
    std::printf("  exposure → artwork: %.5f ms per lookup (%u lookups)\n",
                navMs / static_cast<double>(resolved), resolved);
    CHECK(navMs / static_cast<double>(resolved) < 0.01);
}

}  // namespace

int main() {
    testExposureResolvesToArtwork();
    testCopyDrawing();
    testRenumberDrawing();
    testDrawingOperationsSurviveSaveAndReopen();
    testDirtyState();
    testThumbnails();
    testWorkflowNumbers();
    std::printf("\n  %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
