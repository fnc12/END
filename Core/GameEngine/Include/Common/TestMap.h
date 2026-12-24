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
#include "Common/GameType.h"
#include "Common/TestMapProjectileSighting.h"
#include "Common/TestMapSettings.h"

class CommandButton;
class Object;
class Team;
struct Coord2D;

// Start a map straight from the command line, like the
// World Editor's "Test Map" (used by the END Editor's Play button):
//   -testMap <map>                 a .map file (absolute, or relative like Maps\X\X.map), or the
//                                  name of a map in the user Maps folder (<name>\<name>.map)
//   -testMapFaction <name|Random>  the local player's PlayerTemplate (default FactionAmerica)
//   -testMapAI <count>             AI opponents (default 1, at most the map's start positions - 1)
//   -testMapAIDifficulty <easy|medium|hard>  (default medium)
//   -testMapStart <n>              the local player's start position, 1-based; 0 = random (default 1)
//   -testMapColor <n>              the local player's color: an index of Multiplayer.ini's
//                                  MultiplayerColor entries in file order; -1 = random (default)
//   -testMapFrames <n>             with -headless: run n logic frames, then exit (default 300)
//   -testMapSeed <n>               the game's random seed (default: the clock), for repeatable runs
//   -testMapObject <template>      with -headless: also print what the game made of that object
//                                  template (e.g. one a map's map.ini defines): "TEST_MAP object ..."
//                                  with its cost, scale, color tint, how many are on the map and the
//                                  objects whose command set builds it, its count of behavior modules
//                                  (behavior_modules=) and the share of small arms damage its default armor takes
//                                  (small_arms_damage=): what a map's INI may change of a game's object
//   -testMapCells <x,y;x,y;...>    with -headless: for each world point (units from the playable area's
//                                  corner) what the pathfinder made of its cell after the map loaded,
//                                  "TEST_MAP cell ...": the cell type (clear, water, cliff, ...), the
//                                  ground and the water there (TerrainLogic::isUnderwater) and whether a
//                                  locomotor of GROUND or of WATER surfaces may move into it
//                                  (Pathfinder::validMovementPosition). Read only: the game is not
//                                  changed (for the END Editor's water)
//   -testMapListObjects <template;...>  with -headless: every object of these templates after the last frame,
//                                  "TEST_MAP list_object ...": id, name, owner (player index and name), position,
//                                  whether it is over water (TerrainLogic::isUnderwater), whether it is disabled and
//                                  underpowered (DISABLED_UNDERPOWERED), whether it is contained (in a transport or
//                                  a building), its own logic CRC and its exact position, angle
//                                  and velocity (what differs when two platforms' CRCs do); and for each UNIT_BUILD button of its command
//                                  set a "TEST_MAP list_button ..." line: whether the owner has the unit's prerequisites
//                                  (Player::canBuild) and what BuildAssistant::canMakeUnit says (ok, no_prereq,
//                                  factory_is_disabled, ...), what the control bar greys the button out by. Read only
//                                  (for END's tech shipyard). Each object's
//                                  shroud= is how the local player sees it (clear, partial, fogged, shrouded;
//                                  PartitionData's shroud status: fogged objects show as their ghost)
//   -testMapRallyPoint <name,x,y,frame>  with -headless: at that frame the local player sets the rally point of the
//                                  named object at x,y as a click does (MSG_SET_RALLY_POINT through the message
//                                  stream); after the last frame "TEST_MAP rally_point ..." says where it is
//                                  (a shipyard's rally point on the water)
//   -testMapBuild <name,button,frame;...>  with -headless: at each frame the local player orders a unit from the named
//                                  object with its command button as a click does (the object selected, then
//                                  MSG_QUEUE_UNIT_CREATE with the button's template id through the message stream,
//                                  refused like the click when BuildAssistant::canMakeUnit says no): "TEST_MAP build ...".
//                                  An order "dozer,button,frame,x,y" with a dozer's construct button: the dozer builds the
//                                  structure at x,y as the click on the ground orders it (MSG_DOZER_CONSTRUCT, angle 0).
//                                  With a player upgrade's button the object researches the upgrade as the click
//                                  queues it (MSG_QUEUE_UPGRADE, refused like the click when the player cannot afford it
//                                  or the queue is full): "TEST_MAP build ... upgrade=... affordable=... can_make=...".
//                                  After the last frame each listed object's production queue is printed,
//                                  "TEST_MAP list_production ...": what is built (builds= a unit, upgrade= an upgrade),
//                                  its price and time for the owner and the picture the control bar's queue shows. In a
//                                  windowed game the producer is also selected on screen, as the click selects it.
//   -testMapLookAt <name,frame[,dx,dy,zoom];...>  at that frame the camera is centred on the named object, moved by
//                                  dx,dy (world units), at that zoom (1: the default; TheTacticalView->lookAt), for
//                                  screenshots of a windowed test game: "TEST_MAP look_at ..."
//   -testMapCameraAt <x,y,frame[,zoom];...>  the same at a point of the map (world units): "TEST_MAP camera_at ..."
//   -testMapRoads                  a windowed game: whenever they change, how many road segments the terrain draws and
//                                  how many have a part drawn farther than twice their width from the stretch between
//                                  their ends, "TEST_MAP roads frame=... segments=... misplaced=... farthest=..." (the
//                                  farthest such part, world units; W3DRoadBuffer;
//                                  Bay of Pigs' strip of road across a base lobe that came and went with the camera)
//   -testMapAIFaction <name;...>   the AI opponents' PlayerTemplates in slot order (Random or missing: random, as before)
//   -testMapAIStart <n;...>        the AI opponents' start positions in slot order, 1-based (0 or missing: random)
//                                  (to replay a playtest's setup headless)
//   -testMapAttack <name,target,frame[,force];...>  at that frame the local player orders the named object to attack the
//                                  named target as a click does (the object selected, then MSG_DO_ATTACK_OBJECT through the
//                                  message stream; with "force" the Ctrl click, MSG_DO_FORCE_ATTACK_OBJECT): "TEST_MAP attack
//                                  ..." with what the game says of that attack (WeaponSet::getAbleToAttackSpecificObject,
//                                  what the cursor shows). Sent even when the cursor refuses it (the logic must refuse it too)
//   -testMapAttackGround <name,x,y,frame;...>  the same with a force attack on the ground at x,y
//                                  (MSG_DO_FORCE_ATTACK_GROUND, the Ctrl click): "TEST_MAP attack_ground ..."
//   -testMapRealTime               with -headless: the frames run at the game's speed (30 a second), not as fast as
//                                  they can, so work that runs on a wall clock timer happens as often as in a played
//                                  game (with -frameHitchLog, the campaign stall test)
//   -testMapShots <template;...>   every shot an object of these templates fires: "TEST_MAP shot frame=... object=... slot=..."
//                                  (the frame its weapon's last shot changed; read only)
//   -testMapProjectiles <template;...>  every object of these templates (projectiles), after each logic frame:
//                                  "TEST_MAP projectile frame=... id=... template=... launcher=... x= y= z= victim=...
//                                  target=x,y,z" (the producer that fired it, the object it flies at and where that is,
//                                  or the ground it was fired at); when it is gone, "TEST_MAP projectile_end ..." with
//                                  the same fields as last seen and the distance from there to the target's edge, for
//                                  a test of whether each one reached its target. Read only (the battleship's
//                                  missiles)
//   -testMapFirstMap <map>         with -headless: before the test map (and before each replay of -replay), that
//                                  map (a path as the shell map's, Maps\ShellMapMD\ShellMapMD.map) is loaded, played
//                                  for two frames as a shell game and cleared, as a played game comes after the shell
//                                  map: "TEST_MAP first_map ...". The game must then
//                                  go as without it.
//   -testMapCrcLog <first>-<last>  with -headless: after each logic frame in that range the logic CRC and its parts,
//                                  "TEST_MAP frame_crc frame=... crc=... objects=... seed=... partition=... players=...
//                                  ai=...", and each object's own CRC, "TEST_MAP object_crc frame=... id=... template=...
//                                  crc=...": where two platforms' simulations first part, and which object parts them;
//                                  Zero Hour: "TEST_MAP update_order frame=... crc=...", the order of the sleepy updates
//                                  (GameLogic::getUpdateOrderCRC)
//   -testMapCrcTrace <frame>       with -headless: after that logic frame every value the logic CRC reads, in order,
//                                  "TEST_MAP crc_trace n=... section=... snapshot=... size=... bytes=...", for a diff of
//                                  two platforms' runs down to the field (the
//                                  Training01 desync on Windows). Both are read only.
//   -testMapTrackObjects <frames>  with -testMapListObjects: every that many logic frames, each object of its templates
//                                  in one short line, "TEST_MAP track_object frame=... id=... template=... player_name=...
//                                  x= y= over_water= contained= passengers= team=... z= ground_z= water_z=
//                                  using_ability= model_conditions=", where it went during the game
//                                  (a computer's transport after it unloaded), its height and the terrain's and the
//                                  water's there (water_z=0 off the water: a dying ship sinks, a wreck on a beach stays on
//                                  the ground), whether it was using a special ability (a capture begun) and its
//                                  drawable's model condition flags ("USER_1+MOVING", "-" for none; a script's
//                                  NAMED_SET_MODEL_CONDITION, 15/12/2026). Read only
//   -testMapAgent <frames>         with -headless: a program plays the map as the local player, every that many logic
//                                  frames a view of what the player sees on stdout and one line of orders from stdin
//                                  (Common/TestMapAgentChannel.h); stdin's end or "quit" ends the run
//   -testMapAgentCounters <name;...>  with -testMapAgent: the map's script counters each view gives (the mission's state)
//   -testMapKill <name,DEATH_TYPE,frame;...>  at that frame the named object (or, when no object has that name, the
//                                  first object of the template of that name) is killed with that death type (a name
//                                  of TheDeathNames), unresistable damage, as a script kill is: "TEST_MAP kill
//                                  frame=... name=... id=... template=... death=..."
//   -testMapFollow <frame;...>     at each frame the local player presses the follow key (F): its message
//                                  (MSG_META_TOGGLE_CAMERA_FOLLOW) through the message stream, "TEST_MAP follow_key frame=...";
//                                  whenever the object the camera follows changes, "TEST_MAP camera_follow frame=...
//                                  object=..." (0: none). With -testMapSelect: the camera follows the selected unit and
//                                  the logic is the same as without the key (the camera is the client's)
// -testMapListObjects takes "*" for every object.
// Each listed object's line also has veterancy= (its rank, 0 regular to 3 heroic), experience= (its experience
// points) and trainable= (IsTrainable: whether kills raise them).
// Zero Hour: after it, "TEST_MAP lost_unit_announced id=... template=... yes|no": whether the object's death would be
// announced to its player as "Unit lost" (Object::isAnnouncedAsLostUnit).
// Each listed object's line also has team= (the team it is on), and for each weapon that fires a projectile a
// "TEST_MAP launch ..." line per barrel: the projectile's template and scale and where the shot starts relative to the
// object (Weapon::calcProjectileLaunchPosition; the battleship's shells and missiles).
// A map with two or more start positions is started as a skirmish (the local player and the AI
// opponents at start positions, the default starting cash); any other map as a single player
// mission, like -file does. No intro, shell map or main menu is shown before it. In -headless mode
// the result is printed as one "TEST_MAP ..." line and the exit code is 0 only when the map
// loaded and ran all frames, and in a skirmish the local player owns objects. That line also
// counts the map objects owned by a start position (Common/StartPositionOwner.h): given to the
// local player, to anyone, and left out. Before it, a
// "TEST_MAP end_map ..." line says how the map was read (an END map file or an EA map converted, its
// rows, strings and files, its END and legacy identities) and "TEST_MAP logic_crc ..." gives the
// logic CRC after the last frame.
class TestMap {
  public:
    // A test map run of these settings (a copy of the command line's: the run changes its map). The engine makes it
    // when the command line asks for a test map (GameEngine::getTestMap).
    explicit TestMap(const TestMapSettings& testMapSettings);

    // Whether the map is still to be started (FALSE once started).
    Bool isRequested() const;

    // Whether this game was started by -testMap (the editor's test
    // play): END trigger runtime errors are also shown on screen then (END-TRIGGERS-DESIGN.md 10.3).
    Bool isTestPlay() const;

    // Queues the new game: through TheMessageStream when the client runs, straight to
    // TheCommandList in -headless mode (the message stream is not processed there).
    // Returns FALSE (and prints why) when the map cannot be started.
    Bool start(Bool toCommandList);

    // -headless: starts the map, runs the frames and returns the exit code.
    Int runHeadless();

    // Called by the client once the intro is over (like -loadsave and -loadreplay).
    void startQueued();

    // Once per logic frame of a -testMap game, headless or windowed, before the
    // client's update: the orders of -testMapBuild and the camera of -testMapLookAt due at this frame.
    void updateOrders();

    // A map object owned by a start position was given to `team`
    // (null: nobody starts there, it was left out). Counted for the -headless result line.
    void noteStartPositionObject(const Team* team);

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
