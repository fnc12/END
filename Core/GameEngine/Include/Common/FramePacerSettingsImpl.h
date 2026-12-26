#pragma once

#include "Common/FramePacerSettings.h"

class FramePacer;

// The settings of the game's frame pacer, read and set at every call.
class FramePacerSettingsImpl final : public FramePacerSettings {
  public:
    explicit FramePacerSettingsImpl(FramePacer& framePacer);

    Int getFramesPerSecondLimit() const override;
    void setFramesPerSecondLimit(Int framesPerSecond) override;
    Int getLogicTimeScaleFps() const override;
    void setLogicTimeScaleFps(Int framesPerSecond) override;
    void enableLogicTimeScale(bool enable) override;

  private:
    FramePacer& framePacer;
};
