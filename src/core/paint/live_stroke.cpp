// Koma-San — one stroke, from the hand to the pixels.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "paint/live_stroke.h"

#include <algorithm>
#include <chrono>

namespace koma::paint {
namespace {

using Clock = std::chrono::steady_clock;

double microsSince(Clock::time_point start) {
    return std::chrono::duration<double, std::micro>(Clock::now() - start).count();
}

//! Pad a preview rectangle by a pixel so a soft edge is fully covered.
doc::Rect padded(const doc::Rect& rect) {
    if (rect.empty()) return rect;
    return {rect.x - 1, rect.y - 1, rect.width + 2, rect.height + 2};
}

//! The dab a press leaves before the hand moves: a tap must be a dot. With the pen
//! laid over, "a dot" is the shape of the tip, not a circle.
Dab dotDab(const BrushSpec& spec, geom::Vec2 at, float pressure, std::uint32_t seed,
           float tiltX = 0.0f, float tiltY = 0.0f) {
    Dab dab;
    dab.x = at.x;
    dab.y = at.y;
    dab.radius = radiusForPressure(spec, pressure);
    dab.alpha = alphaForPressure(spec, pressure);
    dab.arc = 0.0f;
    dab.seed = seed;
    if (spec.tiltWidth > 0.0f) {
        const float degrees = std::sqrt(tiltX * tiltX + tiltY * tiltY);
        if (degrees > 1.0f) {
            dab.stretch = 1.0f + spec.tiltWidth * 2.0f * std::clamp(degrees / 60.0f, 0.0f, 1.0f);
            dab.azimuth = std::atan2(tiltY, tiltX);
        }
    }
    return dab;
}

}  // namespace

bool LiveStroke::begin(doc::RasterImage& target, const BrushSpec& spec,
                       const InputSample& sample, doc::Rgba colour,
                       doc::TileRecorder* recorder) {
    if (target.empty()) return false;
    // A vector pen does not paint pixels. It is not an ink pen with a different
    // label: its strokes belong to a vector layer, where they are editable, and the
    // renderer draws them from the geometry. Accepting it here would silently
    // flatten an editable line into pixels - which is what it used to do.
    if (spec.vector) return false;
    m_target = &target;
    m_recorder = recorder;
    m_colour = colour;
    m_spec = spec;

    m_sampler.reset();
    m_stabiliser.reset();
    m_stabiliser.setWeight(spec.stabiliseWeight);
    m_predictor.reset();
    m_predictor.setHorizonMs(spec.predictMs);
    m_builder.reset();
    m_mask.resize(target.width(), target.height());
    m_previewBase = doc::RasterImage{};
    m_previewRect = {};
    m_previewDabs.clear();
    m_lastPrediction = Prediction{};
    m_committedDabs = 0;
    m_stats = Stats{};
    m_active = true;

    m_sampler.add(sample);
    const geom::Vec2 raw{sample.x, sample.y};
    const geom::Vec2 stabilised = m_stabiliser.push(raw);
    m_predictor.push(stabilised, sample.timeUs);
    m_builder.begin(spec, sample, stabilised);
    m_stats.samplesReceived = m_sampler.received();
    m_stats.samplesKept = m_sampler.kept();
    m_stats.samplesRejected = m_sampler.rejected();

    // Show the dot as a preview immediately; nothing is committed until the
    // stroke either moves away from it or ends.
    const Dab dot = dotDab(spec, stabilised, sample.pressure,
                           geom::hash2d(static_cast<int>(stabilised.x * 8.0f),
                                        static_cast<int>(stabilised.y * 8.0f),
                                        static_cast<std::uint32_t>(sample.timeUs)),
                           sample.tiltX, sample.tiltY);
    drawPreview({dot});
    return true;
}

doc::Rect LiveStroke::drawPreview(const std::vector<Dab>& dabs) {
    if (!m_target) return {};
    m_mask.clear();
    m_previewDabs = dabs;
    if (m_previewDabs.empty()) {
        m_previewRect = {};
        return {};
    }

    doc::Rect bounds;
    for (const Dab& dab : m_previewDabs) {
        m_mask.stamp(dab, m_spec.hardness);
        bounds = doc::unite(bounds, dabBounds(dab));
    }
    const doc::Rect area = padded(doc::intersect(bounds, m_target->bounds()));
    if (area.empty()) {
        m_previewRect = {};
        return {};
    }

    // Keep the pixels under the preview: they are what the next sample restores.
    m_previewRect = area;
    m_previewBase = doc::RasterImage{area.width, area.height};
    for (int y = 0; y < area.height; ++y)
        for (int x = 0; x < area.width; ++x)
            m_previewBase.setPixel(x, y, m_target->pixel(area.x + x, area.y + y));
    m_previewBase.clearDirty();

    if (m_spec.eraser)
        eraseWithMask(*m_target, m_mask, area, m_spec, m_recorder);
    else
        compositeMask(*m_target, m_mask, area, m_colour, m_spec, m_previewDabs.front().seed,
                      m_recorder);
    return area;
}

doc::Rect LiveStroke::commitStableDabs() {
    if (!m_target) return {};
    const std::vector<Dab>& stable = m_builder.stableDabs();
    doc::Rect touched;
    for (std::size_t i = m_committedDabs; i < stable.size(); ++i) {
        const Dab& dab = stable[i];
        rasteriseDab(*m_target, dab, m_spec, m_colour, m_recorder);
        touched = doc::unite(touched, doc::intersect(dabBounds(dab), m_target->bounds()));
        ++m_stats.dabsCommitted;
    }
    m_committedDabs = stable.size();
    return touched;
}

void LiveStroke::revertPreview() {
    if (!m_target || m_previewRect.empty()) {
        m_previewRect = {};
        m_previewDabs.clear();
        return;
    }
    const doc::Rect area = doc::intersect(m_previewRect, m_target->bounds());
    for (int y = area.y; y < area.bottom(); ++y)
        for (int x = area.x; x < area.right(); ++x)
            m_target->setPixel(x, y, m_previewBase.pixel(x - m_previewRect.x,
                                                         y - m_previewRect.y));
    if (!area.empty()) {
        m_target->markDirty(area);
        // Restoring wrote pixels; where the preview covered blank paper those are
        // transparent again, and must not stay allocated as phantom tiles.
        m_target->pruneBlankTiles(area);
    }
    m_previewRect = {};
    m_previewDabs.clear();
}

doc::Rect LiveStroke::rebuildPreview(std::int64_t nowUs) {
    std::vector<Dab> dabs = m_builder.tailDabs();

    Prediction prediction;
    if (m_spec.predictMs > 0.0f && !m_builder.finished()) {
        prediction = m_predictor.predict(
            nowUs + static_cast<std::int64_t>(m_spec.predictMs * 1000.0f));
        if (prediction.valid) {
            const Dab& anchor = !dabs.empty()
                                    ? dabs.back()
                                    : (m_builder.stableDabs().empty() ? Dab{}
                                                                     : m_builder.stableDabs().back());
            Dab tip = anchor;
            tip.x = prediction.position.x;
            tip.y = prediction.position.y;
            // Prediction continues the line at the current width; it never
            // guesses about pressure or colour.
            tip.alpha *= 0.85f + 0.15f * prediction.confidence;
            dabs.push_back(tip);
            ++m_stats.predictionsAccepted;
        } else {
            ++m_stats.predictionsSuppressed;
        }
    }
    m_lastPrediction = prediction;
    m_stats.dabsPreviewed += dabs.size();
    return drawPreview(dabs);
}

LiveStroke::Update LiveStroke::addSample(const InputSample& sample, std::int64_t nowUs) {
    Update update;
    if (!m_active || !m_target) return update;
    const Clock::time_point started = Clock::now();

    // 1. The previous guess leaves before the truth lands.
    const doc::Rect reverted = m_previewRect;
    revertPreview();

    // 2. Keep the sample, or record why not.
    const bool kept = m_sampler.add(sample);
    m_stats.samplesReceived = m_sampler.received();
    m_stats.samplesKept = m_sampler.kept();
    m_stats.samplesRejected = m_sampler.rejected();
    if (!kept) {
        update.dirty = reverted;  // the caller still has to repaint the restore
        m_stats.lastSampleMicros = microsSince(started);
        return update;
    }

    // 3. Stabilise, predict, extend the curve.
    const geom::Vec2 raw{sample.x, sample.y};
    const geom::Vec2 stabilised = m_stabiliser.push(raw);
    m_predictor.push(stabilised, sample.timeUs);
    m_builder.addPoint(stabilised, sample.pressure, m_sampler.lastSpeedPxPerS(),
                       m_sampler.pathLengthPx(), sample.tiltX, sample.tiltY);
    m_stats.lengthPx = m_builder.lengthPx();

    // 4. Burn the dabs that became final.
    const doc::Rect committed = commitStableDabs();
    update.committed = !committed.empty();

    // 5. Redraw the unstable tail and the predicted tip.
    const doc::Rect preview = rebuildPreview(nowUs);

    update.dirty = doc::unite(doc::unite(reverted, committed), preview);
    m_stats.areaReportedDirty += static_cast<std::uint64_t>(update.dirty.area());
    m_stats.lastSampleMicros = microsSince(started);
    m_stats.maxSampleMicros = std::max(m_stats.maxSampleMicros, m_stats.lastSampleMicros);
    return update;
}

LiveStroke::Update LiveStroke::finish(std::int64_t nowUs) {
    Update update;
    if (!m_active || !m_target) return update;
    const Clock::time_point started = Clock::now();

    const doc::Rect reverted = m_previewRect;
    revertPreview();
    m_builder.finish();
    const doc::Rect committed = commitStableDabs();
    update.dirty = doc::unite(reverted, committed);
    update.committed = !committed.empty();
    update.finished = true;
    m_active = false;
    m_stats.areaReportedDirty += static_cast<std::uint64_t>(update.dirty.area());
    m_stats.lastSampleMicros = microsSince(started);
    (void)nowUs;
    return update;
}

bool LiveStroke::cancel() {
    if (!m_active || !m_target) return true;
    revertPreview();
    const bool removed = m_recorder != nullptr;
    if (removed) {
        m_recorder->restore(*m_target);  // removes every committed dab of this stroke
        m_committedDabs = 0;
        m_stats.dabsCommitted = 0;
    }
    m_active = false;
    return removed;
}

}  // namespace koma::paint
