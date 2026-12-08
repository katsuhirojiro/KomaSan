// Koma-San — one stroke, from the hand to the pixels (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// This is the pipeline in one object, in the order the latency budget spends it:
//
//   sample → sampler (keep everything) → stabiliser (bounded lag)
//          → predictor (bounded, suppressed at corners) → curve builder
//          → dabs → committed ink + throw-away preview → dirty rectangle
//
// The split between committed and preview is what keeps the cost per sample
// proportional to the *new* part of the stroke: final dabs are burnt once, and
// only the unstable tail plus the predicted tip are redrawn — into a rectangle
// the caller can repaint.
#pragma once

#include "doc/history.h"
#include "paint/input.h"
#include "paint/predict.h"
#include "paint/rasteriser.h"
#include "paint/sampler.h"
#include "paint/stabilise.h"
#include "paint/stroke.h"
#include "paint/tools.h"

#include <cstdint>
#include <vector>

namespace koma::paint {

class LiveStroke {
public:
    struct Stats {
        std::size_t samplesReceived = 0;
        std::size_t samplesKept = 0;
        std::size_t samplesRejected = 0;
        std::size_t dabsCommitted = 0;
        std::size_t dabsPreviewed = 0;
        std::uint64_t areaReportedDirty = 0;  //!< sum of reported rectangles, px
        float lengthPx = 0.0f;
        std::uint32_t predictionsAccepted = 0;
        std::uint32_t predictionsSuppressed = 0;
        double lastSampleMicros = 0.0;
        double maxSampleMicros = 0.0;
    };

    struct Update {
        doc::Rect dirty{};      //!< what to repaint; empty means nothing changed
        bool committed = false; //!< a final dab entered the layer
        bool finished = false;
    };

    //! Starts a stroke on `target`. `colour` is the paint colour (ignored by an
    //! eraser, which removes coverage instead). The recorder, when given,
    //! captures before-states for undo and for `cancel()`.
    bool begin(doc::RasterImage& target, const BrushSpec& spec, const InputSample& sample,
               doc::Rgba colour, doc::TileRecorder* recorder = nullptr);

    //! Feeds one pointer sample. `nowUs` is the clock the platform will display
    //! at (not the sample's own timestamp), which is what prediction extends to.
    Update addSample(const InputSample& sample, std::int64_t nowUs);

    //! Ends the stroke: the tail is committed and the preview removed.
    Update finish(std::int64_t nowUs);

    //! Pointer cancelled: the preview is removed and every committed dab of this
    //! stroke is undone through the recorder passed to `begin`.
    //! Returns false when there was no recorder, i.e. when the ink could not be
    //! removed - the caller must then not treat the page as unchanged. The
    //! stroke is deactivated either way.
    bool cancel();

    bool active() const { return m_active; }
    const Stats& stats() const { return m_stats; }
    const BrushSpec& spec() const { return m_spec; }
    const StrokeBuilder& builder() const { return m_builder; }

    //! Preview dabs currently on screen (tail + predicted tip). Tests use this
    //! to prove prediction is bounded and discarded.
    const std::vector<Dab>& previewDabs() const { return m_previewDabs; }
    doc::Rect previewRect() const { return m_previewRect; }
    Prediction lastPrediction() const { return m_lastPrediction; }

private:
    void revertPreview();
    doc::Rect commitStableDabs();
    doc::Rect rebuildPreview(std::int64_t nowUs);
    //! Stamps and composites a preview dab list, saving what it covered.
    doc::Rect drawPreview(const std::vector<Dab>& dabs);

    doc::RasterImage* m_target = nullptr;
    doc::TileRecorder* m_recorder = nullptr;
    doc::Rgba m_colour{};
    BrushSpec m_spec;
    StrokeSampler m_sampler;
    Stabiliser m_stabiliser;
    Predictor m_predictor;
    StrokeBuilder m_builder;
    StrokeMask m_mask;
    doc::RasterImage m_previewBase;  //!< pixels under the preview, before it was drawn
    doc::Rect m_previewRect;
    std::vector<Dab> m_previewDabs;
    Prediction m_lastPrediction;
    std::size_t m_committedDabs = 0;
    bool m_active = false;
    Stats m_stats;
};

}  // namespace koma::paint
