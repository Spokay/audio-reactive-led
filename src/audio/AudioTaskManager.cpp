//
// Created by spokay on 12/7/25.
//

#include "AudioTaskManager.h"
#include <Arduino.h>
#include "audio/SignalProcessor.h"
#include <esp32-hal-adc.h>
#include <driver/adc.h>
#include <soc/soc_caps.h>
#include "FastLED.h"

namespace state {
    namespace {
        // One frame of DMA output: SOC_ADC_DIGI_RESULT_BYTES (2) bytes per conversion on the ESP32.
        constexpr uint32_t ADC_FRAME_BYTES = MIC_BUFFER_SIZE * SOC_ADC_DIGI_RESULT_BYTES;
        constexpr uint32_t ADC_RING_FRAMES = 4;
        constexpr uint32_t ADC_CONV_LIMIT_NUM = 250; // ESP32 requires the conversion limit enabled

        constexpr uint32_t SAMPLER_STACK = 4096;
        constexpr uint32_t FFT_STACK = 8192; // Serial.printf is stack hungry
        constexpr uint32_t LED_STACK = 4096;

        constexpr UBaseType_t SAMPLER_PRIORITY = 3;
        constexpr UBaseType_t FFT_PRIORITY = 2;
        constexpr UBaseType_t LED_PRIORITY = 1;

        constexpr BaseType_t SAMPLER_CORE = 0;
        constexpr BaseType_t PROCESSING_CORE = 1;

        constexpr uint32_t STATS_PRINT_PERIOD_MS = 1000;

        constexpr float FFT_SELF_CHECK_TOLERANCE = 1e-3f;

        [[noreturn]] void halt(const char *reason) {
            Serial.println(reason);
            for (;;) vTaskDelay(portMAX_DELAY);
        }

#ifndef SIMULATED_AUDIO
        // Continuous mode: the ADC digital controller samples at a fixed hardware rate and the DMA
        // writes the results to RAM; the driver's ISR wakes the reader once per frame.
        void startContinuousAdc(const uint8_t channel) {
            adc_digi_init_config_t initConfig{};
            initConfig.max_store_buf_size = ADC_FRAME_BYTES * ADC_RING_FRAMES;
            initConfig.conv_num_each_intr = ADC_FRAME_BYTES;
            initConfig.adc1_chan_mask = BIT(channel);
            initConfig.adc2_chan_mask = 0;
            if (adc_digi_initialize(&initConfig) != ESP_OK) {
                halt("Task manager: continuous ADC init failed, halting");
            }

            static adc_digi_pattern_config_t pattern{};
            pattern.atten = ADC_ATTEN_DB_12;
            pattern.channel = channel;
            pattern.unit = 0; // ADC1 (ADC2 has no DMA mode on the ESP32)
            pattern.bit_width = SOC_ADC_DIGI_MAX_BITWIDTH;

            adc_digi_configuration_t config{};
            config.conv_limit_en = true;
            config.conv_limit_num = ADC_CONV_LIMIT_NUM;
            config.pattern_num = 1;
            config.adc_pattern = &pattern;
            config.sample_freq_hz = ADC_SAMPLE_RATE_HZ;
            config.conv_mode = ADC_CONV_SINGLE_UNIT_1;
            config.format = ADC_DIGI_OUTPUT_FORMAT_TYPE1;
            if (adc_digi_controller_configure(&config) != ESP_OK || adc_digi_start() != ESP_OK) {
                halt("Task manager: continuous ADC start failed, halting");
            }
        }
#endif
    }

    AudioTaskManager::AudioTaskManager(
        const audio::AudioHelper &audioHelper,
        const led::LEDHelper &ledHelper
    ) : audioHelper(audioHelper), ledHelper(ledHelper) {}

    void AudioTaskManager::init() {
        Serial.println("Task manager: Initializing LEDS");
        CFastLED::addLeds<LED_TYPE, LED_PIN, COLOR_ORDER>(leds, NUM_LEDS);
        FastLED.setBrightness(START_BRIGHTNESS);
        FastLED.clear();
        FastLED.show();

        Serial.println("Task manager: Initializing Microphone Input");
        pinMode(MIC_PIN, INPUT);
        analogReadResolution(12);
        analogSetAttenuation(ADC_11db);

        Serial.println("Task manager: Calibrating DC offset");
        audio::SignalProcessor::calibrateDCOffset();

        Serial.println("Task manager: Initializing esp-dsp FFT");
        if (!audio::AudioHelper::initEspDspFFT()) {
            halt("Task manager: esp-dsp FFT init failed, halting");
        }
        // Self-check: esp-dsp must give the same spectrum as our reference FFT.
        const float fftDifference = audio::AudioHelper::compareFFTImplementations();
        Serial.printf("Task manager: FFT self-check, max relative difference %.6f (%s)\n",
                      fftDifference, fftDifference < FFT_SELF_CHECK_TOLERANCE ? "OK" : "MISMATCH");

        Serial.println("Task manager: Creating mailboxes");
        // Length 1: required by xQueueOverwrite.
        frameQueue = xQueueCreate(1, sizeof(RawFrame));
        spectrumMailbox = xQueueCreate(1, sizeof(std::array<float, MATRIX_WIDTH>));
        if (frameQueue == nullptr || spectrumMailbox == nullptr) {
            halt("Task manager: FreeRTOS allocation failed, halting");
        }

#ifndef SIMULATED_AUDIO
        // After calibrateDCOffset(): it still uses analogRead, which must not run once DMA owns ADC1.
        Serial.println("Task manager: Starting continuous ADC");
        startContinuousAdc(static_cast<uint8_t>(digitalPinToAnalogChannel(MIC_PIN)));
#endif
    }

    void AudioTaskManager::launchTasks() {
        const BaseType_t samplerOk = xTaskCreatePinnedToCore(
            samplerTask, "sampler", SAMPLER_STACK, this, SAMPLER_PRIORITY, nullptr, SAMPLER_CORE);
        const BaseType_t fftOk = xTaskCreatePinnedToCore(
            fftTask, "fft", FFT_STACK, this, FFT_PRIORITY, nullptr, PROCESSING_CORE);
        const BaseType_t ledOk = xTaskCreatePinnedToCore(
            ledTask, "led", LED_STACK, this, LED_PRIORITY, nullptr, PROCESSING_CORE);

        if (samplerOk != pdPASS || fftOk != pdPASS || ledOk != pdPASS) {
            halt("Task manager: task creation failed, halting");
        }
    }

    // FreeRTOS takes a C function pointer: static trampolines forward to the instance.
    void AudioTaskManager::samplerTask(void *self) { static_cast<AudioTaskManager *>(self)->runSampler(); }
    void AudioTaskManager::fftTask(void *self) { static_cast<AudioTaskManager *>(self)->runFFT(); }
    void AudioTaskManager::ledTask(void *self) { static_cast<AudioTaskManager *>(self)->runLED(); }

    void AudioTaskManager::publishFrame(const RawFrame &frame, uint32_t &frameStartUs) {
        const uint32_t nowUs = micros();
        samplerFrameTimeUs = nowUs - frameStartUs;
        frameStartUs = nowUs;
        ++samplerFrameCount;

        // Latest wins: replace a frame the FFT has not taken yet instead of dropping the new one.
        // Stat only: the FFT may take the frame between this check and the overwrite.
        if (uxQueueMessagesWaiting(frameQueue) > 0) {
            ++droppedFrames;
        }
        xQueueOverwrite(frameQueue, &frame);
    }

#ifdef SIMULATED_AUDIO
    void AudioTaskManager::runSampler() {
        // Wokwi has no audio source on the ADC (nor continuous mode): feed the synthetic signal instead.
        audio::AudioSampler simulatedSource;
        RawFrame frame;
        uint32_t frameStartUs = micros();
        for (;;) {
            for (auto &sample : frame) {
                sample = simulatedSource.generateSample();
            }
            publishFrame(frame, frameStartUs);

            // Lets IDLE0 run, otherwise the task watchdog resets the chip.
            vTaskDelay(1);
        }
    }
#else
    void AudioTaskManager::runSampler() {
        const auto channel = static_cast<uint8_t>(digitalPinToAnalogChannel(MIC_PIN));
        std::array<uint8_t, ADC_FRAME_BYTES> dmaBytes{};
        RawFrame frame;
        size_t filled = 0;
        uint32_t frameStartUs = micros();
        for (;;) {
            uint32_t bytesRead = 0;
            // Blocks (0% CPU) until the DMA has delivered data: no vTaskDelay needed for the watchdog.
            const esp_err_t err = adc_digi_read_bytes(dmaBytes.data(), dmaBytes.size(), &bytesRead, ADC_MAX_DELAY);
            if (err == ESP_ERR_INVALID_STATE) {
                // Ring buffer overflowed: samples were lost, the partial frame is no longer continuous.
                ++adcOverflows;
                filled = 0;
            } else if (err != ESP_OK) {
                continue;
            }

            for (uint32_t i = 0; i + SOC_ADC_DIGI_RESULT_BYTES <= bytesRead; i += SOC_ADC_DIGI_RESULT_BYTES) {
                const auto *result = reinterpret_cast<const adc_digi_output_data_t *>(&dmaBytes[i]);
                if (result->type1.channel != channel) {
                    continue;
                }
                frame[filled++] = result->type1.data;
                if (filled == MIC_BUFFER_SIZE) {
                    publishFrame(frame, frameStartUs);
                    filled = 0;
                }
            }
        }
    }
#endif

    void AudioTaskManager::prepareBufferForFFT(const RawFrame &frame) {
        const float dcOffset = audio::SignalProcessor::getDCOffset();
        for (int i = 0; i < MIC_BUFFER_SIZE; i++) {
            processingBuffer[i] = {frame[i] - dcOffset, 0.0f};
        }
        audio::SignalProcessor::applyHammingWindow(processingBuffer);
    }

    void AudioTaskManager::runFFT() {
        RawFrame frame;
        uint32_t lastStatsPrintMs = 0;
        uint32_t lastSamplerFrameCount = 0;
        for (;;) {
            xQueueReceive(frameQueue, &frame, portMAX_DELAY);

            performanceMonitor.startFFTTimer();
            prepareBufferForFFT(frame);
#ifdef USE_CUSTOM_FFT
            audio::AudioHelper::iterativeFFT(processingBuffer, outputBuffer);
#else
            audio::AudioHelper::espDspFFT(processingBuffer, outputBuffer);
#endif
            audio::SignalProcessor::removeDCComponent(outputBuffer);
            const std::array<float, MATRIX_WIDTH> columnsValues =
                led::LEDHelper::mapFrequenciesToColumnsMagnitudes(outputBuffer);
            performanceMonitor.stopFFTTimer();

            // Mailbox: the copy is done by the kernel, so no mutex; an unread spectrum is simply replaced.
            xQueueOverwrite(spectrumMailbox, &columnsValues);

            // Serial at 115200 baud is slow and blocking: print stats once per second, not per frame.
            const uint32_t nowMs = millis();
            const uint32_t elapsedMs = nowMs - lastStatsPrintMs;
            if (elapsedMs >= STATS_PRINT_PERIOD_MS) {
                const uint32_t frameCount = samplerFrameCount.load();
                Serial.printf("Sampler: %lu us/frame, %lu frames/s\n",
                              static_cast<unsigned long>(samplerFrameTimeUs.load()),
                              static_cast<unsigned long>((frameCount - lastSamplerFrameCount) * 1000UL / elapsedMs));
                lastSamplerFrameCount = frameCount;
                lastStatsPrintMs = nowMs;
                performanceMonitor.printFFTTime();
                Serial.printf("Dropped frames: %lu, ADC overflows: %lu\n",
                              static_cast<unsigned long>(droppedFrames.load()),
                              static_cast<unsigned long>(adcOverflows.load()));
            }
        }
    }

    void AudioTaskManager::runLED() {
        std::array<float, MATRIX_WIDTH> columnsValues{};
        for (;;) {
            // Receive empties the mailbox: the LED task sleeps until the next spectrum.
            xQueueReceive(spectrumMailbox, &columnsValues, portMAX_DELAY);

            FastLED.clear();
            led::LEDHelper::updateLED(columnsValues, leds);
            FastLED.show();
        }
    }
} // state
