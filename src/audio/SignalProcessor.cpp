//
// Created by spokay on 1/3/26.
//

#include "SignalProcessor.h"
#include <Arduino.h>
#include <cmath>

namespace audio {
    float SignalProcessor::dcOffset = 2048.0f;
    bool SignalProcessor::dcOffsetCalculated = false;

    void SignalProcessor::calibrateDCOffset() {
        Serial.println("Calibrating DC offset");
        float sum = 0.0;
        for (int i = 0; i < DC_OFFSET_SAMPLES; i++) {
            sum += analogRead(MIC_PIN);
            delay(1);
        }
        dcOffset = sum / DC_OFFSET_SAMPLES;
        dcOffsetCalculated = true;
        Serial.printf("DC offset calculated: %.2f\n", dcOffset);
    }

    float SignalProcessor::getDCOffset() {
        if (!dcOffsetCalculated) {
            calibrateDCOffset();
        }
        return dcOffset;
    }

    bool SignalProcessor::isDCOffsetCalculated() {
        return dcOffsetCalculated;
    }

    void SignalProcessor::applyHammingWindow(
        std::array<std::complex<float>, MIC_BUFFER_SIZE> &buffer
    ) {
        // The window never changes: compute it once instead of 256 cos() per frame.
        static const std::array<float, MIC_BUFFER_SIZE> window = [] {
            std::array<float, MIC_BUFFER_SIZE> w{};
            for (int i = 0; i < MIC_BUFFER_SIZE; i++) {
                w[i] = 0.54f - 0.46f * std::cos(2.0f * static_cast<float>(M_PI) * i / (MIC_BUFFER_SIZE - 1));
            }
            return w;
        }();
        for (int i = 0; i < MIC_BUFFER_SIZE; i++) {
            buffer[i] *= window[i];
        }
    }

    void SignalProcessor::removeDCComponent(
        std::array<std::complex<float>, MIC_BUFFER_SIZE> &fftOutput
    ) {
        // Delete DC and low frequency
        fftOutput[0] = {0.0f, 0.0f};  // DC component
        fftOutput[1] = {0.0f, 0.0f};  // Very low frequency
    }
} // audio