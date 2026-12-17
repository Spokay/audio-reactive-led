//
// Created by spokay on 1/3/26.
//

#include "MagnitudeFilter.h"
#include <cmath>

namespace led {
    float MagnitudeFilter::calculateNoiseFloor(
        const std::array<float, MIC_BUFFER_SIZE / 2> &magnitudes
    ) {
        constexpr int usableBins = MIC_BUFFER_SIZE / 2;
        float noiseFloor = 0.0f;

        for (int i = MIN_FREQ_BIN; i < usableBins; ++i) {
            noiseFloor += magnitudes[i];
        }

        return noiseFloor / (usableBins - MIN_FREQ_BIN);
    }

    float MagnitudeFilter::calculateDynamicThreshold(const float noiseFloor) {
        return noiseFloor * THRESHOLD_MULTIPLIER;
    }

    bool MagnitudeFilter::isAboveThreshold(const float magnitude, const float threshold) {
        return magnitude > threshold;
    }
} // led