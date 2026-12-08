// Koma-San — drawing registry footprint probe.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Built to answer one measured question (docs 14 §8a finding 4): how much of a
// large document's memory is the drawing registry, and what does each candidate
// representation cost? Prints component sizes and the RSS delta of building the
// same document shape twice, with and without per-drawing names.
#include "model.h"
#include "ops.h"
#include "serialise.h"

#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

using namespace koma::anim;
using Clock = std::chrono::steady_clock;

namespace {

std::size_t rssKb() {
    std::FILE* file = std::fopen("/proc/self/status", "r");
    if (!file) return 0;
    char line[256];
    std::size_t kb = 0;
    while (std::fgets(line, sizeof line, file))
        if (std::sscanf(line, "VmRSS: %zu kB", &kb) == 1) break;
    std::fclose(file);
    return kb;
}

constexpr int kLevels = 96;
constexpr int kRows = 10000;
constexpr int kHold = 2;  // one drawing every two frames -> 480 000 drawings

Scene build(bool withNames) {
    Scene scene;
    for (int level = 0; level < kLevels; ++level) {
        Level lv;
        lv.id = scene.allocateLevelId();
        lv.name = "L" + std::to_string(level);
        lv.sheet.assign(static_cast<std::size_t>(kRows), Exposure::blank());
        scene.levels.push_back(std::move(lv));
    }
    for (int level = 0; level < kLevels; ++level) {
        Level* lv = scene.levelAt(level);
        for (int row = 0; row < kRows; row += kHold) {
            Drawing drawing;
            drawing.id = scene.allocateDrawingId();
            drawing.number.value = row / kHold + 1;
            const DrawingId newId = drawing.id;
            const Exposure cell =
                Exposure::ref(static_cast<std::uint16_t>(level), newId);
            const std::string display = "Drawing " + drawing.number.str();
            lv->addDrawing(drawing);
            if (withNames) lv->setDrawingName(newId, display);
            for (int k = 0; k < kHold; ++k)
                lv->sheet[static_cast<std::size_t>(row) + k] = cell;
        }
    }
    return scene;
}

}  // namespace

int main() {
    std::printf("== component sizes (bytes)\n");
    std::printf("%-24s %6zu\n", "sizeof(Exposure)", sizeof(Exposure));
    std::printf("%-24s %6zu\n", "sizeof(Drawing)", sizeof(Drawing));
    std::printf("%-24s %6zu\n", "sizeof(DrawingNumber)", sizeof(DrawingNumber));
    std::printf("%-24s %6zu\n", "sizeof(std::string)", sizeof(std::string));
    std::printf("%-24s %6zu\n", "sizeof(Level)", sizeof(Level));
    std::printf("%-24s %6zu\n", "sizeof(Scene)", sizeof(Scene));

    const std::size_t namesBefore = rssKb();
    {
        Scene named = build(false);
        const std::size_t after = rssKb();
        const std::size_t cells = static_cast<std::size_t>(kLevels) * kRows;
        std::printf("\nunnamed registry: rss=%zu kB (delta %zu kB), "
                    "cells=%zu kB, drawings=%d\n",
                    after, after - namesBefore, cells * sizeof(Exposure) / 1024,
                    kLevels * (kRows / kHold));

        const auto t0 = Clock::now();
        std::size_t found = 0;
        for (int i = 0; i < 2000000; ++i) {
            const Level* lv = named.levelAt(i % kLevels);
            const std::size_t k = (static_cast<unsigned>(i) * 7919u) % (kRows / kHold);
            const DrawingId id = lv->drawings[k].id;  // real id: measures hits
            found += lv->findDrawing(id) ? 1 : 0;
        }
        const double us =
            std::chrono::duration<double, std::micro>(Clock::now() - t0).count();
        std::printf("findDrawing: %.1f ns/lookup (%zu hits / 2e6)\n", us * 1000 / 2e6,
                    found);

        // Lookup by drawing *number* (what a UI does when the artist types a
        // number or a file is imported): measured before deciding whether the
        // linear scan needs an index (directive item 4).
        const auto tn = Clock::now();
        std::size_t numberHits = 0;
        for (int i = 0; i < 2000000; ++i) {
            const Level* lv = named.levelAt(i % kLevels);
            const int n = static_cast<int>((static_cast<unsigned>(i) * 7919u) %
                                           static_cast<unsigned>(kRows / kHold)) + 1;
            numberHits += lv->findDrawingByNumber(DrawingNumber{n, {}}) ? 1 : 0;
        }
        const double numUs =
            std::chrono::duration<double, std::micro>(Clock::now() - tn).count();
        std::printf("findDrawingByNumber: %.1f ns/lookup (%zu hits / 2e6, avg scan %.0f)\n",
                    numUs * 1000 / 2e6, numberHits,
                    static_cast<double>(kRows / kHold) / 2.0);

        const auto tm = Clock::now();
        std::size_t misses = 0;
        for (int i = 0; i < 200000; ++i) {
            const Level* lv = named.levelAt(i % kLevels);
            misses += lv->findDrawingByNumber(
                          DrawingNumber{kRows / kHold + 5 + i % 7, {}}) ? 1 : 0;
        }
        const double missUs =
            std::chrono::duration<double, std::micro>(Clock::now() - tm).count();
        std::printf("findDrawingByNumber (absent number): %.0f ns/lookup (%zu hits)\n",
                    missUs * 1000 / 200000, misses);

        const auto t1 = Clock::now();
        const auto bytes = serialiseScene(named);
        const double saveMs =
            std::chrono::duration<double, std::milli>(Clock::now() - t1).count();
        const auto tv = Clock::now();
        const ValidationResult valid = validate(named);
        std::printf("validate: %.0f ms (ok=%d)\n",
                    std::chrono::duration<double, std::milli>(Clock::now() - tv).count(),
                    valid.ok ? 1 : 0);
        const auto t2 = Clock::now();
        const DeserialiseResult loaded = deserialiseScene(bytes);
        const double loadMs =
            std::chrono::duration<double, std::milli>(Clock::now() - t2).count();
        std::printf("serialise: %.0f ms, %.1f MB; deserialise: %.0f ms, ok=%d\n",
                    saveMs, bytes.size() / (1024.0 * 1024.0), loadMs,
                    loaded.ok() ? 1 : 0);

        // Worst case for the side table: every drawing explicitly renamed.
        const std::size_t renameBefore = rssKb();
        for (Level& level : named.levels)
            for (const Drawing& drawing : level.drawings)
                level.setDrawingName(drawing.id,
                                     "Drawing " + drawing.number.str());
        std::printf("all 480k drawings renamed: +%zu kB\n",
                    rssKb() - renameBefore);
    }
    std::printf("after teardown: rss=%zu kB\n", rssKb());
    return 0;
}
