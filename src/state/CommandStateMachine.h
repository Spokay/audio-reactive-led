//
// Created by spokay on 1/13/26.
//

#ifndef AUDIO_REACTIVE_LED_COMMANDSTATEMACHINE_H
#define AUDIO_REACTIVE_LED_COMMANDSTATEMACHINE_H

#include "CommandStateMachine.h"

#include <cstdlib>

#include "RuntimeContextHolder.h"

namespace state {
    enum Command{
        NO_COMMAND,
        EXIT,
        PAUSE,
        RESUME,
        RGB_INVERT_COLOR,
    };

    class CommandStateMachine {
    public:
        explicit CommandStateMachine(
            const RuntimeContextHolder &runtimeConfig
        );

        static Command listenCommand();

        void processCommand(const Command &command);

    private:
        void invertRGBColor();

        RuntimeContextHolder runtimeContextHolder;
    };
}


#endif //AUDIO_REACTIVE_LED_COMMANDSTATEMACHINE_H