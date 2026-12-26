#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/GameFramePacing.h"

#include "Common/GameCommon.h"

GameFramePacing::GameFramePacing(FramePacerSettings& framePacerSettings) : framePacerSettings(framePacerSettings) {}

// The logic time scale stays on in every game: off, the logic steps once per render frame, so a render faster than
// its limit (or a tick rate equal to the limit while the render runs faster) speeds the game up. A network game steps
// at the network's frame rate whatever the scale (FramePacer::getActualLogicTimeScaleFps).
Int GameFramePacing::applyNewGame(GameMode gameMode, Int skirmishTickRate) {
    if (gameMode != GAME_SKIRMISH) {
        this->framePacerSettings.setLogicTimeScaleFps(LOGICFRAMES_PER_SECOND);
        this->framePacerSettings.enableLogicTimeScale(true);
        return LOGICFRAMES_PER_SECOND;
    }

    const Int tickRate = skirmishTickRate > 0 ? skirmishTickRate : LOGICFRAMES_PER_SECOND;
    if (this->framePacerSettings.getFramesPerSecondLimit() < tickRate) {
        this->framePacerSettings.setFramesPerSecondLimit(tickRate);
    }
    this->framePacerSettings.setLogicTimeScaleFps(tickRate);
    this->framePacerSettings.enableLogicTimeScale(true);
    return tickRate;
}

void GameFramePacing::applyClearedGame(Int framesPerSecondLimit) {
    this->framePacerSettings.setLogicTimeScaleFps(LOGICFRAMES_PER_SECOND);
    this->framePacerSettings.setFramesPerSecondLimit(framesPerSecondLimit);
    this->framePacerSettings.enableLogicTimeScale(true);
}

void GameFramePacing::applyLoadedGame() {
    this->framePacerSettings.enableLogicTimeScale(true);
}
