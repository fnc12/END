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

#include <string_view>

#include "Common/AsciiString.h"

class CommandButton;
class Object;
class Team;
struct Coord2D;

// END @feature fnc12 27/11/2026 Start a map straight from the command line, like the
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
//                                  objects whose command set builds it (END @feature fnc12 28/11/2026)
//   -testMapCells <x,y;x,y;...>    with -headless: for each world point (units from the playable area's
//                                  corner) what the pathfinder made of its cell after the map loaded,
//                                  "TEST_MAP cell ...": the cell type (clear, water, cliff, ...), the
//                                  ground and the water there (TerrainLogic::isUnderwater) and whether a
//                                  locomotor of GROUND or of WATER surfaces may move into it
//                                  (Pathfinder::validMovementPosition). Read only: the game is not
//                                  changed (END @feature fnc12 04/12/2026, for the END Editor's water)
//   -testMapListObjects <template;...>  with -headless: every object of these templates after the last frame,
//                                  "TEST_MAP list_object ...": id, name, owner (player index and name), position,
//                                  whether it is over water (TerrainLogic::isUnderwater), whether it is disabled and
//                                  underpowered (DISABLED_UNDERPOWERED), whether it is contained (in a transport or
//                                  a building, END @feature fnc12 06/12/2026), its own logic CRC and its exact position, angle
//                                  and velocity (what differs when two platforms' CRCs do); and for each UNIT_BUILD button of its command
//                                  set a "TEST_MAP list_button ..." line: whether the owner has the unit's prerequisites
//                                  (Player::canBuild) and what BuildAssistant::canMakeUnit says (ok, no_prereq,
//                                  factory_is_disabled, ...), what the control bar greys the button out by. Read only
//                                  (END @feature fnc12 05/12/2026, for END's tech shipyard). Each object's
//                                  shroud= is how the local player sees it (clear, partial, fogged, shrouded;
//                                  PartitionData's shroud status: fogged objects show as their ghost) (GeneralsX
//                                  @feature fnc12 06/12/2026)
//   -testMapRallyPoint <name,x,y,frame>  with -headless: at that frame the local player sets the rally point of the
//                                  named object at x,y as a click does (MSG_SET_RALLY_POINT through the message
//                                  stream); after the last frame "TEST_MAP rally_point ..." says where it is
//                                  (END @feature fnc12 06/12/2026, a shipyard's rally point on the water)
//   -testMapCommand <name,button,frame;...>  with -headless: at each frame the local player clicks the named
//                                  object's command button (a player upgrade or a special power without a target):
//                                  "TEST_MAP command frame=... object=... button=... availability=... money=..." with
//                                  the control bar's state of the button (restricted = greyed out, active = pressed),
//                                  then the message the click sends (END @feature fnc12 17/12/2026, Pripyat's crawl)
//   -testMapBuild <name,button,frame;...>  with -headless: at each frame the local player orders a unit from the named
//                                  object with its command button as a click does (the object selected, then
//                                  MSG_QUEUE_UNIT_CREATE with the button's template id through the message stream,
//                                  refused like the click when BuildAssistant::canMakeUnit says no): "TEST_MAP build ...".
//                                  An order "dozer,button,frame,x,y" with a dozer's construct button: the dozer builds the
//                                  structure at x,y as the click on the ground orders it (MSG_DOZER_CONSTRUCT, angle 0;
//                                  END @feature fnc12 13/12/2026).
//                                  After the last frame each listed object's production queue is printed,
//                                  "TEST_MAP list_production ...": what is built, its price and time for the owner and
//                                  the picture the control bar's queue shows. In a windowed game the producer is also
//                                  selected on screen, as the click selects it (END @feature fnc12 07/12/2026)
//   -testMapLookAt <name,frame[,dx,dy,zoom];...>  at that frame the camera is centred on the named object, moved by
//                                  dx,dy (world units), at that zoom (1: the default; TheTacticalView->lookAt), for
//                                  screenshots of a windowed test game: "TEST_MAP look_at ..." (END @feature fnc12 07/12/2026)
//   -testMapCameraAt <x,y,frame[,zoom];...>  the same at a point of the map (world units): "TEST_MAP camera_at ..."
//                                  (END @feature fnc12 16/12/2026)
//   -testMapRoads                  a windowed game: whenever they change, how many road segments the terrain draws and
//                                  how many have a part drawn farther than twice their width from the stretch between
//                                  their ends, "TEST_MAP roads frame=... segments=... misplaced=... farthest=..." (the
//                                  farthest such part, world units; W3DRoadBuffer; END @feature fnc12 16/12/2026,
//                                  Bay of Pigs' strip of road across a base lobe that came and went with the camera)
//   -testMapAIFaction <name;...>   the AI opponents' PlayerTemplates in slot order (Random or missing: random, as before)
//   -testMapAIStart <n;...>        the AI opponents' start positions in slot order, 1-based (0 or missing: random)
//                                  (END @feature fnc12 07/12/2026, to replay a playtest's setup headless)
//   -testMapAttack <name,target,frame[,force];...>  at that frame the local player orders the named object to attack the
//                                  named target as a click does (the object selected, then MSG_DO_ATTACK_OBJECT through the
//                                  message stream; with "force" the Ctrl click, MSG_DO_FORCE_ATTACK_OBJECT): "TEST_MAP attack
//                                  ..." with what the game says of that attack (WeaponSet::getAbleToAttackSpecificObject,
//                                  what the cursor shows). Sent even when the cursor refuses it (the logic must refuse it too)
//   -testMapAttackGround <name,x,y,frame;...>  the same with a force attack on the ground at x,y
//                                  (MSG_DO_FORCE_ATTACK_GROUND, the Ctrl click): "TEST_MAP attack_ground ..."
//   -testMapRealTime               with -headless: the frames run at the game's speed (30 a second), not as fast as
//                                  they can, so work that runs on a wall clock timer happens as often as in a played
//                                  game (with -frameHitchLog, the campaign stall test) (END @feature fnc12 07/12/2026)
//   -testMapShots <template;...>   every shot an object of these templates fires: "TEST_MAP shot frame=... object=... slot=..."
//                                  (the frame its weapon's last shot changed; read only) (END @feature fnc12 07/12/2026)
//   -testMapProjectiles <template;...>  every object of these templates (projectiles), after each logic frame:
//                                  "TEST_MAP projectile frame=... id=... template=... launcher=... x= y= z= victim=...
//                                  target=x,y,z" (the producer that fired it, the object it flies at and where that is,
//                                  or the ground it was fired at); when it is gone, "TEST_MAP projectile_end ..." with
//                                  the same fields as last seen and the distance from there to the target's edge, for
//                                  a test of whether each one reached its target. Read only (END @feature fnc12
//                                  11/12/2026, the battleship's missiles)
//   -testMapFirstMap <map>         with -headless: before the test map (and before each replay of -replay), that
//                                  map (a path as the shell map's, Maps\ShellMapMD\ShellMapMD.map) is loaded, played
//                                  for two frames as a shell game and cleared, as a played game comes after the shell
//                                  map: "TEST_MAP first_map ..." (END @feature fnc12 17/12/2026). The game must then
//                                  go as without it.
//   -testMapCrcLog <first>-<last>  with -headless: after each logic frame in that range the logic CRC and its parts,
//                                  "TEST_MAP frame_crc frame=... crc=... objects=... seed=... partition=... players=...
//                                  ai=...", and each object's own CRC, "TEST_MAP object_crc frame=... id=... template=...
//                                  crc=...": where two platforms' simulations first part, and which object parts them;
//                                  Zero Hour: "TEST_MAP update_order frame=... crc=...", the order of the sleepy updates
//                                  (GameLogic::getUpdateOrderCRC, END @feature fnc12 17/12/2026)
//   -testMapCrcTrace <frame>       with -headless: after that logic frame every value the logic CRC reads, in order,
//                                  "TEST_MAP crc_trace n=... section=... snapshot=... size=... bytes=...", for a diff of
//                                  two platforms' runs down to the field (END @feature fnc12 07/12/2026, the
//                                  Training01 desync on Windows). Both are read only.
//   -testMapTrackObjects <frames>  with -testMapListObjects: every that many logic frames, each object of its templates
//                                  in one short line, "TEST_MAP track_object frame=... id=... template=... player_name=...
//                                  x= y= over_water= contained= passengers= team=... z= ground_z= water_z=
//                                  using_ability= model_conditions=", where it went during the game (END @feature fnc12 15/12/2026,
//                                  a computer's transport after it unloaded), its height and the terrain's and the
//                                  water's there (water_z=0 off the water: a dying ship sinks, a wreck on a beach stays on
//                                  the ground), whether it was using a special ability (a capture begun) and its
//                                  drawable's model condition flags ("USER_1+MOVING", "-" for none; a script's
//                                  NAMED_SET_MODEL_CONDITION, 15/12/2026). Read only
// -testMapListObjects takes "*" for every object (END @feature fnc12 07/12/2026).
// Each listed object's line also has veterancy= (its rank, 0 regular to 3 heroic), experience= (its experience
// points) and trainable= (IsTrainable: whether kills raise them) (END @feature fnc12 15/12/2026).
// Zero Hour: after it, "TEST_MAP lost_unit_announced id=... template=... yes|no": whether the object's death would be
// announced to its player as "Unit lost" (Object::isAnnouncedAsLostUnit) (END @feature fnc12 15/12/2026).
// Each listed object's line also has team= (the team it is on), and for each weapon that fires a projectile a
// "TEST_MAP launch ..." line per barrel: the projectile's template and scale and where the shot starts relative to the
// object (Weapon::calcProjectileLaunchPosition; END @feature fnc12 11/12/2026, the battleship's shells and missiles).
// A map with two or more start positions is started as a skirmish (the local player and the AI
// opponents at start positions, the default starting cash); any other map as a single player
// mission, like -file does. No intro, shell map or main menu is shown before it. In -headless mode
// the result is printed as one "TEST_MAP ..." line and the exit code is 0 only when the map
// loaded and ran all frames, and in a skirmish the local player owns objects. That line also
// counts the map objects owned by a start position (Common/StartPositionOwner.h): given to the
// local player, to anyone, and left out. END @feature fnc12 01/12/2026 Before it, a
// "TEST_MAP end_map ..." line says how the map was read (an END map file or an EA map converted, its
// rows, strings and files, its END and legacy identities) and "TEST_MAP logic_crc ..." gives the
// logic CRC after the last frame.
class TestMap final {
  public:
    struct Settings {
        Settings();

        AsciiString map;
        AsciiString faction;
        Int aiCount;
        Int aiDifficulty;  // 0 easy, 1 medium, 2 hard
        Int startPosition;  // 1-based, 0 random
        Int color;  // MultiplayerColor index, -1 random
        Int frames;
        Int seed;  // 0: the clock
        AsciiString reportObject;  // -testMapObject
        Int saveFrame;  // -testMapSaveFrame: save at this frame, load the save at once and go on (0: no)
        // END @feature fnc12 08/12/2026 -testMapLoadFile <save>: at -testMapSaveFrame load this save of the
        // user data's Save folder instead of saving (a save of another build: old saves must still load).
        AsciiString loadFile;
        AsciiString cells;  // -testMapCells: "x,y;x,y" world points whose pathfinder cells are printed
        AsciiString listObjects;  // -testMapListObjects: "template;template" whose objects are printed
        AsciiString rallyPoint;  // -testMapRallyPoint: "name,x,y,frame"
        AsciiString build;  // -testMapBuild: "name,button,frame;name,button,frame"
        AsciiString lookAt;  // -testMapLookAt: "name,frame;name,frame"
        AsciiString cameraAt;  // -testMapCameraAt: "x,y,frame;x,y,frame,zoom"
        Bool roads;  // -testMapRoads: the drawn road segments
        AsciiString aiFactions;  // -testMapAIFaction: "FactionX;FactionY", one per AI slot
        AsciiString aiStarts;  // -testMapAIStart: "1;3", one per AI slot
        AsciiString attack;  // -testMapAttack: "name,target,frame;..."
        AsciiString attackGround;  // -testMapAttackGround: "name,x,y,frame;..."
        AsciiString shots;  // -testMapShots: "template;template"
        AsciiString projectiles;  // -testMapProjectiles: "template;template"
        AsciiString firstMap;  // -testMapFirstMap: a map played before the test map, as the shell map is
        Bool realTime;  // -testMapRealTime: headless frames at the game's speed
        AsciiString crcLog;  // -testMapCrcLog: "first-last" frames whose CRCs are printed
        Int crcTraceFrame;  // -testMapCrcTrace: the frame whose CRC is traced (0: none)
        Int trackObjectsFrames;  // -testMapTrackObjects: every that many frames the listed objects' track lines (0: none)
        // END @feature fnc12 15/12/2026 -testMapMusicScripts: after the run, a line for each music script that
        // follows a finished track ("TEST_MAP music_after_track script=... track=... counter=... value=... timers=
        // 'name=seconds;...'") and for each one that starts a track on a timer with a counter ("TEST_MAP music_on_timer
        // script=... timer=... counter=... value=..."): the skirmish music as SkirmishMusicScripts.h leaves it.
        Bool musicScripts;
        // END @feature fnc12 15/12/2026 -testMapSelect "name+name,frame;...": the player selects these objects as
        // a drag selection does (MSG_CREATE_SELECTED_GROUP through the command translator: the selection voice).
        AsciiString select;
        // END @feature fnc12 15/12/2026 -testMapMove "x,y,frame;...": the player orders the selection to move
        // there as a right click on the ground does (MSG_DO_MOVETO and the group's voice, as
        // CommandTranslator::issueMoveToLocationCommand).
        AsciiString move;
        // END @feature fnc12 17/12/2026 -testMapCommand "name,button,frame;...": the player clicks a command button of
        // the named object, as the control bar sends it (the object selected; a PLAYER_UPGRADE button queues its
        // upgrade, MSG_QUEUE_UPGRADE; a SPECIAL_POWER button without a target sends MSG_DO_SPECIAL_POWER), and the
        // control bar's state of the button is printed first ("TEST_MAP command ... availability=..."). The message
        // is sent whatever the button's state: the logic has to refuse what the greyed-out button would not send.
        AsciiString command;
        // END @feature fnc12 15/12/2026 -testMapAudioLog: each sound the game asks for is printed ("TEST_MAP
        // audio frame=... event=... object=... voice=yes|no"), also with the sound off: which voices an action starts.
        Bool audioLog;
        // END @feature fnc12 17/12/2026 -testMapAnimations "skeleton.clip;...": after the run, whether each animation is
        // found as the models find it ("TEST_MAP animation name=... found=yes|no frames=..."), a clip of the loaded map's
        // own (FileSystem::mountMapFiles) included. -testMapListObjects also prints, for each listed object, the animation
        // each of its Draw modules plays ("TEST_MAP object_animation ...").
        AsciiString animations;
        // END @feature fnc12 17/12/2026 -testMapThen <map>: with -headless, after the first map's lines the game data is
        // cleared as leaving a game clears it, and this map is played the same way in the same process (its own lines
        // follow, "TEST_MAP then map=..." first): what one map leaves behind (its own animation clips) is seen by the
        // next or not.
        AsciiString thenMap;
    };

    static Settings s_settings;
    // END @refactor fnc12 01/12/2026 One declaration per statement.
    static Int s_startObjectsLocal;
    static Int s_startObjects;
    static Int s_startObjectsSkipped;
    static Int s_loadedObjects;  // the objects right after the map load (-headless)

    // END @refactor fnc12 04/12/2026 The body in the .cpp, not the header.
    static Bool isRequested();

    // END @feature fnc12 02/12/2026 Whether this game was started by -testMap (the editor's test
    // play): END trigger runtime errors are also shown on screen then (END-TRIGGERS-DESIGN.md 10.3).
    static Bool isTestPlay();

    // Queues the new game: through TheMessageStream when the client runs, straight to
    // TheCommandList in -headless mode (the message stream is not processed there).
    // Returns FALSE (and prints why) when the map cannot be started.
    static Bool start(Bool toCommandList);

    // -headless: starts the map, runs the frames and returns the exit code.
    static Int runHeadless();

    // END @feature fnc12 17/12/2026 -testMapFirstMap: that map loaded and its first frames played as the game plays the
    // shell map before every game, then cleared (before a test map, and before each replay of -replay); FALSE when it
    // did not start.
    static Bool playFirstMap();

    // Called by the client once the intro is over (like -loadsave and -loadreplay).
    static void startQueued();

    // END @feature fnc12 07/12/2026 Once per logic frame of a -testMap game, headless or windowed, before the
    // client's update: the orders of -testMapBuild and the camera of -testMapLookAt due at this frame.
    static void updateOrders();

    // -headless: prints how the map was read, a "TEST_MAP end_map ..." line.
    static void printEndMap();

  private:
    static Bool s_testPlay;

    // END @feature fnc12 02/12/2026 -testMapSaveFrame: saves the game, loads the save at once and
    // prints "TEST_MAP save_load ..." with the logic CRC before and after; FALSE when either failed.
    // END @feature fnc12 08/12/2026 The line also gives the END version the save names (end_version=, empty for
    // a save of a build before END 0.1.0); with -testMapLoadFile that save is loaded and nothing is saved.
    static Bool saveAndLoad();

    // The frames of the headless game; FALSE when the map load failed the way a malformed map.ini does.
    static Bool runFrames(UnsignedInt frames);

    // END @feature fnc12 06/12/2026 -testMapRallyPoint: the message a click on the ground sends, and the result.
    static void sendRallyPoint();
    static void printRallyPoint();

    // END @feature fnc12 07/12/2026 -testMapBuild: the orders of this frame, sent as a click on a build button.
    static void sendBuildOrders(UnsignedInt frame);
    // END @feature fnc12 13/12/2026 -testMapBuild's "dozer,button,frame,x,y": a structure built where a click puts it.
    static void
    sendConstructionOrder(UnsignedInt frame, Object* dozer, const CommandButton* button, const Coord2D& where);
    static void lookAtObjects(UnsignedInt frame);
    // END @feature fnc12 16/12/2026 -testMapCameraAt: the camera moves of this frame; -testMapRoads: the counts.
    static void moveCamera(UnsignedInt frame);
    static void printRoads(UnsignedInt frame);
    // END @feature fnc12 07/12/2026 -testMapAttack, -testMapAttackGround: the orders of this frame, sent as a click;
    // -testMapShots: the shots fired since the last frame.
    static void sendAttackOrders(UnsignedInt frame);
    static void sendSelectAndMoveOrders(UnsignedInt frame);
    // END @feature fnc12 17/12/2026 -testMapCommand: the command button clicks of this frame.
    static void sendCommandButtonClicks(UnsignedInt frame);
    static void printShots(UnsignedInt frame);
    // END @feature fnc12 11/12/2026 -testMapProjectiles: where each listed projectile is, and where it ended.
    static void printProjectiles(UnsignedInt frame);
    // END @feature fnc12 15/12/2026 -testMapTrackObjects: where each listed object is at this frame.
    static void printTrackedObjects(UnsignedInt frame);
    // END @feature fnc12 17/12/2026 -testMapAnimations, and the animations of an object of -testMapListObjects.
    static void printAnimations(std::string_view animationNames);
    static UnsignedInt s_ordersFrame;  // the logic frame whose orders were sent (one pass per frame)

  public:
    // END @feature fnc12 27/11/2026 A map object owned by a start position was given to `team`
    // (null: nobody starts there, it was left out). Counted for the -headless result line.
    static void noteStartPositionObject(const Team* team);

    // END @feature fnc12 17/12/2026 An object of -testMapListObjects: the animation each Draw module of it plays now.
    static void printObjectAnimations(const Object& animatedObject);
};
