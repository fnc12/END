#pragma once

#include "Lib/BaseType.h"

// The settings of the frame pacer (FramePacer) that a game's start, end and load set: the render frames per second
// limit and the logic time scale (the simulation tick rate). Client timing only: nothing here is game logic state, so
// replays and CRCs do not depend on it.
class FramePacerSettings {
  public:
    virtual ~FramePacerSettings() = default;

    // The render frames per second limit (FramePacer::getFramesPerSecondLimit).
    virtual Int getFramesPerSecondLimit() const = 0;

    // Sets the render frames per second limit (FramePacer::setFramesPerSecondLimit).
    virtual void setFramesPerSecondLimit(Int framesPerSecond) = 0;

    // The logic time scale: logic frames per second while the scale is on (FramePacer::getLogicTimeScaleFps).
    virtual Int getLogicTimeScaleFps() const = 0;

    // Sets the logic time scale (FramePacer::setLogicTimeScaleFps).
    virtual void setLogicTimeScaleFps(Int framesPerSecond) = 0;

    // Turns the logic time scale on or off (FramePacer::enableLogicTimeScale). Off, the logic steps once per render
    // frame; a network game always steps at the network's frame rate.
    virtual void enableLogicTimeScale(bool enable) = 0;
};
