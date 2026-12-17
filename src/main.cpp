#include <Arduino.h>

#include "state/RuntimeContextHolder.h"
#include "state/AudioStateMachine.h"
#include "state/CommandStateMachine.h"

auto *runtimeContextHolder = new state::RuntimeContextHolder();
auto *audioSampler = new audio::AudioSampler();
auto *audioHelper = new audio::AudioHelper(*audioSampler);
auto *ledHelper = new led::LEDHelper();
auto *commandStateMachine = new state::CommandStateMachine(*runtimeContextHolder);
auto *audioStateMachine = new state::AudioStateMachine(*audioHelper, *ledHelper);

void setup() {
    Serial.begin(115200);
    delay(1000);

    Serial.println("Starting audio-reactive LED matrix...");

    Serial.println("Initializing state machine");
    audioStateMachine->init();

    Serial.println("Initialization complete!");
}

void loop() {

    const state::Command command = state::CommandStateMachine::listenCommand();
    commandStateMachine->processCommand(command);

    if (runtimeContextHolder->getRuntimeMode() == state::PAUSED) {
        // Économise du CPU
        delay(100);
        return;
    }

    const state::AudioState currentState = audioStateMachine->getCurrentState();
    audioStateMachine->processState(currentState);
}