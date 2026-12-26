#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/FramePacerSettingsImpl.h"

#include "Common/FramePacer.h"

FramePacerSettingsImpl::FramePacerSettingsImpl(FramePacer& framePacer) : framePacer(framePacer) {}

Int FramePacerSettingsImpl::getFramesPerSecondLimit() const {
    return this->framePacer.getFramesPerSecondLimit();
}

void FramePacerSettingsImpl::setFramesPerSecondLimit(Int framesPerSecond) {
    this->framePacer.setFramesPerSecondLimit(framesPerSecond);
}

Int FramePacerSettingsImpl::getLogicTimeScaleFps() const {
    return this->framePacer.getLogicTimeScaleFps();
}

void FramePacerSettingsImpl::setLogicTimeScaleFps(Int framesPerSecond) {
    this->framePacer.setLogicTimeScaleFps(framesPerSecond);
}

void FramePacerSettingsImpl::enableLogicTimeScale(bool enable) {
    this->framePacer.enableLogicTimeScale(enable);
}
