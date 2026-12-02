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
        "object is still "
        "whole and on the map: its position, owner, container and modules are as they were. Its die "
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
        "different remains. The names are the engine's own (TheDeathNames).";

    inline constexpr std::string_view killScoredHelp =
        "Whether the killer's player counted this death in its score as an object destroyed, exactly as "
        "the engine decides it at the death (Object::scoreTheKill, then ScoreKeeper::addObjectDestroyed; "
        "taken from there, not worked out again). It is true only when there is a killer of another "
        "player who is an enemy of the dead object's player, that player is a playable side (not "
        "civilians or observers), the object is not KindOf IGNORED_IN_GUI, scoring is on, the object is "
        "not UNDER_CONSTRUCTION, and it is a STRUCTURE with KindOf SCORE or SCORE_DESTROY, or INFANTRY or "
        "VEHICLE with SCORE or SCORE_DESTROY. False for a death without a killer (a script's kill).";
}
