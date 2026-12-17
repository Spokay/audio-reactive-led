//
// Created by spokay on 1/13/26.
//


#include "CommandStateMachine.h"
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>

#include "fastled_delay.h"


namespace state {

    CommandStateMachine::CommandStateMachine(
            const RuntimeContextHolder &runtimeConfig
    ) : runtimeContextHolder(runtimeConfig){}

    Command CommandStateMachine::listenCommand() {
        // Here check for bluetooth or wifi signal
        auto *pServer = BLEDevice::createServer();
        auto *pService = pServer->createService(BLEUUID("12345678-1234-5678-1234-56789abcdef0"));
        auto *pCharacteristic = pService->createCharacteristic(
            BLEUUID("12345678-1234-5678-1234-56789abcdef1"),
            BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE
        );
        return NO_COMMAND;
    }

    void CommandStateMachine::processCommand(const Command &command) {
        switch (command) {
            case NO_COMMAND: break;
            case EXIT: {
                std::exit(1);
            }
            case PAUSE: {
                this->runtimeContextHolder.setRuntimeMode(PAUSED);
                break;
            }
            case RESUME: {
                this->runtimeContextHolder.setRuntimeMode(UNPAUSED);
                break;
            }
            case RGB_INVERT_COLOR: {
                this->invertRGBColor();
                break;
            }
        }
    }

    void invertRGBColor() {

    }
}
