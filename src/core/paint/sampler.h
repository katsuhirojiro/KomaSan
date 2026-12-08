// Koma-San — input sampling (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The sampler's only job is to *keep* what the device gave it. It rejects
// samples that would corrupt time (a timestamp going backwards) and exact
// duplicates (same time, same place), and it counts both so a test or a device
// log can show that nothing else was dropped. There is no decimation here:
// throwing away movement to save time is how a stroke develops corners.
#pragma once

#include "geom/curve.h"
#include "paint/input.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace koma::paint {

class StrokeSampler {
public:
    void reset();

    //! Returns false when the sample was rejected (out of order or duplicate).
    bool add(const InputSample& sample);

    const std::vector<InputSample>& samples() const { return m_samples; }
    std::size_t received() const { return m_received; }
    std::size_t kept() const { return m_samples.size(); }
    std::size_t rejected() const { return m_rejected; }

    //! Time between the first and last kept sample.
    double elapsedMs() const;
    //! Path length of the kept samples, in document pixels.
    float pathLengthPx() const;
    //! Mean speed over the sampled path; 0 when time did not advance.
    double averageSpeedPxPerS() const;
    //! Speed between the last two kept samples, px/s (used for ink taper).
    float lastSpeedPxPerS() const;

private:
    std::vector<InputSample> m_samples;
    std::size_t m_received = 0;
    std::size_t m_rejected = 0;
};

}  // namespace koma::paint
