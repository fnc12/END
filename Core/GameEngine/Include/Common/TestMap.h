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

#include "Lib/BaseType.h"

#include <string_view>

class DamageInfo;
class Object;
class Team;

// Start a map straight from the command line, like the
// World Editor's "Test Map" (used by the END Editor's Play button):
//   -testMap <map>                 a .map file (absolute, or relative like Maps\X\X.map), or the
//                                  name of a map in the user Maps folder (<name>\<name>.map)
//   -testMapFaction <name|Random|observer>  the local player's PlayerTemplate (default FactionAmerica); observer: the
//                                  local seat observes as the lobby's observer slot (no start position, no objects,
//                                  sees the whole map), the AI players play the game
//   -testMapAI <count>             AI opponents (default 1, at most the map's start positions - 1, all of them for an
//                                  observer; on a map with slot rules, MapMetaData::mapSlots, at most its slots - 1)
//   -testMapAIDifficulty <easy|medium|hard[;...]>  the AI opponents' difficulty (default medium); a list gives one
//                                  per AI slot in slot order, the slots past its end take its last one
//                                  (Common/TestMapAIDifficulties.h)
//   -testMapTeam <n>               the local player's team, 1-4 as the lobby shows it (default 0: no team); any other
//                                  text is refused with a "TEST_MAP unknown team ..." line (no team then). The AI
//                                  opponents keep no team
//   -testMapStart <n>              the local player's start position, 1-based; 0 = random (default 1); none on a map
//                                  whose slot rules give the local player's slot (slot 1) no start position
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
//   -testMapRallyPoint <name,x,y,frame> or <name,target,frame>  with -headless: at that frame the local player sets
//                                  the rally point of the named object at x,y, or on the named target object (its
//                                  position plus its object id, as a click on a building does), through
//                                  MSG_SET_RALLY_POINT in the message stream; after the last frame
//                                  "TEST_MAP rally_point ..." says where it is (a shipyard's rally point on the
//                                  water) and on which target
//   -testMapBuild <name,button,frame;...>  with -headless: at each frame the local player orders a unit from the named
//                                  object (not a name: the first live object of that template) with its command
//                                  button as a click does (the object selected, then
//                                  MSG_QUEUE_UNIT_CREATE with the button's template id through the message stream,
//                                  refused like the click when BuildAssistant::canMakeUnit says no): "TEST_MAP build ...".
//                                  An order "dozer,button,frame,x,y" with a dozer's construct button: the dozer builds the
//                                  structure at x,y as the click on the ground orders it (MSG_DOZER_CONSTRUCT, angle 0).
//                                  With a player upgrade's button the object researches the upgrade as the click
//                                  queues it (MSG_QUEUE_UPGRADE, refused like the click when the player cannot afford it
//                                  or the queue is full): "TEST_MAP build ... upgrade=... affordable=... can_make=...".
//                                  With a shop's item button (PURCHASE_ITEM) the local player buys the item as the
//                                  click does (the shop selected, MSG_PURCHASE_ITEM; sent even when the click would
//                                  not be, affordable=no, to test the logic's own checks): "TEST_MAP buy_item ..." and
//                                  the logic's "TEST_MAP purchase ... result=...".
//                                  With a hero's inventory slot button (INVENTORY_SLOT; "hero,button,frame,x,y" for an
//                                  item with a target) the slot's item is used as the click on its use button does
//                                  (MSG_DO_SPECIAL_POWER, MSG_DO_SPECIAL_POWER_AT_LOCATION at x,y): "TEST_MAP use_item
//                                  ... item=... charges=... ready=..." before the use.
//                                  After the last frame each listed object's production queue is printed,
//                                  "TEST_MAP list_production ...": what is built (builds= a unit, upgrade= an upgrade),
//                                  its price and time for the owner and the picture the control bar's queue shows. In a
//                                  windowed game the producer is also selected on screen, as the click selects it.
//   -testMapLookAt <name,frame[,dx,dy,zoom];...>  at that frame the camera is centred on the named object, moved by
//                                  dx,dy (world units), at that zoom (1: the default; TheTacticalView->lookAt), for
//                                  screenshots of a windowed test game: "TEST_MAP look_at ..."
//   -testMapCameraAt <x,y,frame[,zoom[,angle]];...>  the same at a point of the map (world units), the view turned
//                                  to angle (degrees, as View::setAngle) when given: "TEST_MAP camera_at ..."
//   -testMapCamera                 whenever it moves (and at the first frame), the point the local player's camera
//                                  looks at, "TEST_MAP camera frame=... x=... y=..." (Common/TestMapCameraReport.h;
//                                  the client's, no CRC)
//   -testMapRoads                  a windowed game: whenever they change, how many road segments the terrain draws and
//                                  how many have a part drawn farther than twice their width from the stretch between
//                                  their ends, "TEST_MAP roads frame=... segments=... misplaced=... farthest=..." (the
//                                  farthest such part, world units; W3DRoadBuffer;
//                                  Bay of Pigs' strip of road across a base lobe that came and went with the camera)
//   -testMapAIFaction <name;...>   the AI opponents' PlayerTemplates in slot order (Random or missing: random, as before)
//   -testMapAIStart <n;...>        the AI opponents' start positions in slot order, 1-based (0 or missing: random)
//                                  (to replay a playtest's setup headless)
//   -testMapAITeam <n;...>         the AI opponents' teams in slot order, 1-4 as the lobby shows them (0 or missing: no
//                                  team); a text -testMapTeam refuses is refused the same way ("TEST_MAP unknown team")
//   -testMapAttack <name,target,frame[,force];...>  at that frame the local player orders the named object to attack the
//                                  named target as a click does (the object selected, then MSG_DO_ATTACK_OBJECT through the
//                                  message stream; with "force" the Ctrl click, MSG_DO_FORCE_ATTACK_OBJECT): "TEST_MAP attack
//                                  ..." with what the game says of that attack (WeaponSet::getAbleToAttackSpecificObject,
//                                  what the cursor shows). Sent even when the cursor refuses it (the logic must refuse it too)
//   -testMapAttackGround <name,x,y,frame;...>  the same with a force attack on the ground at x,y
//                                  (MSG_DO_FORCE_ATTACK_GROUND, the Ctrl click): "TEST_MAP attack_ground ..."
//   -testMapGuard <name,x,y,frame[,mode];...>  at that frame the local player orders the named object to guard the
//                                  position x,y (the guard button, then a click on the ground: MSG_DO_GUARD_POSITION),
//                                  mode normal (the default), without_pursuit or flying_only: "TEST_MAP guard ..."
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
//   -testMapPurchaseScience <science,frame;...>  at that frame the local player buys the general's power (a science
//                                  name, SCIENCE_PaladinTank) as the general's powers window's button does
//                                  (MSG_PURCHASE_SCIENCE through the message stream): "TEST_MAP purchase_science frame=...
//                                  science=... points=... capable=yes|no" (Common/TestMapPurchaseScienceOrders.h), sent
//                                  also when it cannot be bought (the logic must refuse it too)
//   -testMapFollow <frame;...>     at each frame the local player presses F (the follow key): the raw key, down at that
//                                  frame and up at the next, through the message stream as the keyboard gives it,
//                                  "TEST_MAP follow_key frame=..."; whenever the object the camera follows changes,
//                                  "TEST_MAP camera_follow frame=... object=..." (0: none), whenever the selection
//                                  changes, "TEST_MAP follow_selection frame=... count=... first=...". With
//                                  -testMapSelect: the camera follows the selected unit and the logic is the same as
//                                  without the key (the camera is the client's)
//   -testMapResult                 with -headless: the run ends at the frame the game is decided (one alliance left,
//                                  VictoryConditions) or at -testMapFrames, and its last line before the "TEST_MAP ok"
//                                  line is "TEST_MAP result winner=<player>[;<player>...] frame=<n>" (the winning
//                                  alliance's players and the frame it won at) or "TEST_MAP result draw frame=<n>"
//                                  (Common/TestMapResultReport.h). A decided game is a passed run, also when the local
//                                  player lost
//   -testMapDeathLog               a line for each death (Object::onDie), "TEST_MAP death frame=... victim=...
//                                  template=... owner=... killer=... killer_template=... x=... y=...": the dying
//                                  object's id, template and player, the damage's source object (0 and - for none) and
//                                  where it died (Common/TestMapDeathLog.h). Read only
// With -testMapResult, -testMapDeathLog or -testMapTeam, once the map has loaded each player of a game slot is printed,
// "TEST_MAP slot index=... player_index=... player_name=... faction=... controller=... difficulty=... team=...
// local=..." (Common/TestMapPlayerReport.h): the names the result and death lines give, and the teams and difficulties
// the game made of the settings; after each, "TEST_MAP slot_start index=... start=..." its start position (1-based,
// "-" for none), and "TEST_MAP slot_money index=... money=... rank=... general_points=..." what it starts with (the
// lobby's money or its slot's by the map's slot rules; none of the general's points on a map without the general's
// powers), and "TEST_MAP slot_radar index=... radar=yes|no" whether its radar shows (a map's rule radar = on forces it
// on for everybody). And the start position the local player's camera started at, "TEST_MAP starting_camera
// waypoint=..." (InitialCameraPosition when there is none).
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
// loaded and ran all frames, and in a skirmish the local player owns objects (or the map's slot rules give the local
// player's slot no starting objects: GameNetwork/GameStartSlotRules.h). That line also
// counts the map objects owned by a start position (Common/StartPositionOwner.h): given to the
// local player, to anyone, and left out. Before it, a
// "TEST_MAP end_map ..." line says how the map was read (an END map file or an EA map converted, its
// rows, strings and files, its END and legacy identities) and "TEST_MAP logic_crc ..." gives the
// logic CRC after the last frame.
// The interface: the game's is TestMapImpl (Common/TestMapImpl.h), the engine owns it (GameEngine::testMap).
class TestMap {
  public:
    virtual ~TestMap() = default;

    // Whether the map is still to be started (FALSE once started).
    virtual Bool isRequested() const = 0;

    // Whether this game was started by -testMap (the editor's test
    // play): END trigger runtime errors are also shown on screen then (END-TRIGGERS-DESIGN.md 10.3).
    virtual Bool isTestPlay() const = 0;

    // -headless: starts the map, runs the frames and returns the exit code.
    virtual Int runHeadless() = 0;

    // Called by the client once the intro is over (like -loadsave and -loadreplay).
    virtual void startQueued() = 0;

    // Once per logic frame of a -testMap game, headless or windowed, before the
    // client's update: the orders of -testMapBuild and the camera of -testMapLookAt due at this frame.
    virtual void updateOrders() = 0;

    // A map object owned by a start position was given to `team`
    // (null: nobody starts there, it was left out). Counted for the -headless result line.
    virtual void noteStartPositionObject(const Team* team) = 0;

    // The waypoint the local player's camera starts at (GameLogic::startNewGame): its "TEST_MAP starting_camera" line.
    virtual void noteStartingCamera(std::string_view waypointName) = 0;

    // An object died (Object::onDie, before its die modules): its -testMapDeathLog line.
    virtual void noteObjectDied(const Object& object, const DamageInfo& damageInfo) = 0;

    // A map object's objectContents put `count` objects inside it at the map load (GameLogic/ObjectContentsLoader.h).
    // Counted for the -headless result line.
    virtual void noteObjectContents(UnsignedInt count) = 0;

    // A map object's objectContents was refused for `reason`; the container stays empty (GameLogic/ObjectContentsLoader.h).
    // Counted for the -headless result line; a test play prints "TEST_MAP object_contents_refused ...".
    virtual void noteObjectContentsRefused(const Object& containerObject, std::string_view reason) = 0;
};
