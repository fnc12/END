#pragma once

#include "Common/FramePacerSettings.h"

#include <variant>
#include <vector>

// FramePacerSettings for the tests: records every call in `calls` (the arguments copied) and answers with the values
// of its public fields. No frame pacer is touched.
class FramePacerSettingsMock final : public FramePacerSettings {
  public:
    struct GetFramesPerSecondLimitCall {
        bool operator==(const GetFramesPerSecondLimitCall&) const = default;
    };

    struct SetFramesPerSecondLimitCall {
        Int framesPerSecond = 0;

        bool operator==(const SetFramesPerSecondLimitCall&) const = default;
    };

    struct GetLogicTimeScaleFpsCall {
        bool operator==(const GetLogicTimeScaleFpsCall&) const = default;
    };

    struct SetLogicTimeScaleFpsCall {
        Int framesPerSecond = 0;

        bool operator==(const SetLogicTimeScaleFpsCall&) const = default;
    };

    struct EnableLogicTimeScaleCall {
        bool enable = false;

        bool operator==(const EnableLogicTimeScaleCall&) const = default;
    };

    using Call = std::variant<GetFramesPerSecondLimitCall,
                              SetFramesPerSecondLimitCall,
                              GetLogicTimeScaleFpsCall,
                              SetLogicTimeScaleFpsCall,
                              EnableLogicTimeScaleCall>;

    // The calls in the order they were made; the const methods (as the interface's) record too.
    mutable std::vector<Call> calls;

    // What the methods answer.
    Int framesPerSecondLimit = 60;
    Int logicTimeScaleFps = 30;

    Int getFramesPerSecondLimit() const override;
    void setFramesPerSecondLimit(Int framesPerSecond) override;
    Int getLogicTimeScaleFps() const override;
    void setLogicTimeScaleFps(Int framesPerSecond) override;
    void enableLogicTimeScale(bool enable) override;
};
