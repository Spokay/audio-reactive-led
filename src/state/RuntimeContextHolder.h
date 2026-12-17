//
// Created by spokay on 1/16/26.
//

#ifndef AUDIO_REACTIVE_LED_RUNTIMECONFIG_H
#define AUDIO_REACTIVE_LED_RUNTIMECONFIG_H


namespace state {
    enum RgbMode {
        CLASSIC,
        INVERTED
    };
    enum RuntimeMode {
        PAUSED,
        UNPAUSED
    };

    class RuntimeContextHolder{
    public:
        void setRgbMode(const RgbMode &newValue);
        RgbMode getRgbMode() const;

        void setRuntimeMode(const RuntimeMode &newValue);
        RuntimeMode getRuntimeMode() const;
    private:
        RgbMode rgbMode = CLASSIC;
        RuntimeMode runtimeMode = UNPAUSED;
    };
}


#endif //AUDIO_REACTIVE_LED_RUNTIMECONFIG_H