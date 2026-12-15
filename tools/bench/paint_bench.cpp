// Koma-San — drawing pipeline and document benchmarks.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Prints host numbers. It asserts nothing and claims nothing about a device:
// the numbers that matter for "does it feel connected to the hand" are measured
// on the Redmi Pad SE (docs 18 §6), not here.
#include "doc/document.h"
#include "doc/history.h"
#include "doc/koma_file.h"
#include "paint/live_stroke.h"
#include "paint/tools.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace koma;
using Clock = std::chrono::steady_clock;

namespace {

double msSince(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

paint::InputSample sampleAt(float x, float y, std::int64_t timeUs, float pressure) {
    paint::InputSample s;
    s.x = x;
    s.y = y;
    s.timeUs = timeUs;
    s.pressure = pressure;
    s.kind = paint::PointerKind::Stylus;
    s.capabilities = paint::CapPressure;
    return s;
}

struct StrokeResult {
    double totalMs = 0.0;
    double perSampleUs = 0.0;
    double p95PerSampleUs = 0.0;
    double maxPerSampleUs = 0.0;
    std::uint64_t worstDirty = 0;
    std::uint64_t meanDirty = 0;
    std::size_t dabs = 0;
    std::size_t samples = 0;
};

//! One stroke, timed sample by sample.
StrokeResult runStroke(doc::RasterImage& target, const paint::BrushSpec& spec,
                       const std::vector<paint::InputSample>& samples,
                       doc::TileRecorder* recorder = nullptr) {
    StrokeResult result;
    if (samples.empty()) return result;
    paint::LiveStroke stroke;
    stroke.begin(target, spec, samples.front(), doc::Rgba{20, 20, 25, 255}, recorder);
    std::vector<double> perSample;
    perSample.reserve(samples.size());
    std::uint64_t dirtySum = 0;
    const auto start = Clock::now();
    std::int64_t now = samples.front().timeUs;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        now = samples[i].timeUs;
        const auto t0 = Clock::now();
        const auto update = stroke.addSample(samples[i], now);
        perSample.push_back(std::chrono::duration<double, std::micro>(Clock::now() - t0).count());
        const auto area = static_cast<std::uint64_t>(update.dirty.area());
        result.worstDirty = std::max(result.worstDirty, area);
        dirtySum += area;
    }
    stroke.finish(now);
    result.totalMs = msSince(start);
    result.samples = perSample.size();
    result.dabs = stroke.stats().dabsCommitted;
    result.perSampleUs = result.samples > 0 ? (result.totalMs * 1000.0 / result.samples) : 0.0;
    result.meanDirty = result.samples > 0 ? dirtySum / result.samples : 0;
    if (!perSample.empty()) {
        std::sort(perSample.begin(), perSample.end());
        result.p95PerSampleUs = perSample[static_cast<std::size_t>(perSample.size() * 0.95)];
        result.maxPerSampleUs = perSample.back();
    }
    return result;
}

//! A wander with a *controlled* pen speed: `pxPerSample` pixels of travel per
//! sample, so the cost can be read against a real hand speed instead of an
//! invented one. 120 Hz input is 8.33 ms per sample.
std::vector<paint::InputSample> path(int count, float pxPerSample, float cx, float cy,
                                     float radius, std::int64_t stepUs, float pressure) {
    std::vector<paint::InputSample> out;
    out.reserve(static_cast<std::size_t>(count));
    float x = cx;
    float y = cy;
    float heading = 0.35f;
    for (int i = 0; i < count; ++i) {
        out.push_back(sampleAt(x, y, stepUs * i, pressure));
        heading += 0.02f * std::sin(static_cast<float>(i) * 0.05f);
        x += pxPerSample * std::cos(heading);
        y += pxPerSample * std::sin(heading);
        // Keep the path on the page.
        if (x < radius || x > cx * 2.0f - radius) heading = -heading + 0.4f;
        if (y < radius || y > cy * 2.0f - radius) heading = 3.14159f - heading;
        x = std::clamp(x, radius, cx * 2.0f - radius);
        y = std::clamp(y, radius, cy * 2.0f - radius);
    }
    return out;
}

void report(const char* label, const StrokeResult& r) {
    const double pxPerMs =
        r.totalMs > 0.0 ? static_cast<double>(r.meanDirty) * static_cast<double>(r.samples) /
                              r.totalMs / 1000.0
                        : 0.0;
    std::printf("%-20s %5zu samples %7zu dabs %8.1f ms %7.1f us/sample "
                "(p95 %6.1f max %7.1f) dirty mean %6llu worst %6llu px  %6.1f Mpx/s\n",
                label, r.samples, r.dabs, r.totalMs, r.perSampleUs, r.p95PerSampleUs,
                r.maxPerSampleUs, static_cast<unsigned long long>(r.meanDirty),
                static_cast<unsigned long long>(r.worstDirty), pxPerMs);
}

}  // namespace

int main() {
    std::printf("Koma-San drawing pipeline bench (host). Not a device measurement.\n\n");

    // 1. Per-tool cost at three hand speeds on a 300 dpi A4 page. 2.5 px per
    //    8.33 ms sample is a careful line; 10 px is a quick flick; 40 px is a
    //    hard diagonal slash across the page (what a fast hatch looks like).
    {
        doc::RasterImage page(2480, 3508);
        for (float pxPerSample : {2.5f, 10.0f, 40.0f}) {
            std::printf("\n== %.1f px per sample at 120 Hz (%.0f px/s), 600 samples, A4@300dpi\n",
                        pxPerSample, static_cast<double>(pxPerSample) * 120.0);
            for (paint::BrushId id : {paint::BrushId::Pencil, paint::BrushId::SketchPencil,
                                      paint::BrushId::InkPen, paint::BrushId::Marker,
                                      paint::BrushId::Eraser, paint::BrushId::VectorPen}) {
                const auto samples = path(600, pxPerSample, 1240, 1754, 60, 8333, 1.0f);
                report(paint::brushName(id), runStroke(page, paint::brushSpec(id), samples));
            }
        }
    }

    // 2. Sustained drawing: 5000 samples (42 s at 120 Hz) without lifting.
    {
        std::printf("\n== sustained stroke, 5000 samples at 120 Hz\n");
        doc::RasterImage page(2048, 2048);
        for (float pxPerSample : {5.0f, 15.0f}) {
            const auto samples = path(5000, pxPerSample, 1024, 1024, 40, 8333, 1.0f);
            report(pxPerSample < 10.0f ? "ink 5px" : "ink 15px",
                   runStroke(page, paint::brushSpec(paint::BrushId::InkPen), samples));
        }
    }

    // 3. Slow drawing: many samples, tiny movement (the case where a naive
    //    implementation re-stamps the whole stroke every frame).
    {
        std::printf("\n== slow hand (1 px per sample)\n");
        doc::RasterImage page(1024, 1024);
        std::vector<paint::InputSample> samples;
        for (int i = 0; i < 2000; ++i)
            samples.push_back(sampleAt(200.0f + static_cast<float>(i) * 0.5f,
                                       500.0f + 20.0f * std::sin(static_cast<float>(i) * 0.05f),
                                       i * 8000, 0.7f));
        report("ink", runStroke(page, paint::brushSpec(paint::BrushId::InkPen), samples));
    }

    // 4. Document scaling: a multipage storyboard with one imported reference.
    {
        std::printf("\n== .koma document: 24 storyboard pages, one shared template\n");
        doc::Document document;
        document.metadata.title = "Bench";
        doc::RasterImage reference(1240, 1754);
        for (int y = 0; y < 1754; y += 7)
            for (int x = 100; x < 1140; x += 3)
                reference.setPixel(x, y, doc::Rgba{210, 210, 210, 255});
        const std::uint32_t assetId = document.addAsset(std::move(reference), "Imported");
        document.createStoryboard(24, 1240, 1754, assetId);
        for (int i = 0; i < document.pageCount(); ++i) {
            const auto samples = path(300, 6.0f, 620, 877, 30, 8333, 1.0f);
            runStroke(document.pageAt(i)->layers.front().raster,
                      paint::brushSpec(paint::BrushId::Pencil), samples);
        }
        std::printf("asset referenced by %d pages, %zu asset(s) in the document, "
                    "%zu template layer(s)\n",
                    document.assetReferenceCount(assetId), document.assets.size(),
                    document.assetReferenceCount(assetId));

        const auto encodeStart = Clock::now();
        const doc::EncodeResult encoded = doc::encodeDocument(document);
        const double encodeMs = msSince(encodeStart);
        const auto decodeStart = Clock::now();
        const doc::LoadResult loaded =
            doc::decodeDocument(encoded.bytes.data(), encoded.bytes.size());
        const double decodeMs = msSince(decodeStart);
        std::printf("pages=%d bytes=%.2f MB encode=%.0f ms decode=%.0f ms ok=%d\n",
                    loaded.document.pageCount(),
                    static_cast<double>(encoded.bytes.size()) / (1024.0 * 1024.0), encodeMs,
                    decodeMs, loaded.ok ? 1 : 0);

        // Undo cost with the real tile patches of one stroke.
        doc::History history;
        doc::RasterImage& first = document.pageAt(0)->layers.front().raster;
        const std::uint32_t firstPageId = document.pageAt(0)->id;
        const std::uint32_t firstId = document.pageAt(0)->layers.front().id;
        doc::TileRecorder recorder(first);
        runStroke(first, paint::brushSpec(paint::BrushId::InkPen),
                  path(200, 6.0f, 620, 877, 30, 8333, 1.0f), &recorder);
        history.push(recorder.finish(first, firstPageId, firstId, "stroke"));
        const std::size_t retained = history.byteSize();
        const auto undoStart = Clock::now();
        const bool undone = history.undo(document);
        const double undoMs = msSince(undoStart);
        const auto redoStart = Clock::now();
        const bool redone = history.redo(document);
        const double redoMs = msSince(redoStart);
        std::printf("undo %.2f ms / redo %.2f ms of one 200-sample stroke "
                    "(%zu bytes retained, undo=%d redo=%d)\n",
                    undoMs, redoMs, retained, undone ? 1 : 0, redone ? 1 : 0);
    }

    return 0;
}
