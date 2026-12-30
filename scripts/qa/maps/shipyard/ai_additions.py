#!/usr/bin/env python3
"""The computer players' ship teams and scripts for a map with tech shipyards (END-SHIPYARD-DESIGN.md 10.8).

    ai_additions.py <out.json> [<run scripts.json>]

Writes the spec add_map_scripts.py takes: for every playable skirmish side of a map made with map.new
(Skirmish<Faction>, the generals' sides too; not the Boss General) three teams and their scripts, in a script group
"[END additions] ships" on that side, which the engine adds on top of the stock skirmish scripts
(Core/GameEngine/Include/GameLogic/SkirmishScriptAdditions.h). With a run's scripts (a list, as runs.json has them)
they are written into the same spec.

The stock skirmish scripts already capture a tech shipyard near the computer's base (its tech building capture teams,
with the map's InnerPerimeter / OuterPerimeter areas); the engine lets a captured shipyard build a team's ships
(AIPlayer::findFactory). The teams:
  - "<side> END Ship Gunboats": gunboats that hunt (TEAM_HUNT) once built;
  - "<side> END Ship Battleship": a battleship that hunts;
  - (30/12/2026, the owner's playtest on Bay of Pigs: a battleship hunted once, when built, then stood at its shipyard
    for 10 minutes) both ship teams hunt again on every attack wave, as the side's tanks do. The stock skirmish scripts
    send the army in waves: "<faction> <difficulty> Attack Wave <n> Execute" raises the flag _LAUNCH_ATTACK (again and
    again: every 210 s on Easy, 90 s then 60 s on Normal, 30 s on Hard, once the counter _ESCALATION is high enough)
    and "Reset Attack Flag" lowers it the next frame; a wave team's generic script "<faction> Attack Sequence Center"
    (or Flank, Back) sees it and the team hunts (Team::updateGenericScripts, every frame). The ship teams get such a
    generic script of their own, "<side> END Ships Attack Wave": on _LAUNCH_ATTACK they hunt. A hunt ends when no
    enemy is left in the ship's reach (AIHuntState: the ship goes idle where it is), so a ship without it never moved
    again; the team still lived, so no other was built;
  - (06/12/2026, the owner's wish after a playtest) once the side has lost every shipyard it had: its superweapon is
    built (SKIRMISH_BUILD_BUILDING; the stock scripts fire it when ready) and a GLA side fires its Sneak Attack when it
    has the power and it is ready; its land units defend (with the engine's hunt that skips what they cannot reach);
  - (06/12/2026) EndTechShipyard in the stock tech capture team's attack priority set, at the priority of its "Tech
    Buildings" (5000): on a map with derricks the team took only the derricks of its list, never a shipyard;
  - "<side> END Ship Invasion": a transport and the side's basic infantry, steps keyed on the team's state
    (TEAM_SET_STATE / TEAM_STATE_IS):
    1. built (its create script): it gathers in the player's own base (TEAM_GUARD_AREA of [Skirmish]MyInnerPerimeter,
       on land; the transport leaves the water by a beach);
    2. all of it there (a generic script of the team): it stops and the infantry boards (TEAM_LOAD_TRANSPORTS);
    3. boarded, the team goes idle (its idle script): to the enemy's command center (an object type list of every
       side's, in [Skirmish]EnemyOuterPerimeter), across the water and up a beach;
    4. the transport in [Skirmish]EnemyInnerPerimeter (a generic script; the outer perimeter takes in the beach and
       some water, too early to unload): the team unloads (TEAM_EXIT_ALL), hunts (TEAM_HUNT) and joins the side's
       landed team (TEAM_MERGE_INTO_TEAM into "<side> END Ship Landed", never built itself, not recruitable). Before
       15/12/2026 the transport stayed in the invasion team and so in the enemy's base, empty, for the rest of the game
       (the owner's playtest on Bay of Pigs), and no other invasion was built while that team lived.
    6. (15/12/2026) the landed team has EA's team option "Transports Return" (teamTransportsReturn): once its transport
       is empty, the engine takes it into the player's own team and sends it home, to the nearest shipyard the player
       holds, else to its base (AIPlayer::sendEmptyTransportsHome). The invasion team is gone with the merge, so the
       next one is built (one at a time, as before); it takes the transport back from the player's own team instead of
       building one (Team::tryToRecruit), the transport comes to the base, the new infantry boards and it sails again.
       With no shipyard left the next invasion is not built and the transport waits at home.
    5. (11/12/2026, the owner's playtest: Red Guards walked to the shore and stood there) the transport lost before the
       team landed (a generic script: Gathering, Loading or Sailing, and the player owns no transport): the infantry
       left on its own shore cannot cross, yet step 3 sent it to the enemy's command center, and the pathfinder walked
       it to the nearest shore, again each time it went idle. Now it hunts (only what it can reach: AIHuntState's
       PartitionFilterReachableTarget) and joins the player's own team (TEAM_MERGE_INTO_TEAM into team<side>), out of
       the invasion team and its idle script; the empty team lets the next invasion be built.
Every count and priority is a placeholder for the playtest: the production numbers are those of the stock team
"USA Tech Capture Big OFF" (priority 50, -20 on a failure, one at a time), the sizes our own first guess.
"""
import json
import sys

GROUP = "[END additions] ships"

# The stock skirmish scripts' attack priority set of each faction's tech capture team ("USA Tech Building Priority", set
# to 5000 for the object list "Tech Buildings": TechOilDerrick, TechHospital, ...; no shipyard). Each side's additions
# give EndTechShipyard the same priority, so the team captures a shipyard like any tech building (nearest first).
TECH_BUILDING_PRIORITY_SETS = {"SkirmishAmerica": "USA Tech Building Priority",
                               "SkirmishChina": "China Tech Building Priority",
                               "SkirmishGLA": "GLA Tech Building Priority"}
TECH_BUILDING_PRIORITY = 5000

# Side -> its superweapon building (the faction's, with the general's prefix). Built once the side has lost the shipyards
# it had: across water there is nothing else left to attack with (the owner's wish, 06/12/2026).
SUPERWEAPONS = {
    "SkirmishAmerica": "AmericaParticleCannonUplink",
    "SkirmishAmericaSuperWeaponGeneral": "SupW_AmericaParticleCannonUplink",
    "SkirmishAmericaLaserGeneral": "Lazr_AmericaParticleCannonUplink",
    "SkirmishAmericaAirForceGeneral": "AirF_AmericaParticleCannonUplink",
    "SkirmishChina": "ChinaNuclearMissileLauncher",
    "SkirmishChinaTankGeneral": "Tank_ChinaNuclearMissileLauncher",
    "SkirmishChinaInfantryGeneral": "Infa_ChinaNuclearMissileLauncher",
    "SkirmishChinaNukeGeneral": "Nuke_ChinaNuclearMissileLauncher",
    "SkirmishGLA": "GLAScudStorm",
    "SkirmishGLAToxinGeneral": "Chem_GLAScudStorm",
    "SkirmishGLADemolitionGeneral": "Demo_GLAScudStorm",
    "SkirmishGLAStealthGeneral": "Slth_GLAScudStorm",
}
SNEAK_ATTACK = "SuperweaponSneakAttack"  # GLA's general's power: a tunnel in the enemy's base
EQUAL = 2  # Parameter COMPARISON (Scripts.h)

# Side -> its basic infantry (the barracks' first unit of that side).
SIDES = {
    "SkirmishAmerica": "AmericaInfantryRanger",
    "SkirmishAmericaSuperWeaponGeneral": "SupW_AmericaInfantryRanger",
    "SkirmishAmericaLaserGeneral": "Lazr_AmericaInfantryRanger",
    "SkirmishAmericaAirForceGeneral": "AirF_AmericaInfantryRanger",
    "SkirmishChina": "ChinaInfantryRedguard",
    "SkirmishChinaTankGeneral": "Tank_ChinaInfantryRedguard",
    "SkirmishChinaInfantryGeneral": "Infa_ChinaInfantryMiniGunner",
    "SkirmishChinaNukeGeneral": "Nuke_ChinaInfantryRedguard",
    "SkirmishGLA": "GLAInfantryRebel",
    "SkirmishGLAToxinGeneral": "Chem_GLAInfantryRebel",
    "SkirmishGLADemolitionGeneral": "Demo_GLAInfantryRebel",
    "SkirmishGLAStealthGeneral": "Slth_GLAInfantryRebel",
}

# (07/12/2026) Side -> its barracks. The owner's playtest of 07/12/2026 (a USA Superweapon General computer, Medium): the
# computer took no shipyard and no derrick in 23 minutes. Its stock scripts never built a Barracks (that general's build
# list leaves it to a script, and none fired: also not in 23 headless minutes on this map, nor on EA's Tournament Desert),
# and the stock tech capture team needs one; a plain USA computer with a Barracks took nothing in 11 minutes either (on
# Tournament Desert neither), while China's took both shores' derricks and shipyards. So every side gets its own way to
# a shipyard: a Barracks when it has none, the capture upgrade, and a small capture team that hunts shipyards only.
BARRACKS = {
    "SkirmishAmerica": "AmericaBarracks",
    "SkirmishAmericaSuperWeaponGeneral": "SupW_AmericaBarracks",
    "SkirmishAmericaLaserGeneral": "Lazr_AmericaBarracks",
    "SkirmishAmericaAirForceGeneral": "AirF_AmericaBarracks",
    "SkirmishChina": "ChinaBarracks",
    "SkirmishChinaTankGeneral": "Tank_ChinaBarracks",
    "SkirmishChinaInfantryGeneral": "Infa_ChinaBarracks",
    "SkirmishChinaNukeGeneral": "Nuke_ChinaBarracks",
    "SkirmishGLA": "GLABarracks",
    "SkirmishGLAToxinGeneral": "Chem_GLABarracks",
    "SkirmishGLADemolitionGeneral": "Demo_GLABarracks",
    "SkirmishGLAStealthGeneral": "Slth_GLABarracks",
}
# The capture ability of each faction's infantry (the stock "... Tech Building Capture Orders" scripts' buttons).
CAPTURE_BUTTONS = {"SkirmishAmerica": "Command_AmericaRangerCaptureBuilding",
                   "SkirmishChina": "Command_ChinaInfantryRedGuardCaptureBuilding",
                   "SkirmishGLA": "Command_GLAInfantryRebelCaptureBuilding"}
CAPTURE_UPGRADE = "Upgrade_InfantryCaptureBuilding"
# The capture team's own attack priority set: shipyards only, so it leaves the derricks to the stock team. A priority
# of 0 is no target of a capture hunt (CommandButtonHuntUpdate::scanClosestTarget), yet a type the set does not name
# has the set's default priority, 1 (AttackPriorityInfo): the set's default is 0 (13/12/2026: the owner's online game,
# the team went on from the shipyards to his Power Plant).
SHIPYARD_CAPTURE_PRIORITY_SET = "END Shipyard Capture Priority"
SHIPYARD_CAPTURERS = 2

# Placeholders for the playtest.
GUNBOATS = 2
BATTLESHIPS = 1
INVASION_INFANTRY = 4
PRIORITY = 50
FAILURE_DECREASE = 20
ALL_SURFACES = 3  # SURFACES_ALLOWED: ground and air
GREATER_EQUAL = 3  # Parameter COMPARISON (Scripts.h)

THIS_TEAM = "<This Team>"
# The stock skirmish scripts' attack wave flag (each side's "Attack Waves" group raises it, "Reset Attack Flag" lowers it).
LAUNCH_ATTACK = "_LAUNCH_ATTACK"
# (15/12/2026) The team an invasion joins once landed: its infantry fights on there, its transport goes home.
LANDED = "END Ship Landed"
ENEMY_BASE = "[Skirmish]EnemyOuterPerimeter"
ENEMY_INNER = "[Skirmish]EnemyInnerPerimeter"
# (07/12/2026) The invasion gathers and boards in the inner perimeter, on land: the outer one takes in the beach and some
# water, and a transport built after its infantry (since ships cost their price and build time, the owner's playtest of
# 07/12/2026) met it there while still afloat at the beach, the infantry could not board and it sailed alone.
MY_INNER = "[Skirmish]MyInnerPerimeter"
# Where an invasion sails to: the enemy's command center (an object type list of every playable side's).
LANDING_TARGETS = "END landing targets"
COMMAND_CENTERS = ["AmericaCommandCenter", "AirF_AmericaCommandCenter", "Lazr_AmericaCommandCenter",
                   "SupW_AmericaCommandCenter", "ChinaCommandCenter", "Infa_ChinaCommandCenter", "Nuke_ChinaCommandCenter",
                   "Tank_ChinaCommandCenter", "GLACommandCenter", "Chem_GLACommandCenter", "Demo_GLACommandCenter",
                   "Slth_GLACommandCenter"]


def team(side, name, units, on_create, condition, hooks=(), on_idle="", transports_return=False):
    values = {
        "teamName": "%s %s" % (side, name),
        "teamOwner": side,
        "teamIsSingleton": False,
        "teamProductionPriority": PRIORITY,
        "teamProductionPrioritySuccessIncrease": 0,
        "teamProductionPriorityFailureDecrease": FAILURE_DECREASE,
        "teamMaxInstances": 1,
        "teamInitialIdleFrames": 0,
        "teamExecutesActionsOnCreate": False,
        "teamDestroyedThreshold": 1.0,
        "teamAggressiveness": 2,
        "teamProductionCondition": condition,
        "teamOnCreateScript": on_create,
        "teamOnIdleScript": on_idle,
        "teamIsAIRecruitable": False,
        "teamAutoReinforce": False,
        "teamTransportsReturn": transports_return,
    }
    for index in range(7):
        unit_type, count = units[index] if index < len(units) else ("", 0)
        if unit_type:
            values["teamUnitType%d" % (index + 1)] = unit_type
        values["teamUnitMinCount%d" % (index + 1)] = count
        values["teamUnitMaxCount%d" % (index + 1)] = count
    for index, hook in enumerate(hooks):
        values["teamGenericScriptHook%d" % index] = hook
    return values


def action(kind, *params):
    return {"type": kind, "params": [list(param) for param in params]}


def inside_entirely(area):
    return {"type": "TEAM_INSIDE_AREA_ENTIRELY",
            "params": [["TEAM", THIS_TEAM], ["TRIGGER_AREA", area], ["SURFACES_ALLOWED", ALL_SURFACES]]}


def state_is(state):
    return {"type": "TEAM_STATE_IS", "params": [["TEAM", THIS_TEAM], ["TEAM_STATE", state]]}


def had_shipyard(side):
    return "%s END had a shipyard" % side


def owns_shipyards(comparison, count):
    return owns("EndTechShipyard", comparison, count)


def of_faction(side, table):
    """The value of the side's faction in a table keyed by the three factions' sides (its generals share it)."""
    for faction, value in table.items():
        if side.startswith(faction):
            return value
    raise ValueError("no entry for %s" % side)


def priority_set(side):
    """The stock tech capture team's attack priority set of the side's faction (its generals share it)."""
    return of_faction(side, TECH_BUILDING_PRIORITY_SETS)


def owns(object_type, comparison, count):
    return {"type": "PLAYER_HAS_OBJECT_COMPARISON",
            "params": [["SIDE", "<This Player>"], ["COMPARISON", comparison], ["INT", count],
                       ["OBJECT_TYPE", object_type]]}


def side_spec(side, infantry):
    """The side's teams and its script groups: the ships' scripts, and the invasion team's idle steps."""
    hunt = "%s END Ships Hunt" % side
    attack_wave = "%s END Ships Attack Wave" % side
    owns_one = "%s END Owns A Shipyard" % side
    gather = "%s END Invasion Gather" % side
    load = "%s END Invasion Load" % side
    sail = "%s END Invasion Sail" % side
    land = "%s END Invasion Land" % side
    stranded = "%s END Invasion Stranded" % side
    no_shipyard = "%s END Owns No Shipyard" % side
    capture = "%s END Shipyard Capture Orders" % side
    teams = [
        team(side, "END Shipyard Capture", [(infantry, SHIPYARD_CAPTURERS)], capture, no_shipyard),
        team(side, "END Ship Gunboats", [("EndShipGunboat", GUNBOATS)], hunt, owns_one, hooks=[attack_wave]),
        team(side, "END Ship Battleship", [("EndShipBattleship", BATTLESHIPS)], hunt, owns_one, hooks=[attack_wave]),
        team(side, "END Ship Invasion", [("EndShipTransport", 1), (infantry, INVASION_INFANTRY)], gather, owns_one,
             hooks=[load, land, stranded], on_idle=sail),
        team(side, LANDED, [], "", "", transports_return=True),
    ]
    scripts = [
        {"name": owns_one, "comment": "The teams' production condition: the player owns a tech shipyard.", "subroutine": True,
         "conditions": [[{"type": "PLAYER_HAS_OBJECT_COMPARISON",
                          "params": [["SIDE", "<This Player>"], ["COMPARISON", GREATER_EQUAL], ["INT", 1],
                                     ["OBJECT_TYPE", "EndTechShipyard"]]}]]},
        {"name": no_shipyard, "comment": "The capture team's production condition: the player owns no tech shipyard.",
         "subroutine": True, "conditions": [[owns_shipyards(EQUAL, 0)]]},
        {"name": capture, "comment": "Built: the team hunts shipyards with its capture ability (only those it can reach: "
                                     "the engine skips the other shore's).", "subroutine": True,
         "actions": [action("TEAM_APPLY_ATTACK_PRIORITY_SET", ("TEAM", THIS_TEAM),
                            ("ATTACK_PRIORITY_SET", SHIPYARD_CAPTURE_PRIORITY_SET)),
                     action("TEAM_HUNT_WITH_COMMAND_BUTTON", ("TEAM", THIS_TEAM),
                            ("COMMANDBUTTON_ALL_ABILITIES", of_faction(side, CAPTURE_BUTTONS)))]},
        {"name": "%s END Shipyard Capture Priority Set" % side,
         "comment": "Once: the capture team's priority set holds the shipyard only (every other type 0: no target).",
         "oneShot": True,
         "actions": [action("SET_DEFAULT_ATTACK_PRIORITY", ("ATTACK_PRIORITY_SET", SHIPYARD_CAPTURE_PRIORITY_SET),
                            ("INT", 0)),
                     action("SET_ATTACK_PRIORITY_THING", ("ATTACK_PRIORITY_SET", SHIPYARD_CAPTURE_PRIORITY_SET),
                            ("OBJECT_TYPE", "EndTechShipyard"), ("INT", TECH_BUILDING_PRIORITY))]},
        {"name": "%s END Barracks For The Shipyards" % side,
         "comment": "Once: no Barracks of its own and no shipyard (the stock scripts of some generals never build one): "
                    "build one, for the capture team and the invasion's transport.", "oneShot": True,
         "conditions": [[owns(BARRACKS[side], EQUAL, 0), owns_shipyards(EQUAL, 0)]],
         "actions": [action("SKIRMISH_BUILD_BUILDING", ("OBJECT_TYPE", BARRACKS[side]))]},
        {"name": "%s END Capture Upgrade" % side,
         "comment": "Once: with a Barracks and no shipyard, the capture upgrade (the stock capture team asks for it "
                    "only when it is built).", "oneShot": True,
         "conditions": [[owns(BARRACKS[side], GREATER_EQUAL, 1), owns_shipyards(EQUAL, 0)]],
         "actions": [action("AI_PLAYER_BUILD_UPGRADE", ("SIDE", "<This Player>"), ("UPGRADE", CAPTURE_UPGRADE))]},
        {"name": hunt, "comment": "Ships hunt the enemy once built.", "subroutine": True,
         "actions": [action("TEAM_HUNT", ("TEAM", THIS_TEAM))]},
        {"name": attack_wave, "comment": "The ship teams' generic script: on every attack wave of the stock skirmish "
                                         "scripts (their flag _LAUNCH_ATTACK, the one their tank teams attack on) the "
                                         "ships hunt again.", "subroutine": True,
         "conditions": [[{"type": "FLAG", "params": [["FLAG", LAUNCH_ATTACK], ["BOOLEAN", 1]]}]],
         "actions": [action("TEAM_HUNT", ("TEAM", THIS_TEAM))]},
        {"name": gather, "comment": "Built: the team gathers in its own inner base, on land (the transport leaves the water by a beach).",
         "subroutine": True,
         "actions": [action("TEAM_SET_STATE", ("TEAM", THIS_TEAM), ("TEAM_STATE", "Gathering")),
                     action("TEAM_GUARD_AREA", ("TEAM", THIS_TEAM), ("TRIGGER_AREA", MY_INNER))]},
        {"name": sail, "comment": "The team's idle script (after boarding, guarding ended by the stop): to the "
                                  "enemy's command center, across the water and up a beach. A script run as a team's "
                                  "idle script cannot test the team (its <This Team> is not set for conditions).",
         "subroutine": True,
         "actions": [action("TEAM_SET_STATE", ("TEAM", THIS_TEAM), ("TEAM_STATE", "Sailing")),
                     action("TEAM_MOVE_TOWARDS_NEAREST_OBJECT_TYPE", ("TEAM", THIS_TEAM),
                            ("OBJECT_TYPE", LANDING_TARGETS), ("TRIGGER_AREA", ENEMY_BASE))]},
        {"name": "%s END Shipyard Capture Priority" % side,
         "comment": "Once: the shipyard is a target of the stock tech capture team, as the tech buildings of its list.",
         "oneShot": True,
         "actions": [action("SET_ATTACK_PRIORITY_THING", ("ATTACK_PRIORITY_SET", priority_set(side)),
                            ("OBJECT_TYPE", "EndTechShipyard"), ("INT", TECH_BUILDING_PRIORITY))]},
        {"name": "%s END Had A Shipyard" % side, "comment": "The side has owned a shipyard (its flag).", "oneShot": True,
         "conditions": [[owns_shipyards(GREATER_EQUAL, 1)]],
         "actions": [action("SET_FLAG", ("FLAG", had_shipyard(side)), ("BOOLEAN", 1))]},
        {"name": "%s END No Shipyard Left: Superweapon" % side,
         "comment": "The shipyards it had are lost: no way across the water but the superweapon (the stock scripts fire "
                    "it when ready). Once.",
         "oneShot": True,
         "conditions": [[{"type": "FLAG", "params": [["FLAG", had_shipyard(side)], ["BOOLEAN", 1]]},
                         owns_shipyards(EQUAL, 0),
                         {"type": "PLAYER_HAS_OBJECT_COMPARISON",
                          "params": [["SIDE", "<This Player>"], ["COMPARISON", EQUAL], ["INT", 0],
                                     ["OBJECT_TYPE", SUPERWEAPONS[side]]]}]],
         "actions": [action("SKIRMISH_BUILD_BUILDING", ("OBJECT_TYPE", SUPERWEAPONS[side]))]},
        {"name": "%s END Landing Targets" % side, "comment": "Once: the list the invasion sails to.", "oneShot": True,
         "actions": [action("OBJECTLIST_ADDOBJECTTYPE", ("OBJECT_TYPE_LIST", LANDING_TARGETS), ("OBJECT_TYPE", name))
                     for name in COMMAND_CENTERS]},
    ]
    if side.startswith("SkirmishGLA"):
        scripts.append(
            {"name": "%s END No Shipyard Left: Sneak Attack" % side,
             "comment": "The shipyards it had are lost: a Sneak Attack tunnel (the general's power, when the side has "
                        "it and it is ready) puts its army on the other shore.",
             "conditions": [[{"type": "FLAG", "params": [["FLAG", had_shipyard(side)], ["BOOLEAN", 1]]},
                             owns_shipyards(EQUAL, 0),
                             {"type": "SKIRMISH_SPECIAL_POWER_READY",
                              "params": [["SIDE", "<This Player>"], ["SPECIAL_POWER", SNEAK_ATTACK]]}]],
             "actions": [action("SKIRMISH_FIRE_SPECIAL_POWER_AT_MOST_COST", ("SIDE", "<This Player>"),
                                ("SPECIAL_POWER", SNEAK_ATTACK))]})
    scripts += [
        {"name": load, "comment": "All of the team on its own land: the infantry boards the transport.",
         "oneShot": True, "subroutine": True,
         "conditions": [[state_is("Gathering"), inside_entirely(MY_INNER)]],
         "actions": [action("TEAM_STOP", ("TEAM", THIS_TEAM)),
                     action("TEAM_SET_STATE", ("TEAM", THIS_TEAM), ("TEAM_STATE", "Loading")),
                     action("TEAM_LOAD_TRANSPORTS", ("TEAM", THIS_TEAM))]},
        {"name": land, "comment": "The transport is in the enemy's base, on land (its outer perimeter takes in the "
                                  "beach and some water): unload, hunt and join the landed team, whose option "
                                  "Transports Return sends the empty transport home (the next invasion takes it "
                                  "again).",
         "subroutine": True,
         "conditions": [[state_is("Sailing"), inside_entirely(ENEMY_INNER)]],
         "actions": [action("TEAM_SET_STATE", ("TEAM", THIS_TEAM), ("TEAM_STATE", "Landed")),
                     action("TEAM_EXIT_ALL", ("TEAM", THIS_TEAM)),
                     action("TEAM_HUNT", ("TEAM", THIS_TEAM)),
                     action("TEAM_MERGE_INTO_TEAM", ("TEAM", THIS_TEAM), ("TEAM", "%s %s" % (side, LANDED)))]},
        {"name": stranded, "comment": "The transport is lost before the team landed (the player owns none: the invasion "
                                      "team is its only maker of transports, one at a time): the infantry cannot "
                                      "cross. It hunts what it can reach and joins the player's own team, out of the "
                                      "invasion's idle script (which sailed it to the nearest shore and left it there).",
         "oneShot": True, "subroutine": True,
         "conditions": [[state_is(state), owns("EndShipTransport", EQUAL, 0)]
                        for state in ("Gathering", "Loading", "Sailing")],
         "actions": [action("TEAM_SET_STATE", ("TEAM", THIS_TEAM), ("TEAM_STATE", "Stranded")),
                     action("TEAM_HUNT", ("TEAM", THIS_TEAM)),
                     action("TEAM_MERGE_INTO_TEAM", ("TEAM", THIS_TEAM), ("TEAM", "team" + side))]},
    ]
    return teams, [{"side": side, "group": GROUP, "subroutine": False, "scripts": scripts}]


def main(argv):
    if len(argv) not in (2, 3):
        sys.stderr.write(__doc__)
        return 2
    spec = {"teams": [], "sideGroups": [], "scripts": []}
    for side, infantry in SIDES.items():
        teams, groups = side_spec(side, infantry)
        spec["teams"].extend(teams)
        spec["sideGroups"].extend(groups)
    if len(argv) == 3:
        with open(argv[2], encoding="utf-8") as source:
            spec["scripts"] = json.load(source)
    with open(argv[1], "w", encoding="utf-8") as out:
        json.dump(spec, out, indent=1)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
