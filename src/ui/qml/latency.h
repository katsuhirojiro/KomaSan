// Koma-San — two different times, measured separately.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The brief asks for processing time and input-to-display latency to be recorded
// apart, and they are genuinely different problems: processing is how long the
// application spends turning a sample into dabs (a code problem), latency is how
// long the pixels take to appear after the hand moved (a code *and* compositor *
// platform* problem). Reporting one number for both hides which of them is bad,
// so this records both and never mixes them:
//
//   * `noteArrival` / `notePainted` — when a sample arrived and when the frame
//     containing it finished painting;
//   * `noteProcessing` — the cost of the sample's own pipeline call.
//
// What this still cannot measure is photons leaving the panel. That needs a
// high-speed camera and the Redmi Pad SE; see docs/architecture/20 §7.
#pragma once

#include <cstdint>
#include <mutex>
#include <vector>

namespace koma::ui {

class LatencyRecorder {
public:
    struct Stats {
        int count = 0;
        double lastMs = 0.0;
        double meanMs = 0.0;
        double p50Ms = 0.0;
        double p95Ms = 0.0;
        double maxMs = 0.0;
    };

    //! The first sample that has not been painted yet owns the pending slot. A
    //! later sample does not reset it: the oldest waiting sample is the one a
    //! person sees lag.
    void noteArrival(std::int64_t arrivalUs);
    //! Closes the pending sample at `paintUs`. Does nothing if nothing is pending,
    //! so an idle repaint (a pan, a layer toggle) cannot invent a latency figure.
    void notePainted(std::int64_t paintUs);
    void noteProcessing(double milliseconds);
    void reset();

    Stats inputToPaint() const;
    Stats processing() const;
    bool pending() const;

private:
    static Stats summarise(const std::vector<double>& samples);

    mutable std::mutex m_mutex;
    bool m_pending = false;
    std::int64_t m_pendingUs = 0;
    std::vector<double> m_latencyMs;
    std::vector<double> m_processingMs;
    double m_lastLatencyMs = 0.0;
    double m_lastProcessingMs = 0.0;
};

}  // namespace koma::ui
