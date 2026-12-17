//
// Created by spokay on 1/16/26.
//


#include "RuntimeContextHolder.h"

namespace state {

    void RuntimeContextHolder::setRgbMode(const RgbMode &newValue) {
        this->rgbMode = newValue;
    }

    RgbMode RuntimeContextHolder::getRgbMode() const {
        return this->rgbMode;
    }

    void RuntimeContextHolder::setRuntimeMode(const RuntimeMode &newValue) {
        this->runtimeMode = newValue;
    }

    RuntimeMode RuntimeContextHolder::getRuntimeMode() const {
        return this->runtimeMode;
    }

}
