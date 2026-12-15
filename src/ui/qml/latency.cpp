// Koma-San — latency and processing-time recorder.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "latency.h"

#include <algorithm>

namespace koma::ui {

namespace {
//! Bounded history: a drawing session runs for hours and the interesting window
//! is the last thousand samples, not every sample ever.
constexpr std::size_t kMaxSamples = 1024;

void pushBounded(std::vector<double>& samples, double value) {
    if (samples.size() >= kMaxSamples) samples.erase(samples.begin());
    samples.push_back(value);
}
}  // namespace

void LatencyRecorder::noteArrival(std::int64_t arrivalUs) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_pending) return;  // the oldest waiting sample keeps the slot
    m_pending = true;
    m_pendingUs = arrivalUs;
}

void LatencyRecorder::notePainted(std::int64_t paintUs) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_pending) return;
    const std::int64_t delta = paintUs - m_pendingUs;
    m_pending = false;
    if (delta < 0) return;  // clocks that disagree are not a measurement
    m_lastLatencyMs = static_cast<double>(delta) / 1000.0;
    pushBounded(m_latencyMs, m_lastLatencyMs);
}

void LatencyRecorder::noteProcessing(double milliseconds) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (milliseconds < 0.0) return;
    m_lastProcessingMs = milliseconds;
    pushBounded(m_processingMs, milliseconds);
}

void LatencyRecorder::reset() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_pending = false;
    m_latencyMs.clear();
    m_processingMs.clear();
    m_lastLatencyMs = 0.0;
    m_lastProcessingMs = 0.0;
}

bool LatencyRecorder::pending() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_pending;
}

LatencyRecorder::Stats LatencyRecorder::summarise(const std::vector<double>& samples) {
    Stats stats;
    stats.count = static_cast<int>(samples.size());
    if (samples.empty()) return stats;
    std::vector<double> sorted = samples;
    std::sort(sorted.begin(), sorted.end());
    double sum = 0.0;
    for (double value : sorted) sum += value;
    stats.meanMs = sum / static_cast<double>(sorted.size());
    stats.lastMs = samples.back();
    stats.maxMs = sorted.back();
    const auto at = [&sorted](double quantile) {
        const double position = quantile * static_cast<double>(sorted.size() - 1);
        const std::size_t index = static_cast<std::size_t>(position + 0.5);
        return sorted[std::min(index, sorted.size() - 1)];
    };
    stats.p50Ms = at(0.50);
    stats.p95Ms = at(0.95);
    return stats;
}

LatencyRecorder::Stats LatencyRecorder::inputToPaint() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return summarise(m_latencyMs);
}

LatencyRecorder::Stats LatencyRecorder::processing() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return summarise(m_processingMs);
}

}  // namespace koma::ui
