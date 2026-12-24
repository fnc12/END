/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Common/AsciiString.h"
#include "Common/TestMap.h"
#include "Common/GameType.h"
#include "Common/TestMapProjectileSighting.h"
#include "Common/TestMapSettings.h"

class CommandButton;
class Object;
struct Coord2D;

// -testMap (Common/TestMap.h): the game's test map run.
class TestMapImpl final : public TestMap {
  public:
    // A test map run of these settings (a copy of the command line's: the run changes its map). The engine makes it
    // when the command line asks for a test map (GameEngine::testMap).
    explicit TestMapImpl(const TestMapSettings& testMapSettings);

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

  private:
    // -testMapSaveFrame: saves the game, loads the save at once and
    // prints "TEST_MAP save_load ..." with the logic CRC before and after; FALSE when either failed.
    // The line also gives the END version the save names (end_version=, empty for
    // a save of a build before END 0.1.0); with -testMapLoadFile that save is loaded and nothing is saved.
    Bool saveAndLoad() const;

    // The frames of the headless game; FALSE when the map load failed the way a malformed map.ini does.
    Bool runFrames(UnsignedInt frames);

    // -testMapRallyPoint "name,x,y,frame": its parts, and the frame it is set at.
    std::vector<std::string> rallyPointFields() const;
    UnsignedInt rallyPointFrame() const;
    // -testMapRallyPoint: the message a click on the ground sends, and the result.
    void sendRallyPoint() const;
    void printRallyPoint() const;

    // -testMapBuild: the orders of this frame, sent as a click on a build button.
    void sendBuildOrders(UnsignedInt frame) const;
    // -testMapBuild's "dozer,button,frame,x,y": a structure built where a click puts it.
    void
    sendConstructionOrder(UnsignedInt frame, Object* dozer, const CommandButton* button, const Coord2D& where) const;
    // -testMapBuild's "producer,button,frame" of a player upgrade's button: its research queued as a click queues it.
    void sendUpgradeOrder(UnsignedInt frame, Object& producer, const CommandButton& upgradeButton) const;
    void lookAtObjects(UnsignedInt frame) const;
    // -testMapCameraAt: the camera moves of this frame; -testMapRoads: the counts.
    void moveCamera(UnsignedInt frame) const;
    void printRoads(UnsignedInt frame);
    // -testMapAttack, -testMapAttackGround: the orders of this frame, sent as a click;
    // -testMapShots: the shots fired since the last frame.
    void sendAttackOrders(UnsignedInt frame) const;
    void sendSelectAndMoveOrders(UnsignedInt frame) const;
    void printShots(UnsignedInt frame);
    // -testMapProjectiles: where each listed projectile is, and where it ended.
    void printProjectiles(UnsignedInt frame);
    // -testMapTrackObjects: where each listed object is at this frame.
    void printTrackedObjects(UnsignedInt frame) const;
    // -testMapAnimations, and the animations of an object of -testMapListObjects.
    void printAnimations(std::string_view animationNames) const;
    // -testMapKill: the kills of this frame.
    void sendKills(UnsignedInt frame) const;
    // -testMapCrcLog <first>-<last>: whether this frame is in the range.
    Bool isCrcLogFrame(UnsignedInt frame) const;
    // After a logic frame: -testMapCrcLog's and -testMapCrcTrace's lines. Read only.
    void printFrameCrc() const;
    // -testMapFollow: the follow key pressed at this frame, and the followed object when it changed.
    void pressFollowKey(UnsignedInt frame);

    TestMapSettings testMapSettings;
    Bool testPlay = FALSE;
    UnsignedInt ordersFrame = ~0u;  // the logic frame whose orders were sent (one pass per frame)
    Int startObjectsLocal = 0;
    Int startObjects = 0;
    Int startObjectsSkipped = 0;
    Int loadedObjects = 0;  // the objects right after the map load (-headless)
    // -testMapRoads: the counts last printed (-1: none yet).
    Int printedRoadSegments = -1;
    Int printedMisplacedRoadSegments = -1;
    // -testMapShots: each listed object's weapon slot's last shot frame, by object id and slot.
    std::map<std::pair<UnsignedInt, Int>, UnsignedInt> lastShotFrames;
    // -testMapProjectiles: the listed projectiles seen at the previous logic frame, by object id.
    std::map<UnsignedInt, TestMapProjectileSighting> projectileSightings;
    // -testMapFollow: the followed object last printed.
    ObjectID printedFollowedObjectId = INVALID_ID;
};
