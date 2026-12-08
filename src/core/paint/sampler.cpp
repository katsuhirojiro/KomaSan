// Koma-San — input sampling implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "paint/sampler.h"

#include <cmath>

namespace koma::paint {
namespace {
constexpr float kDuplicateEpsilonPx = 0.01f;  // 1/100 px is not movement
}

void StrokeSampler::reset() {
    m_samples.clear();
    m_received = 0;
    m_rejected = 0;
}

bool StrokeSampler::add(const InputSample& sample) {
    ++m_received;
    if (!m_samples.empty()) {
        const InputSample& last = m_samples.back();
        if (sample.timeUs < last.timeUs) {  // time must not run backwards
            ++m_rejected;
            return false;
        }
        const float dx = sample.x - last.x;
        const float dy = sample.y - last.y;
        const bool samePlace = dx * dx + dy * dy <= kDuplicateEpsilonPx * kDuplicateEpsilonPx;
        const bool samePressure = std::fabs(sample.pressure - last.pressure) < 1e-3f;
        // A duplicate carries no information *unless* the pressure changed:
        // pressing harder without moving is a real dot.
        if (sample.timeUs == last.timeUs && samePlace && samePressure) {
            ++m_rejected;
            return false;
        }
    }
    m_samples.push_back(sample);
    return true;
}

double StrokeSampler::elapsedMs() const {
    if (m_samples.size() < 2) return 0.0;
    return static_cast<double>(m_samples.back().timeUs - m_samples.front().timeUs) / 1000.0;
}

float StrokeSampler::pathLengthPx() const {
    float total = 0.0f;
    for (std::size_t i = 1; i < m_samples.size(); ++i) {
        const geom::Vec2 a{m_samples[i - 1].x, m_samples[i - 1].y};
        const geom::Vec2 b{m_samples[i].x, m_samples[i].y};
        total += geom::distance(a, b);
    }
    return total;
}

double StrokeSampler::averageSpeedPxPerS() const {
    const double ms = elapsedMs();
    if (ms <= 0.0) return 0.0;
    return pathLengthPx() / (ms / 1000.0);
}

float StrokeSampler::lastSpeedPxPerS() const {
    if (m_samples.size() < 2) return 0.0f;
    const InputSample& a = m_samples[m_samples.size() - 2];
    const InputSample& b = m_samples.back();
    const double dt = static_cast<double>(b.timeUs - a.timeUs) / 1e6;
    if (dt <= 0.0) return 0.0f;
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    return static_cast<float>(std::sqrt(dx * dx + dy * dy) / dt);
}

}  // namespace koma::paint
