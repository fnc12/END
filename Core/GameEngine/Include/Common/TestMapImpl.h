/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

#include "Common/TestMap.h"
#include "Common/TestMapAIDifficulties.h"
#include "Common/TestMapAnimationReport.h"
#include "Common/TestMapAudioEventReport.h"
#include "Common/TestMapAttackOrders.h"
#include "Common/TestMapBuildOrders.h"
#include "Common/TestMapCameraOrders.h"
#include "Common/TestMapCameraReport.h"
#include "Common/TestMapCanMakeName.h"
#include "Common/TestMapCellReport.h"
#include "Common/TestMapDeathLog.h"
#include "Common/TestMapFollowKey.h"
#include "Common/TestMapFrameCrcReport.h"
#include "Common/TestMapGameStarter.h"
#include "Common/TestMapGameStateReport.h"
#include "Common/TestMapGuardOrders.h"
#include "Common/TestMapKillOrders.h"
#include "Common/TestMapPurchaseScienceOrders.h"
#include "Common/TestMapListParser.h"
#include "Common/TestMapMusicScriptReport.h"
#include "Common/TestMapObjectListReport.h"
#include "Common/TestMapObjectReport.h"
#include "Common/TestMapPlayerName.h"
#include "Common/TestMapPlayerReport.h"
#include "Common/TestMapProjectileReport.h"
#include "Common/TestMapRallyPoint.h"
#include "Common/TestMapResultReport.h"
#include "Common/TestMapRoadReport.h"
#include "Common/TestMapSaveLoadCheck.h"
#include "Common/TestMapSelectAndMoveOrders.h"
#include "Common/TestMapSettings.h"
#include "Common/TestMapShotReport.h"
#include "Common/TestMapTrackedObjectReport.h"

// -testMap (Common/TestMap.h): the game's test map run. It starts the map, runs the headless frames and calls, at each
// frame and after the last one, the parts that send the settings' orders and print the TEST_MAP lines (one class each).
class TestMapImpl final : public TestMap {
  public:
    // A test map run of these settings (a copy of the command line's: the run changes its map). The engine makes it
    // when the command line asks for a test map (GameEngine::testMap).
    explicit TestMapImpl(const TestMapSettings& testMapSettings);

    // Its parts keep references to each other: a copy would point into the original.
    TestMapImpl(const TestMapImpl&) = delete;
    TestMapImpl& operator=(const TestMapImpl&) = delete;

    // Whether the map is still to be started (FALSE once started).
    Bool isRequested() const override;

    // Whether this game was started by -testMap (the editor's test
    // play): END trigger runtime errors are also shown on screen then (END-TRIGGERS-DESIGN.md 10.3).
    Bool isTestPlay() const override;

    // Queues the new game: through TheMessageStream when the client runs, straight to
    // TheCommandList in -headless mode (the message stream is not processed there).
    // Returns FALSE (and prints why) when the map cannot be started.
    Bool start(Bool toCommandList);

    // -headless: starts the map, runs the frames and returns the exit code.
    Int runHeadless() override;

    // Called by the client once the intro is over (like -loadsave and -loadreplay).
    void startQueued() override;

    // Once per logic frame of a -testMap game, headless or windowed, before the
    // client's update: the orders of -testMapBuild and the camera of -testMapLookAt due at this frame.
    void updateOrders() override;

    // A map object owned by a start position was given to `team`
    // (null: nobody starts there, it was left out). Counted for the -headless result line.
    void noteStartPositionObject(const Team* team) override;

    // The local player's starting camera: its "TEST_MAP starting_camera" line, in a game this test map started that
    // prints the player lines.
    void noteStartingCamera(std::string_view waypointName) override;

    // An object died: its -testMapDeathLog line, in a game this test map started.
    void noteObjectDied(const Object& object, const DamageInfo& damageInfo) override;

    void noteObjectContents(UnsignedInt count) override;

    void noteObjectContentsRefused(const Object& containerObject, std::string_view reason) override;

  private:
    // The frames of the headless game; FALSE when the map load failed the way a malformed map.ini does.
    Bool runFrames(UnsignedInt frames);

    // Whether the player lines are printed: with -testMapResult, -testMapDeathLog or -testMapTeam (they name the
    // players those lines give).
    Bool reportsPlayers() const;

    // A skirmish whose local player is to own objects at the start: not when the map's slot rules give the local
    // player's slot no starting objects (GameNetwork/GameStartSlotRules.h).
    bool expectsLocalObjects() const;

    TestMapSettings testMapSettings;
    Bool testPlay = FALSE;
    UnsignedInt ordersFrame = ~0u;  // the logic frame whose orders were sent (one pass per frame)
    Int startObjectsLocal = 0;
    Int startObjects = 0;
    Int startObjectsSkipped = 0;
    // The objects map objects' objectContents put inside them, and the lists refused (noteObjectContents...).
    UnsignedInt objectContents = 0;
    UnsignedInt objectContentsRefused = 0;
    Int loadedObjects = 0;  // the objects right after the map load (-headless)

    // Shared by the parts below (pure, no state).
    TestMapListParser testMapListParser;
    TestMapCanMakeName testMapCanMakeName;
    TestMapPlayerName testMapPlayerName;
    TestMapAIDifficulties testMapAIDifficulties;

    TestMapGameStarter testMapGameStarter;
    TestMapSaveLoadCheck testMapSaveLoadCheck;
    // At each frame.
    TestMapRallyPoint testMapRallyPoint;
    TestMapBuildOrders testMapBuildOrders;
    TestMapRoadReport testMapRoadReport;
    TestMapCameraOrders testMapCameraOrders;
    TestMapCameraReport testMapCameraReport;
    TestMapAttackOrders testMapAttackOrders;
    TestMapGuardOrders testMapGuardOrders;
    TestMapSelectAndMoveOrders testMapSelectAndMoveOrders;
    TestMapKillOrders testMapKillOrders;
    TestMapPurchaseScienceOrders testMapPurchaseScienceOrders;
    TestMapFollowKey testMapFollowKey;
    TestMapShotReport testMapShotReport;
    TestMapProjectileReport testMapProjectileReport;
    TestMapTrackedObjectReport testMapTrackedObjectReport;
    TestMapFrameCrcReport testMapFrameCrcReport;
    TestMapResultReport testMapResultReport;
    // At each death.
    TestMapDeathLog testMapDeathLog;
    // Once the map has loaded.
    TestMapPlayerReport testMapPlayerReport;
    // After the last frame.
    TestMapGameStateReport testMapGameStateReport;
    TestMapCellReport testMapCellReport;
    TestMapAnimationReport testMapAnimationReport;
    TestMapAudioEventReport testMapAudioEventReport;
    TestMapObjectListReport testMapObjectListReport;
    TestMapMusicScriptReport testMapMusicScriptReport;
    TestMapObjectReport testMapObjectReport;
};
