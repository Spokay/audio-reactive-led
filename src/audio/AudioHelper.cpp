//
// Created by spokay on 12/6/25.
//

#include "AudioHelper.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <memory>
#include <esp_dsp.h>

#include "AudioSampler.h"
#include "config/configuration.h"
namespace audio {

    AudioHelper::AudioHelper(const AudioSampler &audio_sampler)
        : audioSampler(audio_sampler) {}

    std::array<std::complex<float>, MIC_BUFFER_SIZE> AudioHelper::iterativeFFT(
        const std::array<std::complex<float>, MIC_BUFFER_SIZE> &inputBuffer,
        std::array<std::complex<float>, MIC_BUFFER_SIZE> &outputBuffer
    ) {
        const size_t n = inputBuffer.size();
        bitsReverseCopy(inputBuffer, outputBuffer);

        for (int s = 1; s <= std::log2(n); s++) {
            const int m = std::pow(2, s);
            const float angle = -2.0f * static_cast<float>(M_PI) / m;
            std::complex<float> omega_m(std::cos(angle), std::sin(angle));
            for (int k = 0; k < n; k += m) {
                std::complex<float> omega(1.0f, 0.0f);
                for (int j = 0; j < m / 2; j++) {
                    std::complex<float> t = omega * outputBuffer[k + j + m / 2];
                    std::complex<float> u = outputBuffer[k + j];
                    outputBuffer[k + j] = u + t;
                    outputBuffer[k + j + m / 2] = u - t;
                    omega = omega * omega_m;
                }
            }
        }
        return outputBuffer;
    }

    bool AudioHelper::initEspDspFFT() {
        // nullptr: esp-dsp allocates its twiddle table for MIC_BUFFER_SIZE points.
        return dsps_fft2r_init_fc32(nullptr, MIC_BUFFER_SIZE) == ESP_OK;
    }

    void AudioHelper::espDspFFT(
        const std::array<std::complex<float>, MIC_BUFFER_SIZE> &inputBuffer,
        std::array<std::complex<float>, MIC_BUFFER_SIZE> &outputBuffer
    ) {
        outputBuffer = inputBuffer;
        // std::complex<float> is guaranteed to be laid out as float[2] {re, im}:
        // the array is exactly the interleaved buffer esp-dsp works on in place.
        auto *data = reinterpret_cast<float *>(outputBuffer.data());
        dsps_fft2r_fc32(data, MIC_BUFFER_SIZE);
        dsps_bit_rev_fc32(data, MIC_BUFFER_SIZE);
    }

    float AudioHelper::compareFFTImplementations() {
        using Buffer = std::array<std::complex<float>, MIC_BUFFER_SIZE>;
        // Heap, not stack: 3 x 2 KB overflowed the 8 KB loopTask stack this runs on (setup()).
        const std::unique_ptr<Buffer> inputPtr(new Buffer());
        const std::unique_ptr<Buffer> customPtr(new Buffer());
        const std::unique_ptr<Buffer> espDspPtr(new Buffer());
        Buffer &input = *inputPtr;
        Buffer &custom = *customPtr;
        Buffer &espDsp = *espDspPtr;
        for (int i = 0; i < MIC_BUFFER_SIZE; i++) {
            const float t = static_cast<float>(i) / MIC_BUFFER_SIZE;
            input[i] = {
                1000.0f * std::sin(2.0f * static_cast<float>(M_PI) * 10.0f * t)
                + 300.0f * std::cos(2.0f * static_cast<float>(M_PI) * 37.0f * t) + 50.0f,
                0.0f
            };
        }

        iterativeFFT(input, custom);
        espDspFFT(input, espDsp);

        float maxDiff = 0.0f;
        float peak = 0.0f;
        for (int i = 0; i < MIC_BUFFER_SIZE; i++) {
            maxDiff = std::max(maxDiff, std::abs(custom[i] - espDsp[i]));
            peak = std::max(peak, std::abs(custom[i]));
        }
        return maxDiff / peak;
    }

    void AudioHelper::bitsReverseCopy(
        const std::array<std::complex<float>, MIC_BUFFER_SIZE> &inputBuffer,
        std::array<std::complex<float>, MIC_BUFFER_SIZE> &outputBuffer
    ) {
        const int numBits = std::log2(inputBuffer.size());
        for (int i = 0; i < inputBuffer.size(); i++) {
            outputBuffer[reverseBits(i, numBits)] = inputBuffer[i];
        }
    }

    unsigned int AudioHelper::reverseBits(unsigned int n, const int numBits) {
        unsigned int ans = 0;
        for (int i = 0; i < numBits; ++i) {
            ans <<= 1;
            ans |= (n & 1);
            n >>= 1;
        }
        return ans;
    }
} // audio
