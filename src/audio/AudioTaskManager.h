//
// Created by spokay on 12/7/25.
//

#ifndef AUDIO_REACTIVE_LED_STATEMACHINE_H
#define AUDIO_REACTIVE_LED_STATEMACHINE_H

#include <array>
#include <atomic>
#include <complex>
#include <cstdint>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "crgb.h"
#include "audio/AudioHelper.h"
#include "config/configuration.h"
#include "led/LEDHelper.h"
#include "../state/PerformanceMonitor.h"

namespace state {
        using RawFrame = std::array<uint16_t, MIC_BUFFER_SIZE>;

        class AudioTaskManager {
        public:
                AudioTaskManager(
                    const audio::AudioHelper &audioHelper,
                    const led::LEDHelper &ledHelper
                );

                void init();
                void launchTasks();

        private:
                /* Helpers */
                audio::AudioHelper audioHelper;
                led::LEDHelper ledHelper;
                PerformanceMonitor performanceMonitor;

                /* FreeRTOS primitives */
                // Both are 1-slot mailboxes written with xQueueOverwrite: the reader always gets the latest.
                QueueHandle_t frameQueue = nullptr;      // sampler -> fft, raw frame
                QueueHandle_t spectrumMailbox = nullptr; // fft -> led, 32 column values

                std::atomic<uint32_t> droppedFrames{0};  // frames overwritten before the FFT read them
                std::atomic<uint32_t> adcOverflows{0};   // DMA ring buffer overflows (sampler too slow)
                // Written by the sampler (core 0), read by the stats print (core 1): atomics, no lock.
                std::atomic<uint32_t> samplerFrameTimeUs{0};
                std::atomic<uint32_t> samplerFrameCount{0};

                /* FFT task working buffers (members: kept off the task stack) */
                std::array<std::complex<float>, MIC_BUFFER_SIZE> processingBuffer;
                std::array<std::complex<float>, MIC_BUFFER_SIZE> outputBuffer;

                CRGB leds[NUM_LEDS];

                static void samplerTask(void *self);
                static void fftTask(void *self);
                static void ledTask(void *self);

                [[noreturn]] void runSampler();
                [[noreturn]] void runFFT();
                [[noreturn]] void runLED();

                void publishFrame(const RawFrame &frame, uint32_t &frameStartUs);
                void prepareBufferForFFT(const RawFrame &frame);
        };
} // state

#endif //AUDIO_REACTIVE_LED_STATEMACHINE_H
