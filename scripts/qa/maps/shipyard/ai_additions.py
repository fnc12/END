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
  - "<side> END Ship Invasion": a transport and the side's basic infantry. Built, it meets at the player's own
    shipyard on land (TEAM_MOVE_TOWARDS_NEAREST_OBJECT_TYPE in [Skirmish]MyOuterPerimeter; the transport leaves the
    water by a beach), then, each time the team goes idle, the next step (its idle script is a group of scripts keyed on
    the team's state, TEAM_STATE_IS): the infantry boards (TEAM_LOAD_TRANSPORTS); the transport goes to the nearest
    enemy shipyard (in [Skirmish]EnemyOuterPerimeter), across the water; there the team unloads (TEAM_EXIT_ALL) and
    hunts.
Every count and priority is a placeholder for the playtest: the production numbers are those of the stock team
"USA Tech Capture Big OFF" (priority 50, -20 on a failure, one at a time), the sizes our own first guess.
"""
import json
import sys

GROUP = "[END additions] ships"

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

# Placeholders for the playtest.
GUNBOATS = 2
BATTLESHIPS = 1
INVASION_INFANTRY = 4
PRIORITY = 50
FAILURE_DECREASE = 20
ALL_SURFACES = 3  # SURFACES_ALLOWED: ground and air
GREATER_EQUAL = 3  # Parameter COMPARISON (Scripts.h)

THIS_TEAM = "<This Team>"
ENEMY_BASE = "[Skirmish]EnemyOuterPerimeter"
MY_BASE = "[Skirmish]MyOuterPerimeter"


def team(side, name, units, on_create, condition, on_idle=""):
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
    }
    for index in range(7):
        unit_type, count = units[index] if index < len(units) else ("", 0)
        if unit_type:
            values["teamUnitType%d" % (index + 1)] = unit_type
        values["teamUnitMinCount%d" % (index + 1)] = count
        values["teamUnitMaxCount%d" % (index + 1)] = count
    return values


def action(kind, *params):
    return {"type": kind, "params": [list(param) for param in params]}


def state_is(state):
    return {"type": "TEAM_STATE_IS", "params": [["TEAM", THIS_TEAM], ["TEAM_STATE", state]]}


def side_spec(side, infantry):
    """The side's teams and its script groups: the ships' scripts, and the invasion team's idle steps."""
    hunt = "%s END Ships Hunt" % side
    owns = "%s END Owns A Shipyard" % side
    gather = "%s END Invasion Gather" % side
    idle = "[END additions] %s invasion idle" % side
    teams = [
        team(side, "END Ship Gunboats", [("EndShipGunboat", GUNBOATS)], hunt, owns),
        team(side, "END Ship Battleship", [("EndShipBattleship", BATTLESHIPS)], hunt, owns),
        team(side, "END Ship Invasion", [("EndShipTransport", 1), (infantry, INVASION_INFANTRY)], gather, owns,
             on_idle=idle),
    ]
    scripts = [
        {"name": owns, "comment": "The teams' production condition: the player owns a tech shipyard.", "subroutine": True,
         "conditions": [[{"type": "PLAYER_HAS_OBJECT_COMPARISON",
                          "params": [["SIDE", "<This Player>"], ["COMPARISON", GREATER_EQUAL], ["INT", 1],
                                     ["OBJECT_TYPE", "EndTechShipyard"]]}]]},
        {"name": hunt, "comment": "Ships hunt the enemy once built.", "subroutine": True,
         "actions": [action("TEAM_HUNT", ("TEAM", THIS_TEAM))]},
        {"name": gather, "comment": "Built: the team meets at its own shipyard, on land (the transport by a beach).",
         "subroutine": True,
         "actions": [action("TEAM_SET_STATE", ("TEAM", THIS_TEAM), ("TEAM_STATE", "Gathering")),
                     action("TEAM_MOVE_TOWARDS_NEAREST_OBJECT_TYPE", ("TEAM", THIS_TEAM),
                            ("OBJECT_TYPE", "EndTechShipyard"), ("TRIGGER_AREA", MY_BASE))]},
    ]
    # The team's idle script is this group: each step runs when the team has gone idle in the state before it.
    steps = [
        {"name": "%s END Invasion Load" % side, "comment": "Met: the infantry boards the transport.",
         "conditions": [[state_is("Gathering")]],
         "actions": [action("TEAM_SET_STATE", ("TEAM", THIS_TEAM), ("TEAM_STATE", "Loading")),
                     action("TEAM_LOAD_TRANSPORTS", ("TEAM", THIS_TEAM))]},
        {"name": "%s END Invasion Sail" % side, "comment": "Loaded: across the water to an enemy shipyard.",
         "conditions": [[state_is("Loading")]],
         "actions": [action("TEAM_SET_STATE", ("TEAM", THIS_TEAM), ("TEAM_STATE", "Sailing")),
                     action("TEAM_MOVE_TOWARDS_NEAREST_OBJECT_TYPE", ("TEAM", THIS_TEAM),
                            ("OBJECT_TYPE", "EndTechShipyard"), ("TRIGGER_AREA", ENEMY_BASE))]},
        {"name": "%s END Invasion Land" % side, "comment": "Arrived: unload and hunt.",
         "conditions": [[state_is("Sailing")]],
         "actions": [action("TEAM_SET_STATE", ("TEAM", THIS_TEAM), ("TEAM_STATE", "Landed")),
                     action("TEAM_EXIT_ALL", ("TEAM", THIS_TEAM)), action("TEAM_HUNT", ("TEAM", THIS_TEAM))]},
    ]
    return teams, [{"side": side, "group": GROUP, "subroutine": False, "scripts": scripts},
                   {"side": side, "group": idle, "subroutine": True, "scripts": steps}]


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
