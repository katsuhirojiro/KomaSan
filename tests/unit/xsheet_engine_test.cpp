// Koma-San — X-sheet engine tests (Qt-free, no external framework).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Covers the required taxonomy in docs/architecture/16-verification.md §3:
// empty/single/long-hold/repeated-reference/overlap/insert-remove-inverse/
// reverse-swing/reframe/step/bounds/large-sheet/undo-fuzz/selection/playback.
// Fixtures are *derived* from OpenToonz semantics; parity is not claimed until
// gate G6 (human verification against a real OpenToonz build).
#include "clipboard.h"
#include "model.h"
#include "onion_skin.h"
#include "ops.h"
#include "playback.h"
#include "selection.h"
#include "serialise.h"
#include "sheet_engine.h"

#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

using namespace koma::anim;

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            ++g_failures;                                                    \
        }                                                                    \
    } while (false)

namespace {

struct Fixture {
    Scene scene;
    hist::Txn txn;

    explicit Fixture(int levels = 1) : txn(scene) {
        for (int i = 0; i < levels; ++i) {
            Level level;
            level.id = scene.allocateLevelId();
            level.name = "L" + std::to_string(i);
            scene.levels.push_back(std::move(level));
        }
    }

    //! Expose a fresh drawing at (level,row) and return its id.
    DrawingId draw(int level, int row) {
        createBlankDrawing(scene, txn, level, row);
        return scene.levelAt(level)->drawings.back().id;
    }

    void set(int level, int row, DrawingId id) {
        setCell(scene, txn, row, level,
                id == 0 ? Exposure::blank() : Exposure::ref(
                                                 static_cast<std::uint16_t>(level), id));
    }

    const Level& level(int index = 0) const { return *scene.levelAt(index); }
};

std::vector<std::vector<Exposure>> snapshotSheets(const Scene& scene) {
    std::vector<std::vector<Exposure>> out;
    for (const Level& level : scene.levels) out.push_back(level.sheet);
    return out;
}

std::vector<std::string> drawingSignature(const Scene& scene) {
    std::vector<std::string> out;
    for (const Level& level : scene.levels) {
        std::string row = level.name + ":";
        for (const Drawing& d : level.drawings)
            row += d.number.str() + ",";
        out.push_back(row);
    }
    return out;
}

int drawingCount(const Scene& scene) {
    int total = 0;
    for (const Level& level : scene.levels)
        total += static_cast<int>(level.drawings.size());
    return total;
}

// ---------------------------------------------------------------- basics

void testLayout() {
    static_assert(sizeof(Exposure) == 8, "Exposure must stay 8 bytes");
    static_assert(std::is_trivially_copyable_v<Exposure>);
    CHECK(LevelKind::Sound != LevelKind::Drawing);
}

void testEmpty() {
    Fixture f;
    CHECK(f.scene.rowCount() == 0);
    CHECK(visibleAt(f.scene, 0).empty());
    CHECK(isBlankFrame(f.scene, 0));

    // A default range is the single cell (0,0); an empty range is spelled with
    // to < from, which the constructor normalises — so build it explicitly.
    CHECK(CellRange::cell(0, 0).rowCount() == 1);
    const CellRange empty = CellRange::none();
    CHECK(empty.empty());
    const CellRange wide{{0, 0}, {5, 0}};
    CHECK(wide.clipped(0, 1).empty());
    const ChangeSet changes = reverse(f.scene, f.txn, empty);
    CHECK(changes.empty());
    CHECK(f.scene.rowCount() == 0);
}

void testSingleCell() {
    Fixture f;
    const DrawingId d = f.draw(0, 3);
    CHECK(f.level().rowCount() == 4);
    CHECK(f.level().cell(3).drawing == d);
    CHECK(f.level().cell(2).empty());
    CHECK(f.scene.rowCount() == 4);

    const auto visible = visibleAt(f.scene, 3);
    CHECK(visible.size() == 1);
    CHECK(visible[0].drawing == d);
    CHECK(isBlankFrame(f.scene, 2));
}

void testLongHold() {
    Fixture f;
    const DrawingId d = f.draw(0, 0);
    // Hold 1..11 on the same drawing.
    for (int row = 1; row <= 11; ++row) f.set(0, row, d);

    for (int row = 0; row <= 11; ++row) CHECK(f.level().cell(row).drawing == d);
    CHECK(f.level().drawings.size() == 1);

    // Two exposures of one drawing must never become two drawings.
    const auto signatures = drawingSignature(f.scene);
    CHECK(signatures.size() == 1);
    CHECK(signatures[0] == "L0:1,");
}

void testRepeatedReferences() {
    Fixture f;
    const DrawingId a = f.draw(0, 0);
    const DrawingId b = f.draw(0, 1);
    f.set(0, 2, a);  // reuse drawing 1 further down
    f.set(0, 3, b);
    CHECK(f.level().drawings.size() == 2);
    CHECK(f.level().cell(0).drawing == a);
    CHECK(f.level().cell(2).drawing == a);
    CHECK(distinctDrawings(f.scene, CellRange{{0, 0}, {3, 0}}, 0).size() == 2);
}

// ------------------------------------------------------------- patterns

void testReverse() {
    Fixture f;
    std::vector<DrawingId> ids;
    for (int row = 0; row < 6; ++row) ids.push_back(f.draw(0, row));

    // Fixture: A B C D E F -> F E D C B A  (docs 16, reverse_6)
    reverse(f.scene, f.txn, CellRange{{0, 0}, {5, 0}});
    for (int row = 0; row < 6; ++row)
        CHECK(f.level().cell(row).drawing == ids[static_cast<std::size_t>(5 - row)]);

    // Reversing twice is the identity.
    reverse(f.scene, f.txn, CellRange{{0, 0}, {5, 0}});
    for (int row = 0; row < 6; ++row)
        CHECK(f.level().cell(row).drawing == ids[static_cast<std::size_t>(row)]);
}

void testSwing() {
    Fixture f;
    std::vector<DrawingId> ids;
    for (int row = 0; row < 4; ++row) ids.push_back(f.draw(0, row));

    // A B C D -> A B C D C B A  (docs 16, swing_4)
    swing(f.scene, f.txn, CellRange{{0, 0}, {3, 0}});
    CHECK(f.level().rowCount() == 7);
    const int expected[7] = {0, 1, 2, 3, 2, 1, 0};
    for (int row = 0; row < 7; ++row)
        CHECK(f.level().cell(row).drawing == ids[static_cast<std::size_t>(expected[row])]);
}

void testStepAndEach() {
    {
        Fixture f;
        const DrawingId a = f.draw(0, 0);
        const DrawingId b = f.draw(0, 1);
        const DrawingId c = f.draw(0, 2);
        // step 3 -> each run repeated 3x (docs 16, step_3)
        step(f.scene, f.txn, CellRange{{0, 0}, {2, 0}}, 3);
        CHECK(f.level().rowCount() == 9);
        for (int row = 0; row < 3; ++row) CHECK(f.level().cell(row).drawing == a);
        for (int row = 3; row < 6; ++row) CHECK(f.level().cell(row).drawing == b);
        for (int row = 6; row < 9; ++row) CHECK(f.level().cell(row).drawing == c);
    }
    {
        Fixture f;
        std::vector<DrawingId> ids;
        for (int row = 0; row < 6; ++row) ids.push_back(f.draw(0, row));
        // each 2 -> keep rows 0,2,4 (docs 16, each_2)
        each(f.scene, f.txn, CellRange{{0, 0}, {5, 0}}, 2);
        CHECK(f.level().rowCount() == 3);
        CHECK(f.level().cell(0).drawing == ids[0]);
        CHECK(f.level().cell(1).drawing == ids[2]);
        CHECK(f.level().cell(2).drawing == ids[4]);
    }
}

void testRoll() {
    Fixture f;
    std::vector<DrawingId> ids;
    for (int row = 0; row < 4; ++row) ids.push_back(f.draw(0, row));
    // rollup: first row goes to the bottom.
    rollUp(f.scene, f.txn, CellRange{{0, 0}, {3, 0}});
    CHECK(f.level().cell(0).drawing == ids[1]);
    CHECK(f.level().cell(3).drawing == ids[0]);
    // rolldown restores.
    rollDown(f.scene, f.txn, CellRange{{0, 0}, {3, 0}});
    for (int row = 0; row < 4; ++row)
        CHECK(f.level().cell(row).drawing == ids[static_cast<std::size_t>(row)]);
}

void testReframe() {
    {
        Fixture f;
        const DrawingId a = f.draw(0, 0);
        for (int row = 1; row < 4; ++row) f.set(0, row, a);  // 4-frame hold
        // reframe at step 2 -> two rows (docs 16, reframe_hold_step2)
        reframe(f.scene, f.txn, CellRange{{0, 0}, {3, 0}}, 2);
        CHECK(f.level().rowCount() == 2);
        CHECK(f.level().cell(0).drawing == a);
        CHECK(f.level().cell(1).drawing == a);
    }
    {
        Fixture f;
        const DrawingId a = f.draw(0, 0);
        f.set(0, 1, 0);  // blank hole
        f.set(0, 2, a);
        reframe(f.scene, f.txn, CellRange{{0, 0}, {2, 0}}, 1, 1);
        // Distinct-run collapse happens *before* blanks are dropped, so the
        // order is [A, blank, A] -> [A, A]; each entry then gets one blank:
        // A, blank, A, blank (4 rows). Matches TXsheet::reframeCells.
        CHECK(f.level().rowCount() == 4);
        CHECK(!f.level().cell(0).empty());
        CHECK(f.level().cell(1).empty());
        CHECK(!f.level().cell(2).empty());
        CHECK(f.level().cell(3).empty());
    }
}

void testTimeStretch() {
    Fixture f;
    std::vector<DrawingId> ids;
    for (int row = 0; row < 3; ++row) ids.push_back(f.draw(0, row));
    // Stretch 3 rows to 6 (docs 16, timeStretch_grow). OpenToonz resamples with
    // round(i * old / new), which for 3 -> 6 gives 0,1,1,2,2,3(*). The last
    // index is clamped instead of reading past the source span (upstream reads
    // cells[3] of a 3-element array here — divergence recorded in docs 13).
    timeStretch(f.scene, f.txn, CellRange{{0, 0}, {2, 0}}, 6);
    CHECK(f.level().rowCount() == 6);
    CHECK(f.level().cell(0).drawing == ids[0]);
    CHECK(f.level().cell(1).drawing == ids[1]);
    CHECK(f.level().cell(2).drawing == ids[1]);
    CHECK(f.level().cell(3).drawing == ids[2]);
    CHECK(f.level().cell(4).drawing == ids[2]);
    CHECK(f.level().cell(5).drawing == ids[2]);
}

void testResetStep() {
    Fixture f;
    const DrawingId a = f.draw(0, 0);
    for (int row = 1; row < 3; ++row) f.set(0, row, a);
    const DrawingId b = f.draw(0, 3);
    f.set(0, 4, b);
    resetStep(f.scene, f.txn, CellRange{{0, 0}, {4, 0}});
    CHECK(f.level().rowCount() == 2);
    CHECK(f.level().cell(0).drawing == a);
    CHECK(f.level().cell(1).drawing == b);
}

void testAutoExpose() {
    Fixture f;
    // Drawings 1 and 3 exposed adjacently: numbers drive the holds, so drawing 1
    // must end up holding two rows and drawing 3 one row.
    const DrawingId a = f.draw(0, 0);  // number 1
    Drawing third;
    third.id = f.scene.allocateDrawingId();
    third.number.value = 3;
    f.scene.levelAt(0)->addDrawing(third);
    f.set(0, 1, third.id);
    autoExpose(f.scene, f.txn, CellRange{{0, 0}, {1, 0}});
    CHECK(f.level().rowCount() == 3);
    CHECK(f.level().cell(0).drawing == a);
    CHECK(f.level().cell(1).drawing == a);
    CHECK(f.level().cell(2).drawing == third.id);
}

// ------------------------------------------------------------- insert/remove

void testInsertRemoveInverse() {
    // Rows 0..4 cover every insertion point, including the end and one past it
    // (both clamp to rowCount, which is what TXsheet::insertCells does).
    for (int row = 0; row < 5; ++row) {
        Fixture f;
        for (int i = 0; i < 4; ++i) f.draw(0, i);
        const auto before = snapshotSheets(f.scene);
        insertFrames(f.scene, f.txn, row, 0, 3);
        CHECK(f.level().rowCount() == 7);
        removeFrames(f.scene, f.txn, row, 0, 3);
        CHECK(snapshotSheets(f.scene) == before);
    }
}

void testClearVersusRemove() {
    Fixture f;
    const DrawingId a = f.draw(0, 0);
    f.set(0, 1, a);
    f.set(0, 2, a);
    // Clear keeps the row count, remove shrinks it.
    clearFrames(f.scene, f.txn, 1, 0, 1);
    CHECK(f.level().rowCount() == 3);
    CHECK(f.level().cell(1).empty());
    removeFrames(f.scene, f.txn, 1, 0, 1);
    CHECK(f.level().rowCount() == 2);
    CHECK(f.level().cell(1).drawing == a);
}

void testExtendHold() {
    Fixture f;
    const DrawingId a = f.draw(0, 0);
    f.set(0, 1, a);
    extendHold(f.scene, f.txn, 0, 0, 1, 4);
    CHECK(f.level().rowCount() == 5);
    for (int row = 0; row <= 4; ++row) CHECK(f.level().cell(row).drawing == a);
    extendHold(f.scene, f.txn, 0, 0, 4, 1);
    CHECK(f.level().rowCount() == 2);
}

void testBounds() {
    Fixture f;
    f.draw(0, 0);
    const int rows = f.level().rowCount();

    // Out-of-range level and negative rows are rejected, never crash.
    CHECK(setCell(f.scene, f.txn, 0, 9, Exposure::blank()).empty());
    CHECK(insertFrames(f.scene, f.txn, 0, -1, 2).empty());
    CHECK(removeFrames(f.scene, f.txn, 100, 0, 1).empty());
    CHECK(f.level().rowCount() == rows);

    // Locked levels reject edits.
    f.scene.levelAt(0)->locked = true;
    CHECK(setCell(f.scene, f.txn, 0, 0, Exposure::blank()).empty());
    CHECK(f.level().rowCount() == rows);
}

void testLevels() {
    Fixture f(2);
    const DrawingId a = f.draw(0, 0);
    CHECK(f.scene.levelCount() == 2);
    moveLevel(f.scene, f.txn, 0, 1);
    CHECK(f.scene.levelAt(1)->drawings.size() == 1);
    CHECK(f.scene.levelAt(1)->findDrawing(a) != nullptr);
    moveLevel(f.scene, f.txn, 1, 0);
    CHECK(f.scene.levelAt(0)->findDrawing(a) != nullptr);

    Level extra;
    extra.id = f.scene.allocateLevelId();
    extra.name = "Extra";
    insertLevel(f.scene, f.txn, 1, extra);
    CHECK(f.scene.levelCount() == 3);
    removeLevel(f.scene, f.txn, 1);
    CHECK(f.scene.levelCount() == 2);
}

// ---------------------------------------------------------------- clipboard

void testClipboard() {
    Fixture f(2);
    const DrawingId a = f.draw(0, 0);
    f.set(0, 1, a);
    // Cross-level paste must keep ONE drawing per distinct source drawing.
    const CellClipboard clip = copy(f.scene, CellRange{{0, 0}, {1, 0}});
    CHECK(clip.rows == 2);
    CHECK(clip.levels == 1);
    paste(f.scene, f.txn, 1, 0, clip, PasteMode::Insert);
    CHECK(f.scene.levelAt(1)->drawings.size() == 1);
    CHECK(f.scene.levelAt(1)->rowCount() == 2);
    CHECK(f.scene.levelAt(1)->cell(0).drawing == f.scene.levelAt(1)->cell(1).drawing);

    // Insert paste shifts, overwrite paste does not.
    const int rows = f.level().rowCount();
    paste(f.scene, f.txn, 0, 0, clip, PasteMode::Insert);
    CHECK(f.level().rowCount() == rows + 2);
    const int after = f.level().rowCount();
    paste(f.scene, f.txn, 0, 0, clip, PasteMode::Overwrite);
    CHECK(f.level().rowCount() == after);
}

// ---------------------------------------------------------------- undo/redo

void testUndoRedo() {
    SheetEngine engine(1);
    engine.edit("draw", [&](Scene& scene, hist::Txn& txn) {
        createBlankDrawing(scene, txn, 0, 0);
        return ChangeSet{};
    });
    CHECK(drawingCount(engine.scene()) == 1);
    CHECK(engine.canUndo());

    // Undo restores the empty sheet; redo brings the drawing back.
    engine.undo();
    CHECK(engine.scene().levelAt(0)->rowCount() == 0);
    CHECK(engine.scene().levelAt(0)->drawings.empty());
    engine.redo();
    CHECK(drawingCount(engine.scene()) == 1);

    // A no-op edit must not create an undo entry.
    engine.edit("noop", [](Scene&, hist::Txn&) { return ChangeSet{}; });
    CHECK(engine.canRedo() == false);
}

void testUndoFuzz(std::uint32_t seed, int steps) {
    std::mt19937 rng(seed);
    SheetEngine engine(2);
    engine.edit("seed", [&](Scene& scene, hist::Txn& txn) {
        createBlankDrawing(scene, txn, 0, 0);
        return ChangeSet{};
    });
    engine.clearHistory();  // the seed is the baseline, not an undoable edit
    const auto initialSheets = snapshotSheets(engine.scene());
    const auto initialDrawings = drawingSignature(engine.scene());

    for (int iteration = 0; iteration < steps; ++iteration) {
        const int kind = static_cast<int>(rng() % 8);
        const int level = static_cast<int>(rng() % 2);
        const int rows = std::max(1, engine.scene().rowCount());
        const int row = static_cast<int>(rng() % static_cast<unsigned>(rows));
        switch (kind) {
            case 0:
                engine.insertFrames(level, row, static_cast<int>(rng() % 3) + 1);
                break;
            case 1:
                engine.removeFrames(level, row, static_cast<int>(rng() % 3));
                break;
            case 2:
                engine.edit("reverse", [&](Scene& scene, hist::Txn& txn) {
                    const int end = std::min(rows - 1, row + static_cast<int>(rng() % 4));
                    return reverse(scene, txn,
                                   CellRange{{row, level}, {end, level}});
                });
                break;
            case 3:
                engine.edit("swing", [&](Scene& scene, hist::Txn& txn) {
                    const int end = std::min(rows - 1, row + static_cast<int>(rng() % 3));
                    return swing(scene, txn,
                                 CellRange{{row, level}, {end, level}});
                });
                break;
            case 4:
                engine.edit("step", [&](Scene& scene, hist::Txn& txn) {
                    const int end = std::min(rows - 1, row + 2);
                    return step(scene, txn, CellRange{{row, level}, {end, level}},
                                static_cast<int>(rng() % 3) + 1);
                });
                break;
            case 5:
                engine.edit("each", [&](Scene& scene, hist::Txn& txn) {
                    const int end = std::min(rows - 1, row + 3);
                    return each(scene, txn, CellRange{{row, level}, {end, level}},
                                static_cast<int>(rng() % 2) + 2);
                });
                break;
            case 6:
                engine.edit("roll", [&](Scene& scene, hist::Txn& txn) {
                    const int end = std::min(rows - 1, row + 1);
                    const CellRange range{{row, level}, {end, level}};
                    return (rng() & 1) ? rollUp(scene, txn, range)
                                       : rollDown(scene, txn, range);
                });
                break;
            default:
                engine.edit("reframe", [&](Scene& scene, hist::Txn& txn) {
                    const int end = std::min(rows - 1, row + 2);
                    return reframe(scene, txn,
                                   CellRange{{row, level}, {end, level}},
                                   static_cast<int>(rng() % 2) + 1);
                });
                break;
        }
        // Invariant: every exposure points at a drawing that exists in its own
        // level (no dangling references, no cross-level leakage).
        for (const Level& lv : engine.scene().levels)
            for (const Exposure& cell : lv.sheet)
                if (!cell.empty()) CHECK(lv.findDrawing(cell.drawing) != nullptr);
    }

    const auto finalSheets = snapshotSheets(engine.scene());
    const auto finalDrawings = drawingSignature(engine.scene());

    // Undo everything: back to the initial sheet and drawing registry.
    int guard = 0;
    while (engine.canUndo() && guard++ < 100000) engine.undo();
    CHECK(snapshotSheets(engine.scene()) == initialSheets);
    CHECK(drawingSignature(engine.scene()) == initialDrawings);

    // Redo everything: back to the final state.
    guard = 0;
    while (engine.canRedo() && guard++ < 100000) engine.redo();
    CHECK(snapshotSheets(engine.scene()) == finalSheets);
    CHECK(drawingSignature(engine.scene()) == finalDrawings);
}

// ---------------------------------------------------------- view + playback

void testSelection() {
    SelectionState selection;
    selection.begin({4, 1});
    selection.extendTo({2, 3});
    const CellRange range = selection.range();
    CHECK(range.from.row == 2 && range.to.row == 4);
    CHECK(range.from.level == 1 && range.to.level == 3);

    selection.moveBy(-10, 0, 20, 4, false);
    CHECK(selection.active.row == 0);
    CHECK(selection.range().from == selection.range().to);

    selection.moveBy(0, 99, 20, 4, false);
    CHECK(selection.active.level == 3);
}

void testPlayback() {
    Fixture f;
    for (int row = 0; row < 8; ++row) f.draw(0, row);
    PlaybackState state;
    state.frame = 0;
    state.rangeStart = 2;
    state.rangeEnd = 5;
    state.step = 1;
    int frame = 5;
    frame = advanceFrame(f.scene, state, frame);
    CHECK(frame == 2);  // wraps inside the play range
    state.step = 2;
    CHECK(advanceFrame(f.scene, state, 2) == 4);
    CHECK(frameDurationMs(f.scene) > 24.0);

    OnionSkinSettings onion;
    onion.before = 2;
    onion.after = 2;
    const auto ghosts = onionFrames(f.scene, 4, onion);
    CHECK(!ghosts.empty());
    for (const OnionFrame& ghost : ghosts) CHECK(ghost.frame != 4);
}

// ------------------------------------------------------------ persistence

void testSerialisation() {
    Fixture f(2);
    const DrawingId a = f.draw(0, 0);
    f.set(0, 1, a);
    f.set(0, 2, a);
    f.scene.levelAt(1)->locked = true;
    f.scene.levelAt(1)->name = "locked level";

    const auto bytes = serialiseScene(f.scene);
    CHECK(bytes.size() > 8);
    const DeserialiseResult read = deserialiseScene(bytes);
    CHECK(read.ok());
    if (read.ok()) {
        CHECK(snapshotSheets(*read.scene) == snapshotSheets(f.scene));
        CHECK(drawingSignature(*read.scene) == drawingSignature(f.scene));
        CHECK(read.scene->levelAt(0)->findDrawing(a) != nullptr);
        CHECK(read.scene->levelAt(1)->locked);
        CHECK(read.scene->fps == f.scene.fps);
        // Re-serialising a loaded document is byte-identical (determinism).
        CHECK(serialiseScene(*read.scene) == bytes);
        CHECK(validate(*read.scene).ok);
    }

    // Truncated input is rejected, never half-loaded.
    for (std::size_t cut = 0; cut < bytes.size(); cut += 17) {
        const std::vector<std::uint8_t> truncated(bytes.begin(),
                                                  bytes.begin() + static_cast<std::ptrdiff_t>(cut));
        CHECK(!deserialiseScene(truncated).ok());
    }

    // Wrong magic and unknown version are rejected with an error message.
    std::vector<std::uint8_t> bad = bytes;
    bad[0] = 'X';
    CHECK(!deserialiseScene(bad).ok());
    std::vector<std::uint8_t> future = bytes;
    future[4] = 2;  // version 2
    const DeserialiseResult rejected = deserialiseScene(future);
    CHECK(!rejected.ok());
    CHECK(!rejected.error.message.empty());
}

void testRoundtripAfterEdits() {
    SheetEngine engine(2);
    engine.edit("seed", [&](Scene& scene, hist::Txn& txn) {
        createBlankDrawing(scene, txn, 0, 0);
        createBlankDrawing(scene, txn, 1, 0);
        return ChangeSet{};
    });
    // A realistic sequence of edits, then save/reopen.
    engine.insertFrames(0, 0, 3);
    engine.edit("hold", [&](Scene& scene, hist::Txn& txn) {
        const Level* lv = scene.levelAt(0);
        const DrawingId id = lv->drawings.front().id;
        const Exposure cell = Exposure::ref(0, id);
        for (int row = 0; row < 4; ++row) setCell(scene, txn, row, 0, cell);
        return ChangeSet{};
    });
    engine.edit("reverse", [&](Scene& scene, hist::Txn& txn) {
        return reverse(scene, txn, CellRange{{0, 0}, {4, 0}});
    });
    engine.edit("swing", [&](Scene& scene, hist::Txn& txn) {
        return swing(scene, txn, CellRange{{0, 0}, {4, 0}});
    });

    const auto before = snapshotSheets(engine.scene());
    const auto bytes = serialiseScene(engine.scene());
    const DeserialiseResult reopened = deserialiseScene(bytes);
    CHECK(reopened.ok());
    if (!reopened.ok()) return;
    CHECK(snapshotSheets(*reopened.scene) == before);
    CHECK(validate(*reopened.scene).ok);

    // A loaded document keeps working through the engine (identity preserved).
    SheetEngine restored;
    restored.reset(*reopened.scene);
    const Level* lv = restored.scene().levelAt(0);
    CHECK(lv->findDrawing(lv->cell(0).drawing) != nullptr);
    restored.edit("undo-after-load", [&](Scene& scene, hist::Txn& txn) {
        return insertFrames(scene, txn, 1, 0, 2);
    });
    CHECK(restored.canUndo());
    restored.undo();
    CHECK(snapshotSheets(restored.scene()) == before);
}

// ------------------------------------------------------------- large sheets

void testLargeSheet() {
    SheetEngine engine(96);
    engine.edit("seed", [&](Scene& scene, hist::Txn& txn) {
        for (int level = 0; level < 96; ++level)
            createBlankDrawing(scene, txn, level, 0);
        return ChangeSet{};
    });
    // 10 000 rows on one level: memory is 8 bytes/row.
    engine.edit("rows", [&](Scene& scene, hist::Txn& txn) {
        return insertFrames(scene, txn, 1, 0, 9999);
    });
    CHECK(engine.scene().levelAt(0)->rowCount() >= 10000);
    CHECK(engine.scene().rowCount() >= 10000);

    // Mid-sheet insert/remove stays cheap and exact.
    const auto before = snapshotSheets(engine.scene());
    engine.insertFrames(0, 1234, 250);
    engine.removeFrames(0, 1234, 250);
    CHECK(snapshotSheets(engine.scene()) == before);
}

}  // namespace

int main() {
    testLayout();
    testEmpty();
    testSingleCell();
    testLongHold();
    testRepeatedReferences();
    testReverse();
    testSwing();
    testStepAndEach();
    testRoll();
    testReframe();
    testTimeStretch();
    testResetStep();
    testAutoExpose();
    testInsertRemoveInverse();
    testClearVersusRemove();
    testExtendHold();
    testBounds();
    testLevels();
    testClipboard();
    testUndoRedo();
    testSelection();
    testPlayback();
    testSerialisation();
    testRoundtripAfterEdits();
    testLargeSheet();
    for (std::uint32_t seed = 1; seed <= 200; ++seed) testUndoFuzz(seed, 40);

    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
