//
// Created by spokay on 1/3/26.
//

#ifndef AUDIO_REACTIVE_LED_MAGNITUDEFILTER_H
#define AUDIO_REACTIVE_LED_MAGNITUDEFILTER_H

#include <array>
#include <complex>
#include "config/configuration.h"

namespace led {
    class MagnitudeFilter {
    public:
        static float calculateNoiseFloor(
            const std::array<float, MIC_BUFFER_SIZE / 2> &magnitudes
        );

        static float calculateDynamicThreshold(float noiseFloor);

        static bool isAboveThreshold(float magnitude, float threshold);

    private:
        static constexpr float THRESHOLD_MULTIPLIER = 2.0f;
    };
} // led

#endif //AUDIO_REACTIVE_LED_MAGNITUDEFILTER_H