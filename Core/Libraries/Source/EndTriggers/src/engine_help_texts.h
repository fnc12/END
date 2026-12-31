#pragma once

// The "?" help of the engine terms of the function table (END-TRIGGERS-DESIGN.md 12.6, 9.10): what the term
// is in the engine, in plain words, and where it comes from (an INI field, a flag set, an engine
// function). One source for both editor clients: the function table carries it (FunctionEntry::help),
// the value types too (valueTypeHelp). Written for map authors who have never read the engine code.

#include <string_view>

namespace etg {

    inline constexpr std::string_view objectDidDieHelp =
        "An object has died: Object::onDie, before anything else in it. The engine already counts the "
        "object as dead (its health reached 0 or it was killed outright, it is marked effectively dead) "
        "and, when it has a killer, the kill is already counted for it (Object::scoreTheKill ran). The "
        "object is still whole and on the map: its position, owner, container and modules are as they were. Its die "
        "modules (the Die blocks of its INI: rubble, debris, slow death) run right after the triggers; "
        "the object leaves the world later, at object.will_destroy. "
        "It fires for every object, not only infantry and vehicles: buildings, and also debris - the pieces a dying "
        "object throws are objects of their own (CreateDebris and CreateObject in an "
        "ObjectCreationList) and fire it when they die. To leave them out, add a KindOf condition: "
        "object.is_kind_of(event.object(), kind_of(\"STRUCTURE\")), or INFANTRY, VEHICLE. "
        "Multiplayer note: the generic debris (CreateDebris) is skipped when the dynamic level of detail "
        "asks for it (DebrisSkipMask of DynamicGameLOD in GameLOD.ini, chosen by each computer's frame "
        "rate). The game's GameLOD.ini sets DebrisSkipMask to 0 at every level, so every computer makes "
        "the same debris; with another GameLOD.ini a trigger that counts debris would count differently "
        "on a slow computer. "
        "Gives event.object() (the dead object), event.killer(), event.death_type() and "
        "event.kill_scored().";

    inline constexpr std::string_view objectDidTakeDamageHelp =
        "An object has taken damage: Object::attemptDamage, at its end. Its body module has applied the "
        "damage, its armor counted, and the damage dealt was more than 0 (the same test as the engine's "
        "\"under attack\" radar warning): a hit its armor makes 0, a hit on an object already dead or "
        "indestructible, and healing do not fire it. Any damage fires it: a weapon's shot or blast, a "
        "fire, poison or radiation that goes on burning, a crush, a script's damage, the engine's own "
        "penalty damage (DAMAGE_PENALTY). When the hit killed the object, object.did_die has already "
        "fired for it, inside the damage; the object is still on the map. It fires often in a battle: "
        "put the cheapest condition first (a variable), so most hits stop there. "
        "Gives event.object() (the damaged object), event.attacker() and event.attacking_player().";

    inline constexpr std::string_view attackerHelp =
        "The object the damage came from (DamageInfo's source: as a rule the unit that fired, not its shell or "
        "missile). No object when the damage has no source (a script's damage) or the source no longer "
        "exists (a shell still in flight when the unit that fired it died).";

    inline constexpr std::string_view attackingPlayerHelp =
        "The player the damage came from: the controlling player of event.attacker(), or, when that "
        "object no longer exists, the player the engine recorded with the damage (DamageInfo's source "
        "player mask). No player when the damage has no source. Compare it with the damaged object's "
        "player (object.controlling_player(event.object())) to leave out self-damage, and test it with "
        "player.is_playable_side to leave out civilians and the neutral player.";

    inline constexpr std::string_view objectWillDestroyHelp =
        "An object is about to leave the world: GameLogic::destroyObject, before it does anything. This "
        "comes after a death (when the object's DestroyDie or slow death is done) or without any death: "
        "a building that is sold, a shell or missile that hits, an object at the end of its lifetime "
        "(DeletionUpdate), one replaced by an upgrade (ReplaceObjectUpgrade), a script deleting it. "
        "The object is still complete and has not got ObjectStatus DESTROYED yet; its destroy modules "
        "have not run. Debris objects fire it too (filter them with a KindOf condition). "
        "Gives event.object().";

    inline constexpr std::string_view objectDidDestroyHelp =
        "An object has left the world: GameLogic::destroyObject, at its end. The object now has "
        "ObjectStatus DESTROYED, its destroy modules ran and Object::onDestroy took it out of its "
        "container; the engine deletes it at the end of this logic frame (processDestroyList). A trigger "
        "may still read it - its id, type, position, owner - but nothing acts on it any more: the engine "
        "itself does nothing to a DESTROYED object (destroyObject ignores one), and neither do the "
        "trigger actions. Debris objects fire it too (filter them with a KindOf condition). "
        "Gives event.object().";

    inline constexpr std::string_view kindOfHelp =
        "KindOf: what kind of thing an object is, as flags - the KindOf field of its Object block in the "
        "INI (KindOf = STRUCTURE SELECTABLE ...). An object has several, they never change while the "
        "game runs, and the engine asks for them everywhere (Object::isKindOf). The names are the "
        "engine's own (KindOf.cpp). Debris objects have KindOf flags too, so a KindOf condition "
        "separates buildings, infantry or vehicles from them.";

    inline constexpr std::string_view objectStatusHelp =
        "ObjectStatus: what is happening to an object now, as flags the engine sets and clears while the "
        "game runs (not in the INI): DESTROYED, UNDER_CONSTRUCTION, SOLD, STEALTHED, AFLAME, ... "
        "(ObjectStatusTypes, tested with Object::testStatus). The names are the engine's own. "
        "DESTROYED is set at object.did_destroy and not before (not at object.did_die or "
        "object.will_destroy).";

    inline constexpr std::string_view deathTypeHelp =
        "DeathType: how an object died - the death type of the damage that killed it (DamageInfo's death "
        "type: the DeathType of the weapon, NORMAL for a plain kill). Die modules choose by it (their "
        "DeathTypes field in the INI), so a vehicle that is CRUSHED and one that EXPLODED can leave "
        "different remains. The names are the engine's own (TheDeathNames). SWALLOWED is not part of ALL "
        "in a DeathTypes line: a die module matches a swallowed object only when its line names it "
        "(DeathTypes = NONE +SWALLOWED).";

    inline constexpr std::string_view killScoredHelp =
        "Whether the killer's player counted this death in its score as an object destroyed, exactly as "
        "the engine decides it at the death (Object::scoreTheKill, then ScoreKeeper::addObjectDestroyed; "
        "taken from there, not worked out again). It is true only when there is a killer of another "
        "player who is an enemy of the dead object's player, that player is a playable side (not "
        "civilians or observers), the object is not KindOf IGNORED_IN_GUI, scoring is on, the object is "
        "not UNDER_CONSTRUCTION, and it is a STRUCTURE with KindOf SCORE or SCORE_DESTROY, or INFANTRY or "
        "VEHICLE with SCORE or SCORE_DESTROY. False for a death without a killer (a script's kill).";

    inline constexpr std::string_view areaHelp =
        "An area: a polygon trigger of the map, a named polygon drawn on the map in the map editor (EA's "
        "scripts call it a trigger area). The map keeps its corner points as whole numbers (its "
        "PolygonTriggers chunk). The water of a map is drawn with polygon triggers too (\"Water Area 1\", "
        "rivers), and the skirmish maps have InnerPerimeter<N> and OuterPerimeter<N> around start "
        "position N, which the skirmish AI uses. area(\"Name\") finds the map's polygon trigger of that "
        "name once, when the map loads; a name the map does not have is an error in the editor and at "
        "the load.";

    inline constexpr std::string_view areaContainsHelp =
        "Whether the object's position is inside the area, the test EA's script conditions use "
        "(PolygonTrigger::pointInTrigger): the position cut to whole numbers, then only x and y count "
        "(height does not), so the answer is the same on every computer. An object on the border line "
        "may count as inside or outside, by the polygon's own rule. At object.did_die the object still "
        "stands where it died.";

    inline constexpr std::string_view objectTypeHelp =
        "An object type: an Object block of the game's INI (or of the map's own INI) by its name - "
        "TechOilDerrick, AmericaInfantryRanger - what the engine calls a thing template. object_type(\"\") "
        "means every type that has an AutoDepositUpdate, where a parameter allows it (the oil actions). "
        "A name the game data and the map do not have is an error.";

    inline constexpr std::string_view depositAmountHelp =
        "DepositAmount: what an object with an AutoDepositUpdate module (an oil derrick, a black market) "
        "pays its owner at each payout, before the upgrade boosts (UpgradedBoost) - the DepositAmount "
        "field of that module in the INI. It pays every DepositTiming milliseconds (another field of the "
        "module) and only to a player, not while neutral. The game copies the INI value once per object "
        "type at the map load; a trigger or the script action OIL_DERRICK_SET_INCOME changes it for "
        "every object of the type, for every player, from the next payout on. 0..100000.";

    inline constexpr std::string_view incomeDisplayHelp =
        "The income display: a line \"<text> $<income>\" on every player's screen, under the counters and "
        "timers of EA's scripts, as the script action OIL_DERRICK_INCOME_DISPLAY shows it "
        "(InGameUI::addIncomeDisplay). The income is what the objects of the type on the map pay per "
        "payout before upgrade boosts (their DepositAmount), the highest when they differ, and it "
        "follows every change. One display per object type: showing it again replaces it, "
        "oil.hide_income (OIL_DERRICK_INCOME_HIDE) removes it. Display only: it changes nothing in the "
        "game itself; a save game keeps it.";

    inline constexpr std::string_view messageHelp =
        "A message line on every player's screen, at the top, where EA's script action DISPLAY_TEXT puts "
        "its text (InGameUI::message); the lines fade after a few seconds. Display only: it changes "
        "nothing in the game itself. With label(\"MAP:...\") each player reads it in the language of "
        "the strings.";

    inline constexpr std::string_view labelHelp =
        "A string by its label: from the map's string file (map.str, labels like MAP:HormuzCrisis) or "
        "from the game's strings (generals.csf, labels like GUI:LastReplay), as EA's scripts look up "
        "theirs (TheGameText). Each player sees the text of the strings installed with the game, so a "
        "translated game shows it translated. A label that neither the map nor the game has is an "
        "error.";

    inline constexpr std::string_view startPlayerHelp =
        "The player who starts at start position N: the map's waypoint Player_N_Start, where the game "
        "puts the slot that picked (or was given) that position when the game starts. No player when "
        "no slot starts there. Found once at the load when N is a constant.";

    inline constexpr std::string_view playerHelp =
        "The player of game slot N, counted from 1 in the order of the game setup screen; the engine "
        "names it player<N-1> (player0 is the first slot). No player when the slot is empty or closed. "
        "Found once at the load when N is a constant.";

    inline constexpr std::string_view controllingPlayerHelp =
        "The player who controls the object now (Object::getControllingPlayer): the player of the team "
        "the object is on. That is not always the one who built it: a captured building is its captor's, "
        "a civilian building with a garrison inside is the garrison's player's, and an object of nobody - "
        "a tech building nobody has captured, a bridge, a tree - is the neutral player's (the map's team "
        "\"team\", or one of the map's civilian player, PlyrCivilian). Read at the moment of the call: at "
        "object.did_die, the player the object died as. No player when the object no longer exists.";

    inline constexpr std::string_view playableSideHelp =
        "Whether the player plays a side of the game (Player::isPlayableSide: its PlayerTemplate has "
        "PlayableSide = Yes in PlayerTemplate.ini): the players of the game slots and their factions. "
        "Not the civilian player (PlyrCivilian, the owner of a map's civilian buildings and cars), the "
        "neutral player (the owner of objects of nobody) or an observer. The engine itself tells them "
        "apart this way: a kill counts in the score only when the dead object's player is a playable side "
        "(Object::scoreTheKill), and a tech building shows as captured only while a playable side owns it "
        "(TechBuildingBehavior). False for no player.";

    inline constexpr std::string_view radarCreateEventHelp =
        "A radar event: a pulsing mark on every player's radar (the minimap) at the object's position, "
        "with the radar's \"RadarEvent\" sound when it first shows, for 4 seconds (Radar::createEvent), as "
        "EA's script action OBJECT_CREATE_RADAR_EVENT makes one. The game makes the same mark for a "
        "beacon a player places (INFORMATION) and for a building under attack (UNDER_ATTACK). A player "
        "sees the mark only while they have a radar (without one the minimap is dark), but the space "
        "bar (\"view last radar event\") jumps the camera to the newest event with or without one "
        "(BEACON_PULSE excepted). Display only: "
        "it changes nothing in the game itself. The object may be one that did just die or get "
        "destroyed: its position is the one it had.";

    inline constexpr std::string_view radarEventTypeHelp =
        "RadarEventType: the kind of a radar event, which sets its colors on the radar "
        "(radarColorLookupTable in Radar.cpp): CONSTRUCTION light blue, UPGRADE purple, UNDER_ATTACK red, "
        "INFORMATION and BEACON_PULSE yellow (BEACON_PULSE drawn as a beacon's pulse), INFILTRATION "
        "cyan, BATTLE_PLAN white, STEALTH_DISCOVERED and STEALTH_NEUTRALIZED green, FAKE not drawn at "
        "all (only the space bar's jump). EA's scripts offer CONSTRUCTION, UPGRADE, UNDER_ATTACK and "
        "INFORMATION. The names are the engine's enumerators (Radar.h) without RADAR_EVENT_.";

    inline constexpr std::string_view noObjectHelp =
        "No object: the object ID that names no object (the engine's INVALID_ID, 0). An object variable "
        "starts from it (variable object Creature = no_object()), and Creature == no_object() asks whether it "
        "holds one. Every object the engine gives a trigger is an ID: an object that died or left the map no "
        "longer resolves, and every function treats it as no object. IDs are never handed out twice in one "
        "game, so a kept ID never names another object later.";

    inline constexpr std::string_view objectNamedHelp =
        "The placed object of the map with that name: the name given to it in the map editor (its "
        "objectName property, what EA's scripts call a named unit). Looked up each time it runs, through the "
        "engine's named objects (ScriptEngine::getUnitNamed), because the map's objects do not exist yet when "
        "the map's triggers load: so it cannot be a variable's initial value; set the variable in map.init "
        "instead (set Creature = object_named(\"Creature\")). No object when the map has none of that name any "
        "more (it was destroyed). A name no placed object of the map has is an error in the editor and at "
        "the load.";

    inline constexpr std::string_view positionHelp =
        "A point of the map on the ground, in whole world units (a map cell is 10 units; the map's corner of "
        "the playable area is 0, 0, the border lies below 0 and past the size). Made by waypoint(\"Name\"), "
        "object.position(object) and no_position(); == compares two points, distance(from, to) measures between "
        "them. The height is not part of it. Each of x and y is a 16-bit number, -32767 to 32767: every map "
        "fits many times over.";

    inline constexpr std::string_view noPositionHelp =
        "No position: a value that is no point of any map (x and y both -32768, below every real point). "
        "object.position gives it for no object (one that died or left the map), so a trigger can tell "
        "\"nowhere\" from a real place: Point == no_position(). A position variable may start from it. "
        "distance with it gives -1. A wave sent to it goes nowhere instead of to a corner of the map.";

    inline constexpr std::string_view waypointHelp =
        "The point of a waypoint of the map: the waypoint named so in the map editor (its waypointName, what "
        "EA's scripts call a waypoint, the start positions Player_1_Start ... included), cut to whole world "
        "units. Waypoints are map data that exist when the map's triggers load (TerrainLogic reads them first), "
        "so it is a constant: it may be a variable's initial value (variable position Home = "
        "waypoint(\"Home\")). A name no waypoint of the map has is an error in the editor and at the load.";

    inline constexpr std::string_view objectPositionHelp =
        "Where the object is now: its position on the map (Object::getPosition), x and y cut toward zero to "
        "whole world units, the same rule as area.contains. Read each time it runs; the height is left out. "
        "no_position() for no object (it died or left the map): compare with it before sending anything there.";

    inline constexpr std::string_view distanceHelp =
        "The distance between two positions on the ground in whole world units (a map cell is 10): the square "
        "root of dx * dx + dy * dy rounded down, computed with integers only, so every computer gets the same "
        "number. -1 when either is no_position(). Compare it with a number: distance(object.position(Unit), "
        "waypoint(\"Home\")) < 300.";

    inline constexpr std::string_view objectCreateHelp =
        "A new object of the type for the player, as if it were built there now by nobody: ThingFactory::newObject in "
        "the player's default team, on the ground at the point, facing east (angle 0), at once complete. A building "
        "stands exactly at the point; a unit or any other object at the free spot nearest to it, so that units "
        "created at one point stand side by side, not on each other. The player "
        "counts it as built (units built or buildings built in the score), a building gives its power, its "
        "create modules run as for a built one, but it is free: no money is taken and none counts as money spent. "
        "MaxSimultaneousOfType and the prerequisites are not checked (a map's hero comes back after he died). "
        "Stands as an action line, or gives the object: set Wave = object.create(...). It makes nothing and gives "
        "no_object() for no player, no_position() or an object type the game does not have.";

    inline constexpr std::string_view defeatPlayerHelp =
        "The player loses the game (VictoryConditions), in this frame on every computer, the way a player with nothing "
        "left loses by the engine's victory: everyone reads that he has been defeated, the map is revealed to him, "
        "then "
        "Player::killPlayer: his units and buildings die and he watches the rest of the game. The game ends with the "
        "victory and defeat screens when one alliance is left (its defeated players win with it). This is how a map "
        "with the rule victory = triggers decides who loses: there the engine never defeats a player for having "
        "nothing left, only player.defeat, a surrender or leaving the game do. With the engine's victory it defeats "
        "the player too. Only the players of the game's slots: nothing for no player, the neutral or the civilian "
        "player, an observer, a player already defeated, or in a mission of a campaign.";

    inline constexpr std::string_view objectAttackHelp =
        "The object attacks the target until one of them dies or it is given another order: the attack of a "
        "player's right click, not a forced one. Only a target the player could order it to attack: an enemy (by the "
        "players' relationship) that its weapons can hit (no anti-air: nothing on a flying aircraft), not hidden "
        "inside a container; it does nothing when the target is not an enemy (an ally, its own player's object, a "
        "neutral). Then, as EA's scripts give an order, it leaves its group, takes its normal locomotor set and gets "
        "AIUpdateInterface::aiAttackObject(target, no limit of shots, CMD_FROM_SCRIPT). The order is given at the end "
        "of the trigger pass, or at the end of the logic frame when a trigger of an object event gives it (the engine "
        "is then inside the work that raised the event), on every computer at the same moment. Nothing for no "
        "object, an object or target that is dead or destroyed, an object inside a transport, a building or a tunnel "
        "(a player cannot select it there either), an object without AI (most buildings) or the object itself as "
        "its target.";

    inline constexpr std::string_view objectStopHelp =
        "The object stops what it does and stands idle, as EA's script NAMED_STOP does: "
        "AIUpdateInterface::aiIdle(CMD_FROM_SCRIPT). Like any idle unit it may still fire at enemies in its range by "
        "itself. The order is given at the end of the trigger pass, or at the end of the logic frame when a trigger "
        "of an object event gives it, on every computer at the same moment. Nothing for no object, a dead or "
        "destroyed one, one inside a transport, a building or a tunnel, or one without AI.";

    inline constexpr std::string_view objectMoveToHelp =
        "The object moves to the point (on the ground there), as EA's script MOVE_NAMED_UNIT_TO does for a waypoint: "
        "its waypoint queue is cleared, it leaves its group, takes its normal locomotor set and gets "
        "AIUpdateInterface::aiMoveToPosition(CMD_FROM_SCRIPT); the pathfinder takes it to the nearest place it can "
        "reach. The order is given at the end of the trigger pass, or at the end of the logic frame when a trigger of "
        "an object event gives it, on every computer at the same moment. Nothing for no object, no_position(), a "
        "dead or destroyed object, one inside a transport, a building or a tunnel, or one without AI.";

    inline constexpr std::string_view sideHelp =
        "A side: the Side of a player's PlayerTemplate (PlayerTemplate.ini), what the engine's own code asks of a "
        "player "
        "(Player::getSide). Every faction has its own: \"America\", \"China\", \"GLA\", and each general of Zero Hour "
        "another (\"AmericaLaserGeneral\", \"ChinaTankGeneral\", \"GLAToxinGeneral\", ...; the BaseSide those share, "
        "USA, China or GLA, is not this), then \"Civilian\" and \"Observer\". side(\"America\") names one, "
        "player.side(player) gives the side the player plays, and == compares two. The neutral player and no player "
        "have no side: theirs equals no side(...) of a name.";

    inline constexpr std::string_view difficultyHelp =
        "A difficulty, the engine's GameDifficulty: easy, medium or hard (the lobby's Easy, Medium and Hard computer). "
        "player.difficulty(player) gives the player's (Player::getPlayerDifficulty): a computer's is the one its slot "
        "was set to, also for a computer the map drives (controller = map), whose difficulty no brain uses; a human's "
        "is the game's (medium in a skirmish and a network game; the chosen one in a mission of a campaign). No player "
        "has none: his equals no difficulty(...) of a name. difficulty(\"hard\") names one, == compares two. The names "
        "are the ones of a map's slot rules (difficulty = easy, medium or hard), in lower case; the engine's "
        "DIFFICULTY_NORMAL is medium.";

    inline constexpr std::string_view areAlliesHelp =
        "Whether the two players are allies: each one's relationship to the other is ALLIES "
        "(Player::getRelationship, both ways), the test the engine's victory uses for an alliance "
        "(VictoryConditions). The players of one team in the lobby are allies. A player is not his own ally, and no "
        "player is nobody's: false for the same player twice and for no player. Read at the moment of the call.";

    inline constexpr std::string_view objectAttackMoveToHelp =
        "The object goes to the point (on the ground there) and fights on the way: the attack-move of a player's "
        "A-click. It attacks the enemies it meets (those its weapons can hit, by its mood, as an idle unit picks its "
        "targets), then goes on to the point; at the point it stands. The point is any position: a constant, "
        "waypoint(\"...\"), object.position(...) of another object, a position variable. Given as EA's scripts give "
        "an order: its waypoint queue is cleared, it leaves its group, takes its normal locomotor set, its temporary "
        "weapon lock is released (as the player's attack-move does), then AIUpdateInterface::aiAttackMoveToPosition"
        "(NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT). The order is given at the end of the trigger pass, or at the end of "
        "the logic frame when a trigger of an object event gives it, on every computer at the same moment. Nothing "
        "for no object, no_position(), a dead or destroyed object, one inside a transport, a building or a tunnel, "
        "or one without AI or that cannot move (a building).";

    inline constexpr std::string_view objectAttackMovePathHelp =
        "The object follows the waypoint path that starts at the named waypoint and fights on the way: the attack-"
        "move along a path. The path is the waypoints linked from that one in the map editor (each to the next; "
        "where a waypoint links to several, the engine picks one at random, never the one it came from when there "
        "is another, the same on every computer), to its last waypoint, where it stands. It attacks the enemies it "
        "meets (those its weapons can hit, by its mood), "
        "then goes back to the path and on. It goes to the named waypoint first, wherever it stands. Given as EA's "
        "scripts give an order: its waypoint queue is cleared, it leaves its group, takes its normal locomotor set, "
        "its temporary weapon lock is released, then AIUpdateInterface::aiAttackFollowWaypointPath(NO_MAX_SHOTS_LIMIT, "
        "CMD_FROM_SCRIPT), each unit on its own (not as a team). The name is written in quotes: a name no waypoint of "
        "the map has is an error in the editor and at the load. The order is given at the end of the trigger pass, "
        "or at the end of the logic frame when a trigger of an object event gives it, on every computer at the same "
        "moment. Nothing for no object, a dead or destroyed object, one inside a transport, a building or a tunnel, "
        "or one without AI or that cannot move (a building).";

    inline constexpr std::string_view fixedHelp =
        "A decimal number: 1.5, 0.25, -2.0. Written with a point and at most 4 digits after it, from -32768.0 to "
        "32767.9999. Inside it is a whole number of 1/65536 steps (fixed point, Q16.16), never a floating point "
        "number, so every computer of a game gets the very same value. + - * / and the comparisons work on two "
        "fixed numbers; * and / round to the nearest step (exactly halfway: to the even one); a result outside the "
        "range or a division "
        "by zero stops the trigger with an error, as for integers. An integer written as a number where a fixed "
        "number is expected is one (F * 2 is F * 2.0); an integer value becomes one only with fixed(n).";

    inline constexpr std::string_view objectDidFinishFightHelp =
        "An object on an attack-move has finished a fight and goes on with its order: the moment the engine's "
        "attack-move states (AIAttackMoveToState for object.attack_move_to and a player's A-click, "
        "AIAttackFollowWaypointPathState for object.attack_move_path and EA's path orders) see their attack, started "
        "by the object itself on the way, end (its target died, went out of sight or out of reach) and no new target "
        "is in sight, so the object takes up its way again: the engine has just computed its path back to its goal "
        "(the point, or the waypoint of its path it was walking to, object.current_waypoint). An order given now "
        "replaces that way. A fight that ends with a new target at once is not finished: the object fights on, and the "
        "event comes when the last one ends. A fight of an object without such an order (one idle, guarding, or "
        "told to attack one target) does not fire it. "
        "Gives event.object() (the object that goes on).";

    inline constexpr std::string_view objectFacingAngleHelp =
        "The direction the object faces now (Object::getOrientation), in radians as a decimal number: 0 is east (along "
        "the map's x), a quarter turn (1.5708) north (along y), counterclockwise; from -3.1416 (west) to 3.1416 "
        "(west), cut toward zero to the steps of a decimal number (1/65536). math.rad_to_deg makes degrees of it. "
        "Read each time it runs; 0.0 for no object.";

    inline constexpr std::string_view objectCurrentWaypointHelp =
        "The waypoint the object is walking to on its waypoint path now, as a position (its point in whole world "
        "units, the same value as waypoint(\"Name\") of that waypoint, so object.current_waypoint(Unit) == "
        "waypoint(\"Bend\") tells which one): the path of object.attack_move_path or of EA's path orders (follow and "
        "attack-follow a waypoint path, as a unit or as a team), also during a fight on the way, when the object goes "
        "back to it after the fight. no_position() for no object and for an object that follows no waypoint path "
        "now (idle, on another order, at the end of its path). Read each time it runs.";

    inline constexpr std::string_view angleConversionHelp =
        "Degrees and radians of an angle as decimal numbers: math.deg_to_rad(180.0) is pi (3.1416), "
        "math.rad_to_deg(1.0) is 57.2958, each to the nearest step of a decimal number (1/65536), so a way there and "
        "back may differ by a step or two. Computed with integers only (pi as 103993 / 33102), so every computer gets "
        "the same number. A result past the largest decimal number (32767.9999 degrees, about 572 radians, either "
        "way) is held at that end.";

    inline constexpr std::string_view fixedOfIntegerHelp =
        "The integer as a decimal number: fixed(3) is 3.0. The way to use an integer value (a variable, a count) "
        "with fixed numbers, which never mix with integers by themselves. The integer must be from -32768 to "
        "32767, the whole numbers a fixed number holds; another one stops the trigger with \"value out of "
        "range\" (a constant one is an error in the editor and at the load).";

    inline constexpr std::string_view waitHelp =
        "Waits that many seconds of game time, then the trigger goes on with its next action (Warcraft III's "
        "\"Wait\"). The seconds are a decimal number: wait(1.5), wait(2), wait(Pause). The game counts 30 logic "
        "frames a second, so a wait lasts the seconds times 30 frames, rounded up: wait(0.05) is 2 frames, never "
        "less than 1. 0 seconds or less stops the trigger with \"value out of range\". The waiting run resumes in "
        "the trigger pass of its frame, after the Map initialization and periodic triggers, in the order the runs "
        "began to wait; meanwhile the trigger can run again (several runs may wait at once), and turning it off "
        "stops only its new runs. The event's answers stay the event's: event.object() and the other objects give "
        "no object when they are gone from the game by then. A run started inside another run's action waits on "
        "its own: the other run goes on at once. Saved and loaded with the game.";

    inline constexpr std::string_view playSoundHelp =
        "Plays an audio event by its name, as EA's PLAY_SOUND_EFFECT: one of the game's sounds (SoundEffects.ini, "
        "Voice.ini, Speech.ini) or one the map carries (the editor's map.audio.add: audio/sounds/<Name>.wav, known by "
        "<Name> while the map is played). Every player hears it at its own volume, wherever his camera is. It is "
        "what each computer hears, not part of the game: no logic reads it, every computer plays it for itself in "
        "the same frame, the logic CRC and the replays stay as they are (the sound's random choices are each "
        "computer's own, as for the sounds of the interface). A name the game does not know plays nothing; a music "
        "track is no sound here (music.play plays it).";

    inline constexpr std::string_view playSoundForPlayerHelp =
        "The sound of sound.play, heard only on the computer of that player: the others hear nothing. Nothing for no "
        "player.";

    inline constexpr std::string_view playSoundAtHelp =
        "The sound of sound.play from a point of the map (positional, as EA's PLAY_SOUND_EFFECT_AT at a waypoint): "
        "every player hears it as loud as his camera is near the point, not at all far away. "
        "sound.play_at(\"Sound\", object.position(Unit)) plays it where the unit is now. Nothing for no position.";

    inline constexpr std::string_view playMusicHelp =
        "Plays a music track instead of the background music, as EA's MUSIC_SET_TRACK: one of the game's tracks "
        "(Music.ini) or one the map carries (audio/music/<Name>.mp3 or .wav, map.audio.add). The background music "
        "stops (fading out) and the track plays once, for every player. While it plays, the music EA's scripts choose "
        "(the skirmish music, a mission's tracks) is not played, only remembered: music.restore() plays it again. "
        "Another music.play plays another track instead. What each computer hears, not part of the game: the logic "
        "CRC and the replays stay as they are. Saved and loaded with the game. A name the game does not know as a "
        "music track plays nothing and stops nothing.";

    inline constexpr std::string_view restoreMusicHelp =
        "Ends music.play: its track stops (fading out) and the background music plays again, the track EA's scripts "
        "chose last, from its start; the skirmish music goes on with its next tracks from there. Nothing when no "
        "track of music.play plays.";

    inline constexpr std::string_view playerDidGainLevelHelp =
        "A player's general reached his next level (Player::setRankLevel; EA calls the level a rank): the general's "
        "experience of the player's kills (each object type's SkillPointValue, by default its ExperienceValue) "
        "reached the next level's SkillPointsNeeded. Experience raises it one level at a time, so a kill worth two "
        "levels raises it twice, the lower level first (EA's script action that sets a level raises it once); "
        "event.player() is the player, player.level(event.player()) the level he has now. The levels are the game's "
        "Rank.ini, or the map's own: the map's INI may change them and add more after "
        "the game's (Rank 6, Rank 7, ...), for this map only. The level is the player's: it is kept when the hero "
        "dies, unlike an object's veterancy. Not raised when a game is loaded, nor when a level is taken away (EA's "
        "script actions can do that).";

    inline constexpr std::string_view playerLevelHelp =
        "The general's level of the player (Player::getRankLevel; EA calls it his rank): 1 when the game starts, one "
        "more each time his experience reaches the next level of the game's Rank.ini or of the map's INI "
        "(player.did_gain_level). It is the player's, kept when the hero dies, unlike an object's veterancy (veteran, "
        "elite, heroic), which a new object starts without. 0 for no player.";

    inline constexpr std::string_view objectSetMaxHealthHelp =
        "Sets the object's maximum health (BodyModule::setMaxHealth), as the hero of a map grows with his level: "
        "object.set_max_health(Hero, 200 + 50 * (player.level(player(1)) - 1)). The health is the object's without "
        "its veterancy: a veteran's, elite's or heroic's bonus (GameData.ini, HealthBonus_Veteran ...) is added on "
        "top of it, and still when the object gains veterancy later. The object keeps the same share of its maximum "
        "health (half of 200 is 100, half of 400 is 200), so a hurt hero stays as hurt and a whole one whole. "
        "Saved and loaded with the game. Nothing for no object.";

    inline constexpr std::string_view objectSetDamageBonusHelp =
        "Sets the object's damage bonus: its weapons deal that many percent more damage (10 is 110%, -50 half), as "
        "the hero of a map grows with his level: object.set_damage_bonus(Hero, 10 * (player.level(player(1)) - 1)). "
        "It adds to the other bonuses of its weapons (WeaponBonus: veterancy, upgrades, the general's powers) as EA "
        "adds them to each other: a veteran's +10% (GameData.ini) and this +30% are +40%. A new bonus replaces the old "
        "one, 0 is none "
        "(every object's at the start). Saved and loaded with the game. Nothing for no object.";

    inline constexpr std::string_view playerAddMoneyHelp =
        "Gives the player money, as EA's script action PLAYER_GIVE_MONEY (Money::deposit): his money in the control "
        "bar rises by the amount and his computer plays the money sound, as for a crate of money. A negative amount "
        "takes money away (Money::withdraw), never below 0: a player cannot go into debt. A hero map's income by the "
        "minute: player.add_money(player(1), 50) every 30 seconds (time.every(30)). Saved and loaded with the game. "
        "Nothing for no player.";

    inline constexpr std::string_view playerMoneyHelp =
        "The money the player has now (Money::countMoney), the number in his control bar: what the slot gave him at "
        "the start, plus what he earned (supplies, oil derricks, crates, a cash bounty, player.add_money), less what "
        "he spent. 0 for no player.";

    inline constexpr std::string_view objectDidBuyItemHelp =
        "A hero got an item: his player selected a shop (an object with a ShopBehavior, his own or his ally's) and "
        "clicked one of its item buttons (PURCHASE_ITEM) while the hero (an object with an InventoryBehavior) was "
        "within the shop's radius, with room for the item and the money for it (the item's Upgrade BuildCost). The "
        "money is paid and the item is in the hero's inventory: event.object() is the hero, "
        "object.item_charges(event.object(), \"Upgrade_CorridorsHealKit\") its charges now. Not raised for a refused "
        "purchase (no hero near the shop, no room, not enough money) nor when a game is loaded.";

    inline constexpr std::string_view objectItemChargesHelp =
        "The charges left of the item (its Upgrade's name in the map's INI) in the object's inventory "
        "(InventoryBehavior): a heal kit bought twice and used once has 1. A permanent item (an air strike with a "
        "cooldown, a passive item as the camouflage) the object owns gives 1, an item it does not own 0, as an "
        "object without an inventory or no object. An item is used up when its last charge is used: its slot is "
        "free again.";

    inline constexpr std::string_view playerTakeInventoryHelp =
        "The player keeps the items of the object's inventory (InventoryBehavior), as a Dota hero's stay with him "
        "while he is dead: each item with its slot, its charges and the frame its power is ready again, so its "
        "cooldown goes on running. The object has none left and loses their upgrades (what they gave it stays, as "
        "with a used-up item). For a respawned hero, a new object: player.take_inventory(player(1), event.object()) "
        "in object.did_die, then player.give_inventory(player(1), Hero) once the new hero is made. Added to what the "
        "player keeps already. Saved and loaded with the game. Nothing for no player, no object or an object "
        "without an inventory.";

    inline constexpr std::string_view playerGiveInventoryHelp =
        "The items the player keeps (player.take_inventory) go to the object's inventory (InventoryBehavior): each "
        "into the slot it was in, or the first free slot of its kind, or its charges onto the same item the object "
        "has, up to its stack limit. An item in a slot gives its upgrade again (a passive item's effect, the "
        "camouflage's stealth) and its power is ready at the frame it was (a cooldown that ran out while the hero "
        "was dead is over). The items with no room stay with the player. Nothing for no player, no object or an "
        "object without an inventory.";

    inline constexpr std::string_view playerSetCashBountyHelp =
        "Sets the player's cash bounty, the GLA's Cash Bounty without the general's power (Player::setCashBounty): "
        "each enemy object his objects kill pays him that many percent of its cost, rounded up "
        "(Player::doBountyForKill: an enemy Ranger of 225 pays 45 at 20 percent). The kill is his whose object "
        "killed it, the last hit: a hero's kill pays the hero's player, a tower's kill the tower's. Only enemies of a "
        "playable side pay, not one under construction. The game shows the money (+$45) floating over the killer to "
        "each player who sees that place, as EA's Cash Bounty, or only to the player who got it when the map's "
        "map.ini has GameData CashBountyTextForReceiverOnly = Yes. A new share replaces the old one, 0 is none (every "
        "player's at the start; the GLA's Cash Bounty power sets it too). Saved and loaded with the game. Nothing for "
        "no player.";

    inline constexpr std::string_view moveCameraHelp =
        "Moves the camera of the player to the point in that many seconds of real time (EA's MOVE_CAMERA_TO, "
        "View::moveCameraTo): it glides there in a straight line, keeps its angle, height and zoom, and stops there; "
        "the player may scroll away again at once. The ease times make it start slowly (the first ease_in seconds) and "
        "stop slowly (the last ease_out seconds); 0.0 moves at one speed. 0.0 seconds or less puts it there at once. "
        "An ease time below 0.0 is 0.0, one longer than the move is as long as the move, and ease_out is cut so that "
        "both fit into the move. Only the computer of that player moves its camera: what it sees, not part of the "
        "game, so the logic CRC and the replays stay as they are. Nothing for no player or no position.";

    inline constexpr std::string_view objectSelectHelp =
        "Selects the object for the player who controls it, alone: what he had selected is no longer selected. As "
        "EA's OBJECT_FORCE_SELECT, and as his own click on it: his next orders go to it, so object.select(Hero) right "
        "after object.create gives the player his hero ready to command. Only the computer of that player selects it; "
        "the selection reaches the game as his click's does (his selection message, kept in the replay), so every "
        "computer and the replays stay the same. Nothing when the object is gone, has no player or cannot be selected.";
}
