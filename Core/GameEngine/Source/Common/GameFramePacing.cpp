#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/GameFramePacing.h"

#include "Common/GameCommon.h"

GameFramePacing::GameFramePacing(FramePacerSettings& framePacerSettings) : framePacerSettings(framePacerSettings) {}

Int GameFramePacing::applyNewGame(GameMode gameMode, Int skirmishTickRate) {
    Int framesPerSecondLimit = this->framePacerSettings.getFramesPerSecondLimit();
    if (gameMode != GAME_SKIRMISH) {
        this->framePacerSettings.setLogicTimeScaleFps(LOGICFRAMES_PER_SECOND);
        this->framePacerSettings.enableLogicTimeScale(LOGICFRAMES_PER_SECOND < framesPerSecondLimit);
        return LOGICFRAMES_PER_SECOND;
    }

    const Int tickRate = skirmishTickRate > 0 ? skirmishTickRate : LOGICFRAMES_PER_SECOND;
    if (framesPerSecondLimit < tickRate) {
        this->framePacerSettings.setFramesPerSecondLimit(tickRate);
        framesPerSecondLimit = tickRate;
    }
    this->framePacerSettings.setLogicTimeScaleFps(tickRate);
    this->framePacerSettings.enableLogicTimeScale(tickRate < framesPerSecondLimit);
    return tickRate;
}

void GameFramePacing::applyClearedGame(Int framesPerSecondLimit) {
    this->framePacerSettings.setLogicTimeScaleFps(LOGICFRAMES_PER_SECOND);
    this->framePacerSettings.setFramesPerSecondLimit(framesPerSecondLimit);
    this->framePacerSettings.enableLogicTimeScale(LOGICFRAMES_PER_SECOND < framesPerSecondLimit);
}

void GameFramePacing::applyLoadedGame() {
    const Int tickRate = this->framePacerSettings.getLogicTimeScaleFps();
    const Int framesPerSecondLimit = this->framePacerSettings.getFramesPerSecondLimit();
    this->framePacerSettings.enableLogicTimeScale(tickRate < framesPerSecondLimit);
}
