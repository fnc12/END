#pragma once

#include "Common/FramePacerSettings.h"
#include "GameLogic/GameMode.h"

// How a game's start, end and load set the frame pacer (FramePacerSettings): the logic tick rate (the logic time
// scale) and the render frames per second limit. A skirmish steps at its configured tick rate (SkirmishTickRate /
// TickRate in Options.ini or Skirmish.ini, issue fbraz3/GeneralsX#281), every other game at the standard
// LOGICFRAMES_PER_SECOND, and the logic time scale stays on whatever the render limit, so the tick rate holds when
// the render runs faster than its limit. A network game ignores the scale and steps at the network's frame rate
// (FramePacer::getActualLogicTimeScaleFps).
class GameFramePacing {
  public:
    explicit GameFramePacing(FramePacerSettings& framePacerSettings);

    // A new game of this mode starts (MSG_NEW_GAME), after the render limit of its message was set. A skirmish takes
    // the tick rate (LOGICFRAMES_PER_SECOND when it is not positive) and raises the render limit to it when the limit
    // is lower, so the render does not starve the logic. Returns the tick rate the game steps at.
    Int applyNewGame(GameMode gameMode, Int skirmishTickRate);

    // A game's data was cleared: back to the standard tick rate and the configured render limit.
    void applyClearedGame(Int framesPerSecondLimit);

    // A saved game was loaded: the engine's reset in the load put the configured render limit back, the tick rate
    // stays the loaded game's.
    void applyLoadedGame();

  private:
    FramePacerSettings& framePacerSettings;
};
