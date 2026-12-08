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
#include "view.h"
#include "sheet_engine.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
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


// ----------------------------------------------------- drag-move + view model

void testMoveCellsSameLevel() {
    {
        Fixture f;
        std::vector<DrawingId> ids;
        for (int row = 0; row < 5; ++row) ids.push_back(f.draw(0, row));

        // Lift rows 0-1 and insert at row 4: A B C D E -> C D A B E.
        moveCells(f.scene, f.txn, 0, 0, 2, 0, 4, true);
        CHECK(f.level().rowCount() == 5);
        CHECK(f.level().cell(0).drawing == ids[2]);
        CHECK(f.level().cell(2).drawing == ids[0]);
        CHECK(f.level().cell(3).drawing == ids[1]);
        CHECK(f.level().cell(4).drawing == ids[4]);
    }
    {
        // Overwrite drag keeps the length and leaves holes at the source.
        Fixture f;
        std::vector<DrawingId> ids;
        for (int row = 0; row < 5; ++row) ids.push_back(f.draw(0, row));
        moveCells(f.scene, f.txn, 0, 0, 2, 0, 3, false);
        CHECK(f.level().rowCount() == 5);
        CHECK(f.level().cell(0).empty());
        CHECK(f.level().cell(1).empty());
        CHECK(f.level().cell(2).drawing == ids[2]);
        CHECK(f.level().cell(3).drawing == ids[0]);
        CHECK(f.level().cell(4).drawing == ids[1]);
    }
    {
        // A drag of blank cells is not an edit and records no undo.
        Fixture f;
        f.draw(0, 3);
        const auto before = snapshotSheets(f.scene);
        CHECK(moveCells(f.scene, f.txn, 0, 0, 2, 0, 2, true).empty());
        CHECK(snapshotSheets(f.scene) == before);
    }
    {
        // Locked columns reject the drag.
        Fixture f;
        f.draw(0, 0);
        f.scene.levelAt(0)->locked = true;
        CHECK(moveCells(f.scene, f.txn, 0, 0, 1, 0, 1, true).empty());
    }
}

void testMoveCellsCrossLevel() {
    SheetEngine engine(2);
    engine.edit("seed", [&](Scene& scene, hist::Txn& txn) {
        createBlankDrawing(scene, txn, 0, 0);
        createBlankDrawing(scene, txn, 0, 1);
        return ChangeSet{};
    });
    engine.edit("hold", [&](Scene& scene, hist::Txn& txn) {
        const DrawingId a = scene.levelAt(0)->drawings.front().id;
        const Exposure cell = Exposure::ref(0, a);
        for (int row = 2; row < 4; ++row) setCell(scene, txn, row, 0, cell);
        return ChangeSet{};
    });
    const auto before = snapshotSheets(engine.scene());

    engine.edit("drag", [&](Scene& scene, hist::Txn& txn) {
        return moveCells(scene, txn, 0, 0, 4, 1, 0, false);
    });
    const Level* target = engine.scene().levelAt(1);
    // One drawing for the distinct source drawing, one for the other.
    CHECK(target->drawings.size() == 2);
    CHECK(target->rowCount() == 4);
    CHECK(!target->cell(0).empty());
    CHECK(target->cell(0).drawing == target->cell(3).drawing);
    // Source is cleared in place, not removed.
    CHECK(engine.scene().levelAt(0)->rowCount() == 4);
    for (int row = 0; row < 4; ++row) CHECK(engine.scene().levelAt(0)->cell(row).empty());
    CHECK(validate(engine.scene()).ok);

    // Undo restores both sides and removes the copies.
    engine.undo();
    CHECK(snapshotSheets(engine.scene()) == before);
    CHECK(engine.scene().levelAt(1)->drawings.empty());
}

void testViewWindow() {
    Fixture f;
    // Row 0: drawing 1. Rows 1..3: hold of drawing 1. Row 4: drawing 2a.
    const DrawingId a = f.draw(0, 0);
    for (int row = 1; row < 4; ++row) f.set(0, row, a);
    Drawing lettered;
    lettered.id = f.scene.allocateDrawingId();
    lettered.number.value = 2;
    lettered.number.suffix = "a";
    f.scene.levelAt(0)->addDrawing(lettered);
    f.set(0, 4, lettered.id);

    ViewGeometry geometry;
    geometry.headerWidth = 56;
    geometry.levelWidth = 80;
    geometry.rowHeight = 20;
    geometry.rowCount = 5;
    geometry.levelCount = 1;

    const CellView first = cellView(f.scene, 0, 0, 2);
    CHECK(first.visual == CellVisual::Drawing);
    CHECK(first.runStart == 0);
    CHECK(first.runLength == 4);
    CHECK(first.number == "1");
    CHECK(!first.onPlayhead);

    const CellView hold = cellView(f.scene, 2, 0, 2);
    CHECK(hold.visual == CellVisual::Hold);
    CHECK(hold.runStart == 0);
    CHECK(hold.number == "1");
    CHECK(hold.onPlayhead);

    const CellView suffixed = cellView(f.scene, 4, 0, 2);
    CHECK(suffixed.number == "2a");
    CHECK(suffixed.visual == CellVisual::Drawing);

    // Missing drawings are reported, never silently drawn as blanks.
    Exposure orphan = Exposure::ref(0, 9999);
    f.scene.levelAt(0)->sheet[4] = orphan;
    CHECK(cellView(f.scene, 4, 0, 2).visual == CellVisual::Missing);

    // Window queries never exceed the requested window.
    const auto window = visibleCells(f.scene, geometry, 2, 2, 1);
    CHECK(window.size() == 5);

    const auto rows = visibleRows(f.scene, geometry, 2, 2, 1);
    CHECK(rows.size() == 5);
    CHECK(rows[2].onPlayhead);
    CHECK(rows[2].onionDistance == 0);
    CHECK(rows[1].onionDistance == -1);
    CHECK(rows[3].onionDistance == 1);   // within `after`
    CHECK(rows[4].onionDistance == 0);   // beyond it
    CHECK(rows[0].displayedNumber == 1);

    // Hit testing clips to the sheet, not just the geometry.
    int row = -1;
    int level = -1;
    CHECK(!hitTest(f.scene, geometry, 10, 30, row, level));       // header
    CHECK(hitTest(f.scene, geometry, 100, 30, row, level));
    CHECK(row == 1 && level == 0);
    CHECK(!hitTest(f.scene, geometry, 100, 200, row, level));     // past the end
    CHECK(!hitTest(f.scene, geometry, 500, 30, row, level));      // past the level

    const Rect rect = cellRect(geometry, 2, 0);
    CHECK(rect.x == 56 && rect.y == 40 && rect.width == 80 && rect.height == 20);
    CHECK(contentHeight(f.scene, geometry) == 5 * 20);

    // ChangeSets become repaint spans, clipped to the viewport.
    ChangeSet local;
    local.addCells(0, 1, 2);
    RowSpanView span = changedRows(local, 0, 5);
    CHECK(!span.needsFullReload);
    CHECK(span.firstRow == 1 && span.lastRow == 2);

    ChangeSet offscreen;
    offscreen.addCells(0, 40, 50);
    span = changedRows(offscreen, 0, 5);
    CHECK(span.firstRow == 0 && span.lastRow == -1);
    CHECK(!span.needsFullReload);

    ChangeSet structural;
    structural.addInsert(0, 2, 2);
    span = changedRows(structural, 0, 5);
    CHECK(span.needsFullReload);
}

// --------------------------------------------------- stress: adversarial runs

void checkDocumentInvariants(const Scene& scene, const char* what) {
    const ValidationResult result = validate(scene);
    if (!result.ok) {
        std::printf("FAIL invariant (%s):\n", what);
        for (const std::string& problem : result.problems)
            std::printf("   %s\n", problem.c_str());
        ++g_failures;
    }
    ++g_checks;
}

void testAdversarialSequence() {
    std::mt19937 rng(20261208u);
    SheetEngine engine(8);
    engine.edit("seed", [&](Scene& scene, hist::Txn& txn) {
        for (int level = 0; level < 8; ++level) {
            for (int i = 0; i < 12; ++i) createBlankDrawing(scene, txn, level, i);
        }
        return ChangeSet{};
    });
    engine.clearHistory();
    const auto initial = snapshotSheets(engine.scene());

    for (int iteration = 0; iteration < 1500; ++iteration) {
        const int level = static_cast<int>(rng() % 8);
        const int other = static_cast<int>(rng() % 8);
        const int rows = std::max(1, engine.scene().rowCount());
        const int row = static_cast<int>(rng() % static_cast<unsigned>(rows));
        const int count = static_cast<int>(rng() % 6) + 1;
        switch (rng() % 12) {
        case 0: engine.insertFrames(level, row, count); break;
        case 1: engine.removeFrames(level, row, count); break;
        case 2:
            engine.edit("reverse", [&](Scene& scene, hist::Txn& txn) {
                return reverse(scene, txn, CellRange{{row, level},
                                                     {std::min(rows - 1, row + count), level}});
            });
            break;
        case 3:
            engine.edit("swing", [&](Scene& scene, hist::Txn& txn) {
                return swing(scene, txn, CellRange{{row, level},
                                                   {std::min(rows - 1, row + count), level}});
            });
            break;
        case 4:
            engine.edit("reframe", [&](Scene& scene, hist::Txn& txn) {
                return reframe(scene, txn, CellRange{{row, level},
                                                     {std::min(rows - 1, row + count), level}},
                               static_cast<int>(rng() % 3) + 1);
            });
            break;
        case 5:
            engine.edit("stretch", [&](Scene& scene, hist::Txn& txn) {
                const int end = std::min(rows - 1, row + count);
                const int span = end - row + 1;
                return timeStretch(scene, txn, CellRange{{row, level}, {end, level}},
                                   std::max(1, span * (static_cast<int>(rng() % 3) + 1)));
            });
            break;
        case 6:
            engine.edit("move", [&](Scene& scene, hist::Txn& txn) {
                return moveCells(scene, txn, level, row, count, other,
                                 static_cast<int>(rng() % (rows + 1)),
                                 (rng() & 1) != 0);
            });
            break;
        case 7:
            engine.selection().select(CellRange{{row, level},
                                                {std::min(rows - 1, row + count), other}});
            engine.copySelection();
            engine.pasteAt(other, row, (rng() & 1) ? PasteMode::Insert
                                                   : PasteMode::Overwrite);
            break;
        case 8: engine.undo(); break;
        case 9: engine.redo(); break;
        case 10:
            engine.edit("step", [&](Scene& scene, hist::Txn& txn) {
                return step(scene, txn, CellRange{{row, level},
                                                  {std::min(rows - 1, row + count), level}},
                            static_cast<int>(rng() % 3) + 1);
            });
            break;
        default:
            engine.edit("rename", [&](Scene& scene, hist::Txn& txn) {
                const Level* lv = scene.levelAt(level);
                if (lv->drawings.empty()) return ChangeSet{};
                return renameDrawing(scene, txn, level, lv->drawings[rng() % lv->drawings.size()].id,
                                     "renamed " + std::to_string(iteration));
            });
            break;
        }

        checkDocumentInvariants(engine.scene(), "adversarial");

        // Save/reopen in the middle of the storm: the document must survive.
        if (iteration % 150 == 0) {
            const auto bytes = serialiseScene(engine.scene());
            const DeserialiseResult reloaded = deserialiseScene(bytes);
            CHECK(reloaded.ok());
            if (reloaded.ok())
                CHECK(snapshotSheets(*reloaded.scene) == snapshotSheets(engine.scene()));
        }
    }

    // Undo everything; the history limit may have dropped the oldest commands,
    // so accept either the initial sheet or a prefix-restored one, but the
    // document must still be valid and internally consistent.
    int guard = 0;
    while (engine.canUndo() && guard++ < 100000) engine.undo();
    checkDocumentInvariants(engine.scene(), "after full undo");
    if (engine.scene().rowCount() == 0) (void)initial;
}

void testLongUndoChain() {
    SheetEngine engine(1);
    engine.edit("seed", [&](Scene& scene, hist::Txn& txn) {
        createBlankDrawing(scene, txn, 0, 0);
        return ChangeSet{};
    });
    engine.clearHistory();

    const int edits = SheetEngine::kHistoryLimitForTests + 50;
    for (int i = 0; i < edits; ++i) engine.insertFrames(0, 0, 1);
    const int grown = engine.scene().levelAt(0)->rowCount();

    int undone = 0;
    while (engine.canUndo()) {
        engine.undo();
        ++undone;
    }
    CHECK(undone == SheetEngine::kHistoryLimitForTests);
    CHECK(engine.scene().levelAt(0)->rowCount() == grown - undone);
    CHECK(!engine.canUndo());   // the evicted commands are gone for good
    CHECK(engine.canRedo());

    int redone = 0;
    while (engine.canRedo()) {
        engine.redo();
        ++redone;
    }
    CHECK(redone == undone);
    CHECK(engine.scene().levelAt(0)->rowCount() == grown);
    checkDocumentInvariants(engine.scene(), "long undo chain");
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

// ------------------------------------------------------- parity fixtures

#ifndef KOMA_PARITY_DIR
#define KOMA_PARITY_DIR "tests/data/parity"
#endif

struct ParityFixture {
    std::string name;
    std::string op;
    std::vector<int> args;
    int rowBegin = 0;
    int rowEnd = 0;
    std::vector<int> input;
    std::vector<int> expect;
    bool derived = true;
};

bool parseFixture(const std::filesystem::path& path, ParityFixture& fixture) {
    std::ifstream file(path);
    if (!file) return false;
    fixture.name = path.stem().string();
    std::string line;
    int rowsSeen = 0;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') {
            if (line.rfind("# derived: false", 0) == 0) fixture.derived = false;
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string::npos) return false;
        const std::string key = line.substr(0, eq);
        std::istringstream values(line.substr(eq + 1));
        if (key == "op") {
            values >> fixture.op;
            int arg = 0;
            while (values >> arg) fixture.args.push_back(arg);
        } else if (key == "rows") {
            std::string range;
            values >> range;
            const auto dash = range.find('-');
            if (dash == std::string::npos) return false;
            fixture.rowBegin = std::stoi(range.substr(0, dash));
            fixture.rowEnd = std::stoi(range.substr(dash + 1));
            ++rowsSeen;
        } else if (key == "input" || key == "expect") {
            std::vector<int>& target = key == "input" ? fixture.input : fixture.expect;
            int number = 0;
            while (values >> number) target.push_back(number);
        }
    }
    return rowsSeen == 1 && !fixture.op.empty() && !fixture.input.empty();
}

void testParityFixtures() {
    namespace fs = std::filesystem;
    const fs::path dir(KOMA_PARITY_DIR);
    if (!fs::exists(dir)) {
        std::printf("FAIL parity fixtures: %s missing\n", KOMA_PARITY_DIR);
        ++g_failures;
        return;
    }

    int fixturesRun = 0;
    for (const auto& entry : fs::directory_iterator(dir)) {
        if (entry.path().extension() != ".parity") continue;
        ParityFixture fixture;
        CHECK(parseFixture(entry.path(), fixture));
        if (fixture.op.empty()) continue;

        // Build a one-level sheet where row r exposes drawing number input[r].
        Scene scene;
        hist::Txn txn(scene);
        Level level;
        level.id = scene.allocateLevelId();
        level.name = "parity";
        scene.levels.push_back(std::move(level));
        std::unordered_map<int, DrawingId> byNumber;
        for (std::size_t row = 0; row < fixture.input.size(); ++row) {
            const int number = fixture.input[row];
            if (number == 0) {
                setCell(scene, txn, static_cast<int>(row), 0, Exposure::blank());
                continue;
            }
            auto found = byNumber.find(number);
            if (found == byNumber.end()) {
                Drawing drawing;
                drawing.id = scene.allocateDrawingId();
                drawing.number.value = number;
                const DrawingId id = drawing.id;
                scene.levelAt(0)->addDrawing(drawing);
                found = byNumber.emplace(number, id).first;
            }
            setCell(scene, txn, static_cast<int>(row), 0,
                    Exposure::ref(0, found->second));
        }

        const CellRange range{{fixture.rowBegin, 0}, {fixture.rowEnd, 0}};
        const std::string& op = fixture.op;
        const int arg0 = fixture.args.empty() ? 0 : fixture.args[0];
        const int arg1 = fixture.args.size() < 2 ? -1 : fixture.args[1];
        if (op == "reverse") reverse(scene, txn, range);
        else if (op == "swing") swing(scene, txn, range);
        else if (op == "step") step(scene, txn, range, arg0);
        else if (op == "each") each(scene, txn, range, arg0);
        else if (op == "rollup") rollUp(scene, txn, range);
        else if (op == "rolldown") rollDown(scene, txn, range);
        else if (op == "resetstep") resetStep(scene, txn, range);
        else if (op == "reframe") reframe(scene, txn, range, arg0, arg1);
        else if (op == "timestretch") timeStretch(scene, txn, range, arg0);
        else if (op == "increasestep") increaseStep(scene, txn, range);
        else if (op == "decreasestep") decreaseStep(scene, txn, range);
        else {
            std::printf("FAIL parity fixture %s: unknown op '%s'\n",
                        fixture.name.c_str(), op.c_str());
            ++g_failures;
            continue;
        }

        const Level* result = scene.levelAt(0);
        std::vector<int> actual;
        for (int row = 0; row < result->rowCount(); ++row) {
            const Exposure& cell = result->cell(row);
            if (cell.empty()) {
                actual.push_back(0);
                continue;
            }
            const Drawing* drawing = result->findDrawing(cell.drawing);
            actual.push_back(drawing ? drawing->number.value : -1);
        }

        ++fixturesRun;
        if (actual != fixture.expect) {
            std::printf("FAIL parity fixture %s (derived=%d):\n  expect:", fixture.name.c_str(),
                        fixture.derived ? 1 : 0);
            for (int value : fixture.expect) std::printf(" %d", value);
            std::printf("\n  actual:");
            for (int value : actual) std::printf(" %d", value);
            std::printf("\n");
            ++g_failures;
        }
        ++g_checks;
        checkDocumentInvariants(scene, fixture.name.c_str());
    }
    CHECK(fixturesRun >= 12);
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
    testMoveCellsSameLevel();
    testMoveCellsCrossLevel();
    testViewWindow();
    testAdversarialSequence();
    testLongUndoChain();
    testParityFixtures();
    testSerialisation();
    testRoundtripAfterEdits();
    testLargeSheet();
    for (std::uint32_t seed = 1; seed <= 200; ++seed) testUndoFuzz(seed, 40);

    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
