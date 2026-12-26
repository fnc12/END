#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "FramePacerSettingsMock.h"

Int FramePacerSettingsMock::getFramesPerSecondLimit() const {
    this->calls.push_back(GetFramesPerSecondLimitCall{});
    return this->framesPerSecondLimit;
}

void FramePacerSettingsMock::setFramesPerSecondLimit(Int framesPerSecond) {
    this->calls.push_back(SetFramesPerSecondLimitCall{framesPerSecond});
}

Int FramePacerSettingsMock::getLogicTimeScaleFps() const {
    this->calls.push_back(GetLogicTimeScaleFpsCall{});
    return this->logicTimeScaleFps;
}

void FramePacerSettingsMock::setLogicTimeScaleFps(Int framesPerSecond) {
    this->calls.push_back(SetLogicTimeScaleFpsCall{framesPerSecond});
}

void FramePacerSettingsMock::enableLogicTimeScale(bool enable) {
    this->calls.push_back(EnableLogicTimeScaleCall{enable});
}
