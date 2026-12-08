// Koma-San — X-sheet benchmark harness (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The workloads are the ones planned in docs/architecture/14 §8. Numbers from
// this host are HOST numbers: they are not device results and are never
// presented as budgets passing. The reference-device run (Redmi Pad SE) is a
// separate, signed report.
#include "clipboard.h"
#include "model.h"
#include "onion_skin.h"
#include "ops.h"
#include "playback.h"
#include "selection.h"
#include "serialise.h"
#include "view.h"
#include "sheet_engine.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <numeric>
#include <vector>

using namespace koma::anim;
using Clock = std::chrono::steady_clock;

namespace {

double usSince(Clock::time_point start) {
    return std::chrono::duration<double, std::micro>(Clock::now() - start).count();
}

//! Median of `runs` measurements of `fn`, in microseconds.
template <typename Fn>
double medianUs(int runs, Fn&& fn) {
    std::vector<double> samples;
    samples.reserve(static_cast<std::size_t>(runs));
    for (int i = 0; i < runs; ++i) {
        const auto start = Clock::now();
        fn();
        samples.push_back(usSince(start));
    }
    std::sort(samples.begin(), samples.end());
    return samples[samples.size() / 2];
}

Scene makeSheet(int levels, int rows) {
    Scene scene;
    for (int level = 0; level < levels; ++level) {
        Level lv;
        lv.id = scene.allocateLevelId();
        lv.name = "L" + std::to_string(level);
        lv.sheet.assign(static_cast<std::size_t>(rows), Exposure::blank());
        scene.levels.push_back(std::move(lv));
    }
    return scene;
}

//! Expose `rows` drawings on `level`, each held `hold` frames. A throw-away
//! transaction is used so the harness never accumulates primitives (product
//! code pushes one command per user edit, and bulk work uses span primitives).
void fillLevel(Scene& scene, int level, int rows, int hold) {
    Level* lv = scene.levelAt(level);
    if (lv->rowCount() < rows)
        lv->sheet.resize(static_cast<std::size_t>(rows), Exposure::blank());
    for (int row = 0; row < rows; row += hold) {
        Drawing drawing;
        drawing.id = scene.allocateDrawingId();
        drawing.number.value = row / hold + 1;
        const Exposure cell = Exposure::ref(static_cast<std::uint16_t>(level),
                                            drawing.id);
        lv->addDrawing(drawing);
        for (int k = 0; k < hold && row + k < rows; ++k) {
            lv->sheet[static_cast<std::size_t>(row + k)] = cell;
        }
    }
}

std::size_t rssKb() {
    std::FILE* file = std::fopen("/proc/self/status", "r");
    if (!file) return 0;
    char line[256];
    std::size_t kb = 0;
    while (std::fgets(line, sizeof line, file)) {
        if (std::sscanf(line, "VmRSS: %zu kB", &kb) == 1) break;
    }
    std::fclose(file);
    return kb;
}

void report(const char* name, double value, const char* unit) {
    std::printf("%-22s %10.1f %s\n", name, value, unit);
}

}  // namespace

int main() {
    const std::size_t rssBefore = rssKb();

    // --- document shapes: small (300x24) and large (10 000x96) ----------
    std::printf("== document construction (one-off)\n");
    {
        const auto start = Clock::now();
        Scene small = makeSheet(24, 300);
        for (int level = 0; level < 24; ++level) fillLevel(small, level, 300, 2);
        report("build_small_300x24", usSince(start) / 1000.0, "ms");
    }
    Scene scene = makeSheet(96, 10000);
    {
        const auto start = Clock::now();
        for (int level = 0; level < 96; ++level) fillLevel(scene, level, 10000, 2);
        report("build_large_10kx96", usSince(start) / 1000.0, "ms");
    }
    hist::Txn txn(scene);  // scratch recorder for the per-op measurements
    std::printf("== per-operation (median of 30, host)\n");

    // Each sample restores the edited span first, so the reported number is
    // the operation's own cost (restore = one memcpy of the span).
    auto restore = [&](int level, int row, const std::vector<Exposure>& snapshot) {
        Level* lv = scene.levelAt(level);
        lv->sheet.assign(snapshot.begin(), snapshot.end());
        (void)row;
    };
    const std::vector<Exposure> level0 = scene.levelAt(0)->sheet;

    report("insert_middle", medianUs(30, [&] {
               insertFrames(scene, txn, 5000, 0, 1);
               removeFrames(scene, txn, 5000, 0, 1);
           }) / 2.0, "us/op ((insert+remove)/2)");

    report("insert_1_row", medianUs(30, [&] {
               insertFrames(scene, txn, 5000, 0, 1);
               restore(0, 0, level0);
           }) / 2.0, "us/op ((insert+restore)/2)");

    report("remove_1_row", medianUs(30, [&] {
               removeFrames(scene, txn, 5000, 0, 1);
               restore(0, 0, level0);
           }) / 2.0, "us/op ((remove+restore)/2)");

    report("reverse_1000x8", medianUs(30, [&] {
               reverse(scene, txn, CellRange{{0, 0}, {999, 7}});
               reverse(scene, txn, CellRange{{0, 0}, {999, 7}});
           }) / 2.0, "us/op ((reverse x2)/2)");

    {
        const std::vector<Exposure> span(scene.levelAt(0)->sheet.begin(),
                                         scene.levelAt(0)->sheet.begin() + 1000);
        auto benchPattern = [&](const char* name, auto&& op) {
            double total = 0.0;
            const int runs = 20;
            for (int i = 0; i < runs; ++i) {
                // Restore the 1000-row window before each sample.
                std::copy(span.begin(), span.end(),
                          scene.levelAt(0)->sheet.begin());
                const auto start = Clock::now();
                op();
                total += usSince(start);
            }
            report(name, total / runs, "us/op (1000 rows, 1 level)");
        };
        benchPattern("step_1000", [&] {
            step(scene, txn, CellRange{{0, 0}, {999, 0}}, 2);
        });
        benchPattern("each_1000", [&] {
            each(scene, txn, CellRange{{0, 0}, {999, 0}}, 2);
        });
        benchPattern("reframe_1000_step2", [&] {
            reframe(scene, txn, CellRange{{0, 0}, {999, 0}}, 2);
        });
        benchPattern("resetStep_1000", [&] {
            resetStep(scene, txn, CellRange{{0, 0}, {999, 0}});
        });
        restore(0, 0, level0);
    }

    // --- selection / hit testing --------------------------------------
    SelectionState selection;
    selection.begin({0, 0});
    volatile int sink = 0;
    report("select_scan", medianUs(30, [&] {
               for (int row = 0; row < 10000; row += 50) {
                   selection.extendTo({row, row % 96});
                   sink = sink + selection.range().to.row;
               }
           }), "us/200 extends");
    (void)sink;

    const CellRange big = selection.range();
    report("range_clip", medianUs(30, [&] {
               const CellRange clipped = big.clipped(scene.rowCount(), 96);
               sink = sink + clipped.rowCount();
           }), "us/clip");
    (void)sink;

    // --- playback + onion skin ----------------------------------------
    report("visibleAt_x96", medianUs(30, [&] {
               for (int frame = 0; frame < 96; ++frame)
                   sink = sink + static_cast<int>(visibleAt(scene, frame * 7 % 10000).size());
           }), "us/96 frames");

    OnionSkinSettings onion;
    report("onion_5_frames", medianUs(30, [&] {
               sink = sink + static_cast<int>(onionFrames(scene, 5000, onion).size());
           }), "us/op");

    // --- editing through the engine + undo ----------------------------
    std::printf("== engine (undo path)\n");
    SheetEngine engine(96);
    engine.edit("seed", [&](Scene& s, hist::Txn&) {
        for (int level = 0; level < 96; ++level) fillLevel(s, level, 2000, 2);
        return ChangeSet{};
    });
    engine.clearHistory();

    const double editAndUndo = medianUs(20, [&] {
        engine.insertFrames(0, 500, 1);
        engine.undo();
    });
    report("insert_undo_96lvl", editAndUndo / 2.0, "us/op");

    std::printf("== undo stack of 100 edits\n");
    const std::size_t rssMid = rssKb();
    for (int i = 0; i < 100; ++i) engine.insertFrames(i % 96, 100 + i, 1);
    report("undo_100_edits", medianUs(1, [&] {
               while (engine.canUndo()) engine.undo();
           }), "us (all)");
    report("redo_100_edits", medianUs(1, [&] {
               while (engine.canRedo()) engine.redo();
           }), "us (all)");

    // --- memory --------------------------------------------------------
    std::printf("== memory (VmRSS)\n");
    report("rss_baseline", static_cast<double>(rssBefore), "kB");
    report("rss_after_large", static_cast<double>(rssKb()), "kB");
    report("rss_undo_window", static_cast<double>(rssMid), "kB");
    const std::size_t cells = 96u * 10000u;
    report("sheet_bytes_10kx96",
           static_cast<double>(cells * sizeof(Exposure)) / (1024.0 * 1024.0), "MB");

    // --- interface-facing costs (docs 17: what the QML layer calls) -------
    std::printf("== interface queries\n");
    ViewGeometry geometry;   // a 1080p-ish viewport on the reference tablet
    geometry.headerWidth = 56;
    geometry.levelWidth = 88;
    geometry.rowHeight = 24;
    geometry.rowCount = 40;
    geometry.levelCount = 10;
    geometry.firstRow = 5000;

    report("visible_cells_40x10", medianUs(200, [&] {
               sink = sink + static_cast<int>(visibleCells(scene, geometry, 5010, 2, 1).size());
           }), "us/window (400 cells)");

    report("visible_rows_40", medianUs(200, [&] {
               sink = sink + static_cast<int>(visibleRows(scene, geometry, 5010, 2, 1).size());
           }), "us/window");

    report("hit_test", medianUs(500, [&] {
               int row = 0;
               int level = 0;
               if (hitTest(scene, geometry, 120 + (sink & 0x3f), 300, row, level))
                   sink = sink + row + level;
           }), "us/hit");

    report("drag_move_8_rows", medianUs(50, [&] {
               engine.moveCells(0, 1000, 8, 1, 2000, true);
               engine.undo();
           }) / 2.0, "us/op");

    // --- save / load (sheet section only; container not implemented) ----
    std::printf("== sheet section save/load (10k x 96)\n");
    const auto startSave = Clock::now();
    const auto bytes = serialiseScene(scene);
    report("serialise_10kx96", usSince(startSave) / 1000.0, "ms");
    report("section_size", static_cast<double>(bytes.size()) / (1024.0 * 1024.0), "MB");
    const auto startLoad = Clock::now();
    const DeserialiseResult loaded = deserialiseScene(bytes);
    report("deserialise_10kx96", usSince(startLoad) / 1000.0, "ms");
    std::printf("load_ok=%d levels=%d rows=%d\n", loaded.ok() ? 1 : 0,
                loaded.ok() ? loaded.scene->levelCount() : 0,
                loaded.ok() ? loaded.scene->rowCount() : 0);

    std::printf("\nHost numbers only — not device results, not budgets.\n");
    return 0;
}
