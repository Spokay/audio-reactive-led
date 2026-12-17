//
// Created by spokay on 12/21/25.
//

#include "AudioSampler.h"

#include <Arduino.h>
#include <array>
#include <cmath>

namespace audio {

    uint16_t AudioSampler::generateSample() {
        // One sine period sampled SAMPLE_RATE times, built once (32 KB): sinf() costs ~16 us
        // per call in Wokwi, 19 tones x 256 samples made the sampler the bottleneck.
        static const std::array<float, SAMPLE_RATE> sineTable = [] {
            constexpr float TWO_PI_F = 2.0f * static_cast<float>(PI);
            std::array<float, SAMPLE_RATE> table{};
            for (unsigned long i = 0; i < SAMPLE_RATE; i++) {
                table[i] = sinf(TWO_PI_F * static_cast<float>(i) / static_cast<float>(SAMPLE_RATE));
            }
            return table;
        }();

        sampleCount++;
        const unsigned long n = sampleCount % SAMPLE_RATE;
        // Tones are whole Hz, so (freq * n) % SAMPLE_RATE is the exact position in one sine period.
        auto tone = [n](const unsigned long freqHz) {
            return sineTable[(freqHz * n) % SAMPLE_RATE];
        };

        float signal = 0;

        // Basses (100-400 Hz) - 8 fréquences
        signal += tone(100) * 400;
        signal += tone(150) * 400;
        signal += tone(200) * 400;
        signal += tone(250) * 400;
        signal += tone(300) * 400;
        signal += tone(350) * 400;

        // Médiums bas (400-1000 Hz) - 6 fréquences
        signal += tone(500) * 350;
        signal += tone(650) * 350;
        signal += tone(800) * 350;
        signal += tone(950) * 350;

        // Médiums (1000-2000 Hz) - 5 fréquences
        signal += tone(1100) * 300;
        signal += tone(1300) * 300;
        signal += tone(1500) * 300;
        signal += tone(1700) * 300;
        signal += tone(1900) * 300;

        // Aigus (2000-4000 Hz) - 4 fréquences
        signal += tone(2200) * 250;
        signal += tone(2700) * 250;
        signal += tone(3200) * 200;
        signal += tone(3700) * 200;

        return static_cast<uint16_t>(constrain(signal + 2048, 0, 4095));
    }

} // audio