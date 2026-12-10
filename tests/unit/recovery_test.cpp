// Koma-San — crash recovery and document integrity (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The claim under test is narrow enough to be checkable: after any committed edit
// the work on disk is enough to bring the artist back, and a snapshot that cannot
// be trusted is refused rather than half-adopted. "Process death" is simulated by
// throwing away every object that holds the document and rebuilding from the file,
// which is exactly what a restart does.
#include "animation/xsheet/history.h"
#include "doc/document.h"
#include "doc/koma_file.h"
#include "doc/recovery.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

using koma::doc::Document;
using koma::doc::RecoveryInfo;
using koma::doc::RecoveryStore;

namespace {

int g_checks = 0;
int g_failures = 0;

void check(bool ok, const char* what, int line) {
    ++g_checks;
    if (ok) return;
    ++g_failures;
    // stderr so the line survives an abnormal end (stdout is block-buffered).
    std::fprintf(stderr, "  FAIL %s:%d  %s\n", __FILE__, line, what);
    std::fflush(stderr);
}

#define CHECK(expr) check((expr), #expr, __LINE__)

std::string scratchDir(const std::string& name) {
    const auto base = std::filesystem::temp_directory_path() / ("koma-recovery-" + name);
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base, ec);
    return base.string();
}

//! An animation document with a drawn drawing, a hold, an artwork page and a
//! second (undrawn) drawing: the shape the first-stroke transaction produces.
Document animationDocument() {
    Document document;
    document.addPage(320, 240, "Scene");
    document.enableAnimation(0, "A");
    const auto drawing = document.addAnimationDrawing(0, 320, 240, "A1");
    document.addAnimationDrawing(0, 320, 240, "A2");
    auto* page = document.pageAt(0);
    auto& sheet = page->scene->levels.front().sheet;
    sheet.assign(6, koma::anim::Exposure::blank());
    sheet[0] = koma::anim::makeRef(0, drawing);
    sheet[1] = koma::anim::makeRef(0, drawing);  // a hold
    sheet[4] = koma::anim::makeRef(0, drawing);
    // Ink in the artwork page, so a restore that loses pixels is caught.
    const std::uint32_t artworkId = page->artworkPageFor(drawing);
    koma::doc::Page* artwork = document.pageById(artworkId);
    CHECK(artwork != nullptr);
    if (artwork != nullptr && !artwork->layers.empty()) {
        for (int y = 40; y < 120; ++y) {
            for (int x = 30; x < 200; ++x) {
                koma::doc::Rgba ink{20, 20, 20, 255};
                artwork->layers.front().raster.setPixel(x, y, ink);
            }
        }
    }
    CHECK(document.validate(nullptr));
    return document;
}

std::size_t fileSize(const std::string& path) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(path, ec);
    return ec ? 0u : static_cast<std::size_t>(size);
}

bool sameBytes(const Document& a, const Document& b) {
    const auto left = koma::doc::encodeDocument(a);
    const auto right = koma::doc::encodeDocument(b);
    return left.ok && right.ok && left.bytes == right.bytes;
}

// --------------------------------------------------------------- the journal

void testCaptureAndRestore(const std::string& dir) {
    std::printf("== capture and restore\n");
    const std::string target = dir + "/scene.koma";
    Document original = animationDocument();
    RecoveryStore store(target);

    std::string error;
    CHECK(store.capture(original, 1000, &error));
    CHECK(error.empty());
    CHECK(store.pending());

    const RecoveryInfo info = store.info();
    CHECK(info.exists);
    CHECK(info.headerValid);
    CHECK(info.payloadValid);
    CHECK(info.sequence == 1);
    CHECK(info.takenAtMs == 1000);
    CHECK(info.targetPath == target);
    CHECK(info.bytes == fileSize(store.path()));
    CHECK(info.error.empty());

    const auto restored = store.restore();
    CHECK(restored.ok);
    // Byte identity is the strongest statement available: the restored document is
    // the same document, not merely a similar one.
    CHECK(sameBytes(original, restored.document));
    CHECK(restored.document.pageCount() == original.pageCount());
    CHECK(restored.document.validate(nullptr));
    std::printf("  snapshot %zu bytes for a %d-page document\n", info.bytes,
                original.pageCount());
}

void testTruncationIsRefused(const std::string& dir) {
    std::printf("== truncated snapshot is refused\n");
    const std::string target = dir + "/trunc.koma";
    RecoveryStore store(target);
    const Document document = animationDocument();
    CHECK(store.capture(document, 2000, nullptr));

    // Cut the tail off: a torn write, or a file system that lost the last block.
    const std::string path = store.path();
    const std::size_t size = fileSize(path);
    std::fprintf(stderr, "  section: snapshot is %zu bytes\n", size);
    CHECK(size > 64);
    std::error_code resizeError;
    std::filesystem::resize_file(path, size - 7, resizeError);
    std::fprintf(stderr, "  section: truncated by 7 (%s), now %zu bytes\n",
                 resizeError ? resizeError.message().c_str() : "ok", fileSize(path));
    CHECK(!resizeError);

    const auto restored = store.restore();
    std::fprintf(stderr, "  section: restore returned ok=%d error=%s\n", int(restored.ok),
                 restored.error.c_str());
    CHECK(!restored.ok);
    CHECK(!restored.error.empty());
    const RecoveryInfo info = store.info();
    CHECK(info.exists);
    CHECK(!info.headerValid || !info.payloadValid);
    CHECK(fileSize(path) == size - 7);  // evidence is never deleted by a failed read
    std::printf("  refused: %s\n", restored.error.c_str());
}

void testCorruptionIsRefused(const std::string& dir) {
    std::printf("== corrupt payload is refused\n");
    const std::string target = dir + "/corrupt.koma";
    RecoveryStore store(target);
    const Document document = animationDocument();
    CHECK(store.capture(document, 3000, nullptr));

    // Flip one byte inside the embedded document, past the header and body head.
    const std::string path = store.path();
    std::FILE* file = std::fopen(path.c_str(), "r+b");
    CHECK(file != nullptr);
    if (file != nullptr) {
        const long offset = static_cast<long>(fileSize(path)) - 40;
        CHECK(std::fseek(file, offset, SEEK_SET) == 0);
        int byte = 0;
        CHECK(std::fread(&byte, 1, 1, file) == 1);
        byte ^= 0x5A;
        CHECK(std::fseek(file, offset, SEEK_SET) == 0);
        CHECK(std::fwrite(&byte, 1, 1, file) == 1);
        std::fclose(file);
    }
    const auto restored = store.restore();
    CHECK(!restored.ok);
    CHECK(!restored.error.empty());
    CHECK(store.pending());
    std::printf("  refused: %s\n", restored.error.c_str());
}

void testBadHeaderIsRefused(const std::string& dir) {
    std::printf("== a file that is not a snapshot is refused\n");
    const std::string target = dir + "/wrong.koma";
    RecoveryStore store(target);
    std::FILE* file = std::fopen(store.path().c_str(), "wb");
    CHECK(file != nullptr);
    if (file != nullptr) {
        const char junk[] = "not a recovery snapshot at all";
        CHECK(std::fwrite(junk, 1, sizeof(junk) - 1, file) == sizeof(junk) - 1);
        std::fclose(file);
    }
    const auto restored = store.restore();
    CHECK(!restored.ok);
    CHECK(restored.error.find("not a recovery snapshot") != std::string::npos);
    const RecoveryInfo info = store.info();
    CHECK(info.exists);
    CHECK(!info.headerValid);
}

void testDiscard(const std::string& dir) {
    std::printf("== discard\n");
    const std::string target = dir + "/discard.koma";
    RecoveryStore store(target);
    const Document document = animationDocument();
    CHECK(store.capture(document, 4000, nullptr));
    CHECK(std::filesystem::exists(store.path()));
    store.discard();
    CHECK(!store.pending());
    CHECK(!std::filesystem::exists(store.path()));
    CHECK(!store.info().exists);
    // And it can capture again afterwards. The sequence keeps counting: it is a
    // journal identity, not a per-session count, and a monotonic number is what
    // makes two snapshots distinguishable.
    CHECK(store.capture(document, 5000, nullptr));
    CHECK(store.info().sequence == 2);
    CHECK(store.info().takenAtMs == 5000);
}

void testThrottle(const std::string& dir) {
    std::printf("== throttled capture\n");
    const std::string target = dir + "/throttle.koma";
    RecoveryStore store(target);
    const Document document = animationDocument();
    std::string error;
    CHECK(store.capture(document, 10000, &error));
    CHECK(store.info().sequence == 1);

    // Inside the interval: nothing is written, so an artist drawing continuously
    // does not pay for a full document write per stroke.
    CHECK(!store.captureIfDue(document, 11000, 4000, false, &error));
    CHECK(store.info().sequence == 1);
    CHECK(store.info().takenAtMs == 10000);
    // Past it: written.
    CHECK(store.captureIfDue(document, 15000, 4000, false, &error));
    CHECK(store.info().sequence == 2);
    CHECK(store.info().takenAtMs == 15000);
    // Forced: written even inside the interval (a structural edit must survive).
    CHECK(store.captureIfDue(document, 15001, 4000, true, &error));
    CHECK(store.info().sequence == 3);
}

void testInvalidDocumentNeverOverwritesGoodWork(const std::string& dir) {
    std::printf("== an invalid document never flattens a good snapshot\n");
    const std::string target = dir + "/guard.koma";
    RecoveryStore store(target);
    Document good = animationDocument();
    CHECK(store.capture(good, 6000, nullptr));
    const std::size_t goodSize = fileSize(store.path());

    // A document that does not validate: it links a drawing to a page that does
    // not exist. Saving it would be wrong; capturing it would be worse, because it
    // would replace the last good copy.
    Document broken = good;
    broken.pageAt(0)->drawingLinks.push_back(
        koma::doc::AnimationLink{123456, 0u});
    CHECK(!broken.validate(nullptr));
    std::string error;
    const bool captured = store.capture(broken, 7000, &error);
    CHECK(!captured);
    CHECK(!error.empty());
    CHECK(fileSize(store.path()) == goodSize);
    const auto restored = store.restore();
    CHECK(restored.ok);
    CHECK(sameBytes(good, restored.document));
    std::printf("  refused: %s (snapshot intact at %zu bytes)\n", error.c_str(), goodSize);
}

void testEmptyTargetIsRefused() {
    std::printf("== no target, no file\n");
    RecoveryStore store;
    const Document document = animationDocument();
    std::string error;
    CHECK(!store.capture(document, 8000, &error));
    CHECK(!error.empty());
    CHECK(store.path().empty());
    CHECK(!store.info().exists);
    CHECK(!store.pending());
}

void testScanAndLeftovers(const std::string& dir) {
    std::printf("== start-up scan\n");
    // A directory of its own: the other cases leave their snapshots behind, and a
    // scan is about what one directory holds.
    const std::string scanDir = dir + "/scan";
    std::error_code scanError;
    std::filesystem::create_directories(scanDir, scanError);
    CHECK(!scanError);
    // A leftover from an interrupted write must never be offered as a snapshot.
    RecoveryStore stale(scanDir + "/stale.koma");
    std::FILE* file = std::fopen((stale.path() + ".tmp").c_str(), "wb");
    CHECK(file != nullptr);
    if (file != nullptr) {
        const char junk[] = "KMRC half a header";
        std::fwrite(junk, 1, sizeof(junk) - 1, file);
        std::fclose(file);
    }

    RecoveryStore older(scanDir + "/older.koma");
    RecoveryStore newer(scanDir + "/newer.koma");
    const Document document = animationDocument();
    CHECK(older.capture(document, 9000, nullptr));
    CHECK(newer.capture(document, 9500, nullptr));

    const auto found = RecoveryStore::scan(scanDir);
    CHECK(found.size() == 2);
    if (found.size() == 2) {
        CHECK(found[0].takenAtMs == 9500);
        CHECK(found[1].takenAtMs == 9000);
        CHECK(found[0].payloadValid);
        CHECK(found[0].targetPath == scanDir + "/newer.koma");
    }
}

// ------------------------------------------------- process death, end to end

void testProcessDeathRecovery(const std::string& dir) {
    std::printf("== process death and back\n");
    const std::string target = dir + "/death.koma";
    {
        // First life: the first-stroke transaction has committed, then the
        // process dies without a save.
        RecoveryStore store(target);
        Document document = animationDocument();
        CHECK(store.capture(document, 20000, nullptr));
    }  // every object holding the document is gone

    // Second life: nothing but the directory. The scan finds the snapshot, the
    // restore brings the work back, and the document is whole.
    const auto found = RecoveryStore::scan(dir + "/");
    CHECK(!found.empty());
    const RecoveryInfo* death = nullptr;
    for (const auto& info : found) {
        if (info.targetPath == target) death = &info;
    }
    CHECK(death != nullptr);
    if (death == nullptr) return;
    CHECK(death->payloadValid);

    RecoveryStore store(death->targetPath);
    const auto restored = store.restore();
    CHECK(restored.ok);
    const Document& document = restored.document;
    CHECK(document.validate(nullptr));
    // The sheet page and one artwork page per drawing (two drawings).
    CHECK(document.pageCount() == 3);
    auto* sheetPage = document.pageAt(0);
    CHECK(sheetPage != nullptr && sheetPage->scene.has_value());
    if (sheetPage != nullptr && sheetPage->scene.has_value()) {
        const auto& sheet = sheetPage->scene->levels.front().sheet;
        CHECK(sheet.size() == 6);
        // The drawing, the hold, and the blank frame between them survived as the
        // artist left them - identity included (a hold is the same drawing).
        CHECK(sheet[0].drawingId() != 0);
        CHECK(sheet[0].drawingId() == sheet[1].drawingId());
        CHECK(sheet[2].drawingId() == 0);
        CHECK(sheet[4].drawingId() == sheet[0].drawingId());
        // And the artwork page really is the drawing's page, with ink on it.
        const std::uint32_t artworkId = sheetPage->artworkPageFor(sheet[0].drawingId());
        CHECK(artworkId != 0);
        auto* artwork = document.pageById(artworkId);
        CHECK(artwork != nullptr);
        if (artwork != nullptr && !artwork->layers.empty()) {
            int inked = 0;
            for (int y = 0; y < artwork->height; ++y)
                for (int x = 0; x < artwork->width; ++x)
                    if (artwork->layers.front().raster.pixel(x, y).a > 0) ++inked;
            CHECK(inked > 5000);
            std::printf("  recovered %d inked pixels, %d pages\n", inked, document.pageCount());
        }
    }

    // Recovered work can be saved, and the saved file decodes back to the same
    // document: recovery does not leave a document that cannot be stored.
    const std::string savePath = dir + "/death-saved.koma";
    std::string error;
    CHECK(koma::doc::saveDocument(document, savePath, &error));
    const auto reloaded = koma::doc::loadDocument(savePath);
    CHECK(reloaded.ok);
    CHECK(sameBytes(document, reloaded.document));
    // Saving is what makes the snapshot unnecessary.
    store.discard();
    CHECK(!store.pending());
}


// -------------------------------------------- the rest of the mandated matrix

void testPageAndExposureEditsSurviveDeath(const std::string& dir) {
    std::printf("== a page operation and an exposure edit survive\n");
    const std::string target = dir + "/page-op.koma";
    RecoveryStore store(target);
    Document document = animationDocument();

    // A page operation: duplicate the sheet page, name it, and put a stroke on it.
    const int pagesBefore = document.pageCount();
    koma::doc::Page& copy = document.duplicatePage(0);  // returns the new page
    CHECK(copy.id != 0);
    CHECK(document.pageCount() == pagesBefore + 1);
    document.pageAt(1)->name = "Scene copy";

    // An exposure edit: hold the drawing down over rows 2 and 3 (which were blank).
    auto& sheet = document.pageAt(0)->scene->levels.front().sheet;
    const auto drawing = sheet[0].drawingId();
    CHECK(drawing != 0);
    koma::anim::hist::Txn txn(*document.pageAt(0)->scene);
    sheet[2] = koma::anim::makeRef(0, drawing);
    sheet[3] = koma::anim::makeRef(0, drawing);
    CHECK(document.validate(nullptr));

    CHECK(store.capture(document, 40000, nullptr));
    const auto restored = store.restore();
    CHECK(restored.ok);
    CHECK(sameBytes(document, restored.document));
    CHECK(restored.document.pageCount() == pagesBefore + 1);
    CHECK(restored.document.pageAt(1)->name == "Scene copy");
    const auto& back = restored.document.pageAt(0)->scene->levels.front().sheet;
    CHECK(back[2].drawingId() == drawing);
    CHECK(back[3].drawingId() == drawing);
}

void testFailedSaveKeepsTheSnapshot(const std::string& dir) {
    std::printf("== a failed save leaves the snapshot alone\n");
    const std::string target = dir + "/save-fail.koma";
    RecoveryStore store(target);
    const Document document = animationDocument();
    CHECK(store.capture(document, 41000, nullptr));
    const std::size_t sizeBefore = fileSize(store.path());

    // Saving to a path that cannot be written (a directory, not a file).
    std::string error;
    const bool saved = koma::doc::saveDocument(document, dir + "/not-a-file", &error);
    (void)saved;
    std::filesystem::create_directories(dir + "/dir-target.koma");
    const bool savedIntoDirectory =
        koma::doc::saveDocument(document, dir + "/dir-target.koma", &error);
    CHECK(!savedIntoDirectory);
    CHECK(!error.empty());
    // Nothing in the recovery path reacts to a failed save: discarding is the caller's
    // decision and only a *successful* save makes it.
    CHECK(store.pending());
    CHECK(fileSize(store.path()) == sizeBefore);
    const auto restored = store.restore();
    CHECK(restored.ok);
    CHECK(sameBytes(document, restored.document));
}

void testRepeatedRecoveryAndOlderSnapshot(const std::string& dir) {
    std::printf("== repeated recovery, and an older snapshot still restores\n");
    const std::string target = dir + "/repeat.koma";
    RecoveryStore store(target);
    Document first = animationDocument();
    CHECK(store.capture(first, 42000, nullptr));

    // Recovering does not consume the file: a second attempt reads the same bytes,
    // which is what makes a crash *during* recovery survivable.
    const auto once = store.restore();
    const auto twice = store.restore();
    CHECK(once.ok && twice.ok);
    CHECK(sameBytes(once.document, twice.document));

    // Then the session moves on (one more page) and captures again: the journal now
    // holds the newer state, and the older one is gone - the mandated "older valid
    // snapshot" case is the *scan* one below, where two targets coexist.
    first.addPage(320, 240, "Later");
    CHECK(store.capture(first, 43000, nullptr));
    CHECK(store.info().sequence == 2);
    const auto newest = store.restore();
    CHECK(newest.ok);
    CHECK(newest.document.pageCount() == first.pageCount());

    // Two snapshots in one directory: the newer is offered first, and *both* decode,
    // so a rollback to the older one is possible rather than a hope.
    const std::string olderDir = dir + "/older";
    std::error_code ec;
    std::filesystem::create_directories(olderDir, ec);
    RecoveryStore older(olderDir + "/a.koma");
    RecoveryStore newer(olderDir + "/b.koma");
    const Document small = animationDocument();
    Document grown = small;
    grown.addPage(320, 240, "Added");
    CHECK(older.capture(small, 44000, nullptr));
    CHECK(newer.capture(grown, 45000, nullptr));
    const auto found = RecoveryStore::scan(olderDir);
    CHECK(found.size() == 2);
    if (found.size() == 2) {
        CHECK(found[0].takenAtMs == 45000);
        CHECK(found[0].payloadValid && found[1].payloadValid);
        RecoveryStore restoreOlder(found[1].targetPath);
        const auto fromOlder = restoreOlder.restore();
        CHECK(fromOlder.ok);
        CHECK(fromOlder.document.pageCount() == small.pageCount());
    }

    // Discarding twice is not an error, and leaves nothing behind.
    store.discard();
    store.discard();
    CHECK(!store.pending());
    CHECK(!store.restore().ok);
}

void testCaptureCost(const std::string& dir) {
    std::printf("== cost of a snapshot\n");
    RecoveryStore store(dir + "/cost.koma");
    Document document = animationDocument();
    for (int i = 0; i < 40; ++i) document.addAnimationDrawing(0, 320, 240, "A" + std::to_string(i));
    std::vector<double> times;
    std::string error;
    for (int i = 0; i < 10; ++i) {
        const auto begin = std::chrono::steady_clock::now();
        CHECK(store.capture(document, 30000 + i, &error));
        times.push_back(std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - begin)
                            .count());
    }
    std::sort(times.begin(), times.end());
    std::printf("  %d captures: p50 %.2f ms, p95 %.2f ms, %zu bytes\n", int(times.size()),
                times[times.size() / 2], times[times.size() * 95 / 100],
                fileSize(store.path()));
    CHECK(times[times.size() / 2] < 50.0);  // a snapshot must not stall a stroke
}

}  // namespace

int main() {
    const std::string root = scratchDir("suite");
    // The breadcrumbs go to stderr, which is unbuffered: if a case crashes, the
    // last line printed is the case that crashed.
    const auto run = [&root](const char* name, void (*fn)(const std::string&)) {
        std::fprintf(stderr, "recovery: running %s\n", name);
        std::fflush(stderr);
        fn(root);
        std::fflush(stdout);
    };
    run("capture and restore", testCaptureAndRestore);
    run("truncation", testTruncationIsRefused);
    run("corruption", testCorruptionIsRefused);
    run("bad header", testBadHeaderIsRefused);
    run("discard", testDiscard);
    run("throttle", testThrottle);
    run("invalid document guard", testInvalidDocumentNeverOverwritesGoodWork);
    run("scan", testScanAndLeftovers);
    run("process death", testProcessDeathRecovery);
    run("page and exposure edits", testPageAndExposureEditsSurviveDeath);
    run("failed save", testFailedSaveKeepsTheSnapshot);
    run("repeated recovery", testRepeatedRecoveryAndOlderSnapshot);
    run("capture cost", testCaptureCost);
    std::fprintf(stderr, "recovery: running empty target\n");
    testEmptyTargetIsRefused();

    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::printf("\n%5d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
