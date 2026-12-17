#include <Arduino.h>

#include "audio/AudioTaskManager.h"

static auto *audioSampler = new audio::AudioSampler();
static auto *audioHelper = new audio::AudioHelper(*audioSampler);
static auto *ledHelper = new led::LEDHelper();
static auto *audioStateMachine = new state::AudioTaskManager(*audioHelper, *ledHelper);

void setup() {
    Serial.begin(115200);
    delay(1000);

    Serial.println("Starting audio-reactive LED matrix...");

    Serial.println("Initializing state machine");
    audioStateMachine->init();

    Serial.println("Initialization complete!");
    audioStateMachine->launchTasks();
}

// Work runs in FreeRTOS tasks; the Arduino loop task is no longer needed.
void loop() { vTaskDelete(nullptr); }
