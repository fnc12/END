# The corridors map: one hero, two scripted armies (plan)

Status: plan, 23/12/2026. The idea is the owner's of 07/12/2026 (a "3 Corridors" map, the Warcraft III map Dota came
from), simplified by him on 23/12/2026 after playing Boris with allies on Yuri's Revenge's Arctic Circle. Owner decisions
are marked **(owner)**; everything else is a proposal to confirm. Every game-design number here is a **starting value,
unverified**, to be tuned by the automated balance runs of section 7, not a decision. Engine line numbers are from dev
`0f12f6ffc`. The trigger language this builds on is `END-TRIGGERS-DESIGN.md` ("the design"); the general trigger
functions it shares with the sandworm map are planned in `END-SANDWORM-PLAN.md` ("the sandworm plan"; its phase 1 PRs
are cited as S14, S15, ...).

## 1. Goal and the rules it follows

**(owner, 23/12)** The map:
- the human plays **one hero: vanilla Colonel Burton** with his stock abilities, whatever the allied faction; no hero
  choice, no levels, no items, no creeps for now; veterancy and general promotions stay vanilla for now;
- **two computer players**, faction 1 and faction 2, are always on the map; the human joins as the third player and is
  always allied with one of them, never alone; three slots, locked (a fourth slot for online play is not now);
- **the lobby rules come from the map**: the human may change the two computer players' faction (only USA, China, GLA,
  no Zero Hour generals) and difficulty, maybe their start spot, but cannot make them human; the human has no
  meaningful start spot;
- **the bases are pre-built**, like Dota; nobody builds anything, there is no economy; **no skirmish AI**: units come in
  **waves** down the corridors, made and ordered by the map's triggers;
- each faction has **tiered towers** (USA Firebase, Patriot; China Bunker, Gattling Cannon; GLA Stinger Site, Tunnel
  Network; ...) that must be **balanced across factions by automated headless runs**, not by the owner;
- **victory**: destroy the enemy Command Center, the farthest building;
- **Burton's death**: he comes back at his base after about 10 seconds; a hospital spot at the base heals him.

**(owner, 23/12, the rule of `END-SANDWORM-PLAN.md` 1 and 11)** A map works from its own file only. Nothing it needs
sits in a shared static data file of the game or in a hard-coded special case for this map (closed PR #54 is the
example of what not to do). When the engine cannot express something, the engine gets it as a **general mechanism**
any map can use ("like Lego bricks"), and this map then uses it. Every row of section 9 was checked against this rule.

What is content and what is engine:

| Part | Content (the map's own file) | Engine (general, reusable) |
|---|---|---|
| Who may play which slot | the map's slot rules (3) | a `map_slots` table in the `.endmap`, read by the map list, obeyed by the lobbies and by the game start (3.3) |
| Computer players without a skirmish brain | the slot rule "controller: map" | such a slot becomes a plain `AIPlayer` (3.3, item 5) |
| No Command Center and dozer at start | the slot rule "starting objects: none" | `placeNetworkBuildingsForPlayer` skipped for such a slot (3.3, item 4) |
| Victory and defeat | the map's triggers (destroy the Command Center) | the map rule "victory: by triggers" and the action `player.defeat` (6) |
| A base per faction | map objects owned by a start position and marked with the side they are for (4.2) | the object property `objectForSide`, next to the existing `teamStart<N>` owner (4.2) |
| Towers with units inside | map objects with an initial contents list (4.3) | the object property `objectContents` (4.3) |
| Tower numbers (health, damage, power) | per-object properties and the map's INI | existing `objectMaxHPs`, the map INI layer (PR #57, sandworm row 10), EA's weapon overrides |
| Waves | the map's triggers | `object.create`, `object.attack_move_path`, `player.side`, `player.difficulty`, `time.every`, loops, `wait` (5) |
| Respawn | the map's triggers | `object.did_die` (exists), `wait` (S22), `object.create` (5) |
| The hospital spot | an object in the map's INI with a radius heal (8.2) | nothing new (`AutoHealBehavior`) |
| Balance | the map's INI and object properties, tuned by runs | headless test tools (`-testMapDeathLog`, `-testMapResult`, `-testMapTeam`) and a balance runner script (7) |

## 2. The layout proposal

**Proposal: bases left and right (west and east), three corridors (top, middle, bottom), as in 3 Corridors.** Reasons:
- **The camera is the same for both sides.** Generals' camera looks north at a fixed angle. A map mirrored left to
  right looks the same on screen from both bases (each side's corridors run across the screen the same way). A Dota
  layout (bases in opposite corners, mirrored across the diagonal) sends one side "up the screen" and the other "down
  it", with the camera's tilt in front of one army and behind the other: the view is not symmetric, which matters for a
  hero you steer by clicking on the ground.
- **Fairness is checkable by one mirror.** The left-right mirror is the only symmetry the balance runs must check
  (7.3, the mirror matches); the terrain editor already makes mirrored maps (Hormuz, Bay of Pigs).
- **Paths are simple.** Each corridor is a waypoint path from one base to the other (5.3); the middle one is straight,
  the outer ones bend once near each base. The outer corridors are longer than the middle one, as in 3 Corridors and
  Dota; waves are timed per corridor so they meet near the middle of each (5.3).

Sketch (not to scale; sizes by playtest and the balance runs):

```
 +--------------------------------------------------------------+
 | [T3]--[T2]------[T1]--------- top ---------[T1]------[T2]--[T3] |
 |  |                                                         |  |
 | [CC] [H]  [T3]--[T2]--[T1]-- middle --[T1]--[T2]--[T3]  [H] [CC] |
 |  |                                                         |  |
 | [T3]--[T2]------[T1]-------- bottom --------[T1]------[T2]--[T3] |
 +--------------------------------------------------------------+
   base of start 1 (west)                    base of start 2 (east)
   T1..T3 towers by tier, CC Command Center, H the hospital spot
```

Per base: the Command Center at the far edge (the farthest building, **(owner)**), the hospital spot and Burton's
respawn point next to it, one wave spawn point per corridor, two towers per corridor out in the field (tiers 1 and 2)
and one per corridor at the base's mouth (tier 3). Between the corridors: impassable cliffs or forest, so waves stay in
their corridor and Burton picks one; a few side paths for him are a playtest question, not a rule. The terrain, the
props and the exact distances are drawn in the editor (phase 3).

## 3. Players and the lobby rules

### 3.1 What the engine does today

- **The map list knows two things about a map's players**: its number of start spots and its name. `MapCache::addMap`
  sets `m_numPlayers` from the `Player_<N>_Start` waypoints (`Core/GameEngine/Source/GameClient/MapUtil.cpp:777`);
  `MapMetaData` (`Core/GameEngine/Include/GameClient/MapUtil.h:75`) has no per-slot field, and `MapCache.ini`
  (`Core/GameEngine/Source/Common/INI/INIMapCache.cpp`) stores none.
- **A slot is one state**: open, closed, easy, medium or hard computer, or a player (`SlotState`,
  `Core/GameEngine/Include/GameNetwork/GameInfo.h:36-43`). The difficulty is the slot state itself.
- **The skirmish lobby** puts the human in slot 0 and a computer in slot 1 (`SkirmishGameOptionsMenuInit`,
  `GeneralsMD/Code/GameEngine/Source/GameClient/GUI/GUICallbacks/Menus/SkirmishGameOptionsMenu.cpp:1286`), fills every
  slot's player, colour, faction and team combo boxes (`InitSkirmishGameGadgets`, `:1055`), and checks the player count
  in `startPressed` (`:497`). The combo boxes are filled by the shared `UpdateSlotList`,
  `PopulatePlayerTemplateComboBox` and `PopulateTeamComboBox` (`GeneralsMD/Code/GameEngine/Source/GameNetwork/GUIUtil.cpp:366`,
  `:227`, `:291`), which the LAN lobby uses too. Nothing lets a map lock a slot or a choice.
- **"Only USA, China, GLA" exists, game-wide**: `GameInfo::oldFactionsOnly()` with `PlayerTemplate::isOldFaction()`
  (the INI's `OldFaction`). The faction list obeys it (`GUIUtil.cpp:249`), the random faction pick obeys it
  (`populateRandomSideAndColor`, `GeneralsMD/Code/GameEngine/Source/GameLogic/System/GameLogic.cpp:782`), and the game
  start enforces it for internet games only (`GameLogic.cpp:2158`).
- **Every computer slot gets the skirmish brain.** The game start writes `playerIsSkirmish` and the difficulty for every
  computer slot (`GameLogic.cpp:1566-1575`); `Player::initFromDict` (`GeneralsMD/Code/GameEngine/Source/Common/RTS/Player.cpp:728`)
  then calls `setPlayerType(PLAYER_COMPUTER, skirmish)` (`Player.cpp:687-701`), which makes an `AISkirmishPlayer`. A
  plain `AIPlayer`, which neither builds nor moves its units on its own (the sandworm plan's spike, 2.1), is made only
  for map sides that keep their scripts, which happens only when no slot is a computer (the Generals Challenge path).
- **Every slot gets its faction's Command Center and dozer** at its start waypoint (`placeNetworkBuildingsForPlayer`,
  `GameLogic.cpp:609-672`, called at `:2163`).
- **Alliances come from the slots' team numbers** (no team or another team: enemies), applied in `PlayerList::newGame`
  (`GeneralsMD/Code/GameEngine/Source/Common/RTS/PlayerList.cpp:130`).
- **Map sides do not survive into a skirmish game**: `SidesList::prepareForMP_or_Skirmish`
  (`Core/GameEngine/Source/GameLogic/Map/SidesList.cpp:470`) keeps only `FactionCivilian` sides. But **END already lets a
  map object belong to a start position**: its owner `teamStart<N>` gives it to whoever starts at spot N, and it is not
  made when nobody starts there (`Core/GameEngine/Include/Common/StartPositionOwner.h`, `startPositionTeam` at
  `GameLogic.cpp:868`, used at `:2047`). This is how the pre-built bases get their owners (4.2).
- **Victory**: a player is defeated when it has no objects left (`VictoryConditions::hasSinglePlayerBeenDefeated`,
  `GeneralsMD/Code/GameEngine/Source/GameLogic/ScriptEngine/VictoryConditions.cpp:315-339`, with
  `VICTORY_NOBUILDINGS | VICTORY_NOUNITS` set in `reset`, `:143`); the game ends when one alliance is left (`:169-238`).
  On this map that is wrong twice: a computer player with no Command Center but towers left would not be defeated, and
  the human, who owns only Burton, would be defeated the moment Burton dies, before he respawns.
- **The camera starts at the local player's start waypoint** (`GameLogic.cpp:2207-2216`).

### 3.2 What the map needs

| Slot | Controller | Faction | Difficulty | Start spot | Team | Starting objects |
|---|---|---|---|---|---|---|
| 1 | computer, driven by the map (locked: never open, closed or human) | the human picks: USA, China or GLA (random among them) | the human picks: easy, medium, hard | start 1 or 2, the human may swap the two (to confirm, 11) | team 1, locked | none |
| 2 | the same | the same | the same | the other one | team 2, locked | none |
| 3 | the human (locked) | hidden, set by the map (11) | none | none: the camera starts at his ally's base | the human picks team 1 or team 2, never "no team" | none |

Map-wide: victory and defeat by the map's triggers only.

### 3.3 The general mechanism: slot rules carried by the map

1. **In the map file**: a new table of the `.endmap`, `map_slots`, one row per slot the map allows (the slot count of
   the lobby becomes the row count, at most the map's start spots plus slots without a start spot). Columns:
   - `controller`: `human`, `computer`, `map` (a computer player with no skirmish brain, its units moved by the map's
     triggers), `any` (today's behaviour: open, closed, a human or a skirmish computer);
   - `controller_locked`: whether the lobby may change it;
   - `factions`: the factions offered, as `PlayerTemplate` names (`FactionAmerica;FactionChina;FactionGLA`), empty
     for the lobby's usual list; `faction_hidden` for a slot whose faction the map sets and the lobby does not show;
   - `difficulty_locked`, `difficulty` (a default);
   - `start_positions`: the start spots this slot may take (`1;2`), empty for any, `none` for a slot without one;
   - `teams`: the team numbers offered (`1;2`), empty for any;
   - `starting_objects`: `faction` (today: the faction's Command Center and starting units) or `none`.
   And one map-wide row in a second table, `map_rules` (key, value): `victory = engine` (today) or `victory = triggers`.
   Both tables are part of the map's canonical content (design 7.3), so two maps that differ in a rule have different
   identities, and a lobby never mixes them. A map without the tables plays exactly as today. A map with them needs the
   next END map format version (`end_map::FormatVersionRule`, `Core/Libraries/Source/EndMap/include/end_map/format_version_rule.h`;
   version 3 if nothing else takes it first, the sandworm plan's row 33 coordinates the number), so older builds show it
   as "needs a newer END".
2. **In the map list**: `MapCache::addMap` reads the rules into `MapMetaData` and `MapCache.ini` carries them (its parser
   in `INIMapCache.cpp`, its writer in `MapUtil.cpp`), so the lobby knows them without loading the map.
3. **In the lobbies** (skirmish and LAN, through the shared code): `SkirmishGameOptionsMenuInit` and `GameInfo::adjustSlotsForMap`
   set up the map's slots with their defaults; `UpdateSlotList` disables what a rule locks; `PopulatePlayerTemplateComboBox`
   and `PopulateTeamComboBox` offer only the allowed factions and teams; the start spot buttons only the allowed spots;
   `startPressed` refuses a setup that breaks a rule, with a message naming it. A `map` controller shows as "Computer
   (map)" with its difficulty combo, since the triggers may read the difficulty (5.2).
4. **At the game start** (the authority, as for `oldFactionsOnly`, because a peer's GUI can be hacked): `GameLogic::startNewGame`
   checks every slot against the rules and refuses the game with a log line when one is broken; the random faction pick
   uses the slot's list (`populateRandomSideAndColor`); a slot with `starting_objects = none` skips
   `placeNetworkBuildingsForPlayer`; a slot with `start_positions = none` gets no start spot (it is left out of
   `populateRandomStartPosition`, its `multiplayerStartIndex` is -1, and `teamStart<N>` objects never go to it), and its
   camera starts at its first ally's start waypoint (`GameLogic.cpp:2207-2216`).
5. **A slot controlled by the map**: its side is written with `playerIsSkirmish = false` and its difficulty kept, so
   `setPlayerType` makes a plain `AIPlayer` (`Player.cpp:687-701`). Its units act on their own (auto-acquiring idle
   units) and by the map's triggers. The difficulty is kept on the player for `player.difficulty` (5.2), not used by any
   brain.
6. **Victory by triggers**: with `victory = triggers`, `VictoryConditions` clears its `NOBUILDINGS | NOUNITS` test for
   the game (a player with no objects is not defeated, so the human survives Burton's 10 seconds), and a player is
   defeated only by the action `player.defeat(player)` (6), which marks it in `VictoryConditions` (a new per-player flag
   read by `hasSinglePlayerBeenDefeated`), then runs today's path: `Player::killPlayer` (`Player.cpp:1833`), the
   "has been defeated" message, the end of the game when one alliance is left. This is Warcraft III's model, where a
   custom map decides victory and melee rules are only a trigger it may call.
7. **Editor** (both clients): the players tab gets the slot rules as a table, with a preset "Scripted armies + one human"
   that fills this map's rows; the checker refuses rules the map cannot meet (more start spots asked than it has, a
   locked human slot plus a locked computer controller on the same slot, a team list with one team for every slot when
   victory is the engine's).
8. **Determinism and replays**: the rules change only which setups the lobby offers and what the game start does with a
   setup; a replay carries the slot setup as today. A map without the rules: the same CRCs, the replays of
   `Tests/replays/` unchanged.

## 4. The bases

### 4.1 Pre-built, owned by the start positions

**(owner)** Nobody builds; there is no money. The base of each start spot is placed in the editor: its objects' owner
is `teamStart1` or `teamStart2` (3.1), so they go to whichever computer player the lobby put there. No dozer, no money,
no supply: the slot rule `starting_objects = none` keeps the faction's Command Center and dozer out, and the base's own
Command Center is a placed object. Towers and buildings are `objectUnsellable` (an existing property), and nobody has
an engineer to capture them.

### 4.2 A base per faction: objects marked with their side

The human picks each computer player's faction in the lobby, so a start spot's base must be the American, Chinese or
GLA one depending on the pick. **The general mechanism: an object property `objectForSide`** (a side name as
`PlayerTemplate::getSide()` gives it: `America`, `China`, `GLA`; empty for every side). An object owned by
`teamStart<N>` with `objectForSide` set is made only when the player starting at N is of that side; otherwise it is not
made at all, exactly as an object of an empty start spot today (`GameLogic.cpp:2047`). The map then holds three
variants of each base, drawn on top of each other in the editor, which shows one side's layer at a time (a filter in the
objects list and the 3D view). Why a property and not triggers that create the base at `map.init`: the author sees and
places the base as it will be, the editor's checks (base areas, paths) see real objects, and nothing happens on the
first frame that the map file does not already show. Any other map may use it (a neutral town that changes with the
faction next to it, a campaign-like start per faction).

### 4.3 Towers with their garrison: objects with initial contents

Some towers fight only through the units inside them (an empty Firebase cannot hit what stands within 50 of it; a
Bunker has no weapon of its own). EA's maps garrison buildings by script, which walks the units in
(`ScriptActions::doTeamGarrisonSpecificBuilding`, `ScriptActions.cpp:3385`), and no map object key fills a container
(`GeneralsMD/Code/GameEngine/Include/Common/WellKnownKeys.h`). **The general mechanism: an object property
`objectContents`**: a list of object templates with counts (`AmericaInfantryRanger:2;AmericaInfantryMissileDefender:1`),
made at load with the container's owner and put inside it directly through its contain module (as a transport's
`InitialPayload` does), before the first frame. The checker refuses more than the container takes (`ContainMax`, the
tunnel network's shared capacity) and templates the container refuses. Reusable by any map (a garrisoned town, a
loaded transport).

### 4.4 Towers per faction (the first proposal)

Per corridor and base: tier 1 (outermost), tier 2, tier 3 (the base's mouth), then the Command Center. Stock objects
and what the stock INI says they do (the INI is the game's data, not in this repo; read from Zero Hour's `INIZH.big`):

| Faction | Tier 1 | Tier 2 | Tier 3 | Notes from the stock INI |
|---|---|---|---|---|
| USA | Firebase with 2 Rangers + 1 Missile Defender inside | Patriot Battery | Firebase full (2 Rangers, 2 Missile Defenders) + Patriot Battery | Firebase: howitzer, minimum range 50, 4 garrison places; Patriot: its ground missile hits infantry and vehicles with a tiny splash, needs power |
| China | Bunker with 3 Red Guard + 2 Tank Hunters | Gattling Cannon | Gattling Cannon + full Bunker | Bunker: no weapon, 5 places; Gattling: the strongest anti-infantry tower, also hits air, needs power |
| GLA | Stinger Site | Stinger Site + Tunnel Network | Tunnel Network + 2 Stinger Sites | Stinger Site: 3 soldiers, each replaced after 30 s, takes most damage on the soldiers; Tunnel: a weak gun, 2 one-time defenders, units inside cannot fire |

All of it is a first try, **unverified**: the balance runs (7) decide. The owner's observation that stock defences are
uneven (an empty Firebase or a Patriot does little to infantry, a Firebase with snipers or flashbang Rangers shreds it)
is what the runs measure and correct.

The knobs, all in the map's own file:
- **what is inside** (`objectContents`, 4.3): the strongest knob for garrisoned towers;
- **health** per placed tower (`objectMaxHPs`, an existing property, `WellKnownKeys.h`);
- **damage, range, rate of fire** by weapon redefinitions in the map's INI (EA's weapon overrides, cleaned up for the
  next game by `WeaponStore`'s reset, `GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Weapon.cpp:1685-1691`;
  a `-testMapThen` test proves it as the map INI layer's tests do for objects);
- **power**: no economy means no power plants to protect; the proposal is that the map's INI removes the need for power
  from the Patriot and the Gattling Cannon (their `EnergyProduction`, to confirm which field turns a tower off when
  power is short), so no faction has an extra building to lose. An alternative to try in the runs: power plants in the
  base as targets (asymmetric: GLA has none);
- **object changes through the map INI layer** (PR #57): extra modules on a tower (`AddModule`), for example a stealth
  detector on every tier-3 tower so Burton cannot walk in unseen. Every change is the map's own and gone in the next game.

## 5. The waves (trigger design)

### 5.1 What the trigger language has today and what it needs

Today the END trigger set has 13 functions in the engine (`GeneralsMD/Code/GameEngine/Source/GameLogic/System/EndTriggerFunctions.cpp:99-112`)
and the events `map.init`, `time.every`, `object.did_die`, `object.will_destroy`, `object.did_destroy`,
`object.did_take_damage` (`Core/Libraries/Source/EndTriggers/src/function_table.cpp`). No function creates or orders an
object yet ("none exists yet", `EndTriggerFunctions.h:53`). EA's scripts could do it (`ScriptActions::doCreateObject`,
`:918`; `doTeamFollowWaypoints`, `:1727`), but the map's logic goes into END triggers, the system END grows.

From the sandworm plan (planned, not merged; the corridors map waits for them): object variables (S14), positions and
`waypoint(name)` (S15), object state calls (S17), `object.attack`, `object.stop`, `object.move_to` (S18), `trigger.run`
(S20), loops over objects (S21), `wait(seconds)` (S22), the editor's new statements and pickers (S34, S35).

New here (each general, each its own PR in 9):

| Signature | Kind | Engine | Why |
|---|---|---|---|
| `object.create(object_type, player, position)` | action and call: the new object | `ThingFactory::newObject` on the player's default team, at the position on the ground, `onUnitCreated` / `onStructureCreated` as a built object; the object counts as built by nobody (no producer) | waves, Burton's respawn, any spawn |
| `object.attack_move_path(object, waypoint)` | action | `AIUpdateInterface::aiAttackFollowWaypointPath` (`GeneralsMD/Code/GameEngine/Include/GameLogic/AI.h:626`), the path from that waypoint along its links, attacking what it meets | a wave walks its corridor and fights on the way |
| `side(name)` and `player.side(player)` | calls, a new value type `side` | `PlayerTemplate::getSide()` of the player | the wave and the respawn depend on the faction |
| `player.difficulty(player)` | call, a new value type `difficulty` with `difficulty("easy")`... | the difficulty the slot had (3.3, item 5) | waves scale with it |
| `player.are_allies(player, player)` | call | `Player::getRelationship` both ways ALLIES | victory, which base is the human's |
| `slot_player(integer)` | call | the player of a lobby slot (1-based), "no player" when empty | the human has no start spot, so `start_player(N)` does not find him |
| `player.defeat(player)` | action | 3.3, item 6 | victory by the map |
| `object_type.cost(object_type)` | call | the template's build cost | the waves' cost parity (5.2) |

### 5.2 A wave

**(owner)** The units come in waves made and ordered by the map's triggers. Proposal, **every number unverified**:
- every **30 s** each computer player sends one wave down each corridor, from the corridor's spawn waypoint of its base
  (`Spawn Top 1`, `Spawn Middle 1`, `Spawn Bottom 1`, `... 2`), along the corridor's waypoint path (`Path Top 1` starts
  at base 1 and links to base 2; `Path Top 2` the other way);
- the outer corridors' waves leave earlier by the length difference, so the waves of both sides meet near each
  corridor's middle (the delay measured by the runs, not computed by hand);
- a wave's **stock cost is equal across factions** (the starting rule of fairness; `object_type.cost` lets the
  triggers compute it, the balance runner prints it). First composition per wave:

| Faction | Every wave | Every third wave adds |
|---|---|---|
| USA | 3 Rangers, 1 Missile Defender | 1 Humvee (empty) |
| China | 4 Red Guard, 1 Tank Hunter | 1 Battlemaster |
| GLA | 4 Rebels, 1 RPG Trooper | 1 Technical (empty) |

- **growth**: every 5 minutes each wave gets one more of its first infantry type, at most +4 (a game should end; the
  runs measure how long one takes);
- **difficulty**: easy one infantry fewer per wave, hard one more (the triggers read `player.difficulty`); a wave is
  never less than 2 units;
- the wave's units are the computer player's: they shoot what they meet on their own and keep walking the path; they do
  not chase Burton across the map (`attack_move_path` returns to the path). A wave that loses its whole path target
  (the enemy base is gone) stops; the game is over by then.

### 5.3 The triggers (sketch)

In the design's text syntax with the sandworm plan's phase 1 functions and 5.1's; `<unverified>` marks every number and
is not valid syntax on purpose. The map has one `wave` trigger set that serves both computer players.

```
etg 2

category "Waves"

variable integer WaveNumber = 0

trigger "Wave" category "Waves" {
  events {
    time.every(<unverified 30>)
  }
  actions {
    set WaveNumber = WaveNumber + 1
    trigger.run(trigger("Send waves of start 1"))
    trigger.run(trigger("Send waves of start 2"))
  }
}

trigger "Send waves of start 1" category "Waves" {
  events { }
  actions {
    // one corridor shown; top and bottom alike, from their own spawn and path
    if player.side(start_player(1)) == side("America") {
      object.attack_move_path(object.create(object_type("AmericaInfantryRanger"), start_player(1), waypoint("Spawn Middle 1")), waypoint("Path Middle 1"))
      // ... the rest of 5.2's table, the growth and the difficulty
    } else {
      // China, GLA
    }
  }
}
```

The composition table lives in the triggers as plain lines (one `object.create` per unit). A later language step (a
loop "repeat N times", keyed variables) could shorten it; it is not needed for the first version.

## 6. Victory

**(owner)** The winner destroys the enemy Command Center, the farthest building. With the map rule `victory = triggers`
(3.3, item 6):

```
trigger "Command Center destroyed" category "Victory" {
  events {
    object.did_die()
  }
  conditions {
    object.is_kind_of(event.object(), kind_of("COMMANDCENTER"))
  }
  actions {
    // the owner and every ally of the owner lose: the human with them when it is his side's Command Center
    player.defeat(object.controlling_player(event.object()))
    if player.are_allies(slot_player(3), object.controlling_player(event.object())) {
      player.defeat(slot_player(3))
    } else {
      // nothing
    }
  }
}
```

The engine then ends the game as today when one alliance is left (`VictoryConditions::update`), with the victory and
defeat screens. Whether the Command Center may be hit before the towers in front of it fall (Dota protects it) is a
question for the owner (11).

## 7. The balance test method

**(owner)** The towers are balanced across factions by automated headless runs (many seeds, computer against computer
and with a scripted Burton), not by the owner.

### 7.1 The runs

- **A headless test map generated at run time** with the editor's agent commands, as Hormuz's is
  (`scripts/qa/maps/hormuz/build_hormuz_map.py`): the real corridors map's layout and content, so the runs measure the
  map that ships. The real map and the test map share one source of triggers and INI.
- **Game options**: `-testMap` with `-testMapAI 2`, `-testMapAIFaction` (exists, slot order), `-testMapAIDifficulty`
  (exists, one for both; per slot is a small extension), `-testMapAIStart` (exists), `-testMapSeed` (exists), and a new
  `-testMapTeam <n>`: the local player's team, so the human's side is chosen; the map's slot rules apply to the test run
  as to the lobby (3.3, item 4), so a run cannot set up a game the map forbids.
- **Two kinds of runs**:
  1. **Armies only**: the human's Burton is created at his base and stays in the hospital (no orders); the waves and
     towers decide the game.
  2. **With a scripted Burton**: `-testMapAgent` (exists, `Core/GameEngine/Include/Common/TestMapAgentChannel.h`) and a
     small deterministic Python bot that plays him: walk the corridor his waves are winning, snipe infantry, plant timed
     charges on towers when no enemy infantry is near, go back to the hospital below 30% health (**unverified** rules
     of the bot; it is a measuring tool, not an opponent to beat).
- **The matrix**: every ordered pair of factions (9, mirrors included) x both start spots x the human on either side x
  **20 seeds** (unverified: enough runs that a 10-point win rate gap is not noise; the runner reports the confidence
  interval) x the two kinds. About 1400 games; headless at full speed, on casablanca's CPU (never its GPU), at low
  priority, a few in parallel. A run stops at the victory or at a time limit (60 game minutes, **unverified**) and
  counts as a draw then.
- **New test output** (general test tools, any map can use them):
  - `-testMapResult`: one line at the end, `TEST_MAP result winner=<player> frame=<n>` or `draw`;
  - `-testMapDeathLog`: one line per death, `TEST_MAP death frame= victim= template= owner= killer= killer_template=
    x= y=`, from `Object::onDie` (the dying object, its killer from the damage info).

### 7.2 What is measured

The balance runner (`scripts/qa/maps/corridors/balance.py`) reads those lines and prints one table per run set:
- **win rate** of each faction pair, both ways, with its 95% interval;
- **game length**;
- **when each tower fell** (frame), per tier and faction, and how many wave units it killed and of which kind
  (infantry, vehicle) before it fell: this is where "a Patriot does nothing to infantry" or "a Firebase with snipers
  shreds it" shows as numbers;
- **Burton**: his kills, his deaths, the time he needs to take down each tier alone (from the bot's runs), per faction
  of the towers;
- **the wave cost** per faction and wave number (from `object_type.cost`), which the rule of 5.2 keeps equal.

### 7.3 What "fair" means (the targets, unverified)

1. **Mirror matches first**: the same faction on both sides must win about half of the time on each side (within the
   interval). If not, the layout is unfair (a corridor shorter, a tower placed better) and the map is fixed before any
   faction is tuned.
2. **Cross-faction matches**: every pair's win rate within 45% to 55% in the armies-only runs and in the Burton runs.
3. **Tier by tier**: against the same standard waves, a faction's tier k holds within 15% of the other factions' tier
   k (the time it stands and the value it kills), so no faction's tier 1 is a wall while another's is paper; and Burton
   alone needs about the same time to take down each faction's tier k.
4. **Tuning order**: the knobs of 4.4 in the map's own file only (contents, health, weapon numbers, power), one change
   per round, each round's tables in its PR. The runner proposes nothing by itself in the first version; a person or an
   agent changes one knob and runs the matrix again. An automatic search over the knobs is a later step if the manual
   rounds are slow.
5. **The owner plays the result**; a playtest finding becomes a test (the project's rule) and, when it is about
   balance, a new measured case in the runner.

## 8. Burton: respawn and the hospital

### 8.1 Respawn

**(owner)** Burton comes back at his base after about 10 seconds. The engine has no unit respawn (only
`RebuildHoleBehavior`'s building holes), so it is the map's triggers:

```
category "Hero"

trigger "Burton enters" category "Hero" {
  events {
    map.init()
  }
  actions {
    trigger.run(trigger("Burton respawns"))
  }
}

trigger "Burton dies" category "Hero" {
  events {
    object.did_die()
  }
  conditions {
    object.is_kind_of(event.object(), kind_of("HERO"))
    object.controlling_player(event.object()) == slot_player(3)
  }
  actions {
    wait(10)
    trigger.run(trigger("Burton respawns"))
  }
}

trigger "Burton respawns" category "Hero" {
  events { }
  actions {
    if player.are_allies(slot_player(3), start_player(1)) {
      object.create(object_type("AmericaInfantryColonelBurton"), slot_player(3), waypoint("Hero respawn 1"))
    } else {
      object.create(object_type("AmericaInfantryColonelBurton"), slot_player(3), waypoint("Hero respawn 2"))
    }
  }
}
```

Stock behaviour that stays: his remote charges vanish when he dies, his timed charges stay; `MaxSimultaneousOfType = 1`
is checked only when building (`Player.cpp`, `BuildAssistant.cpp`), not for a created object, which is right here since
the old Burton is dead. The new Burton is a new object: regular rank (11, whether he keeps his rank). The human is not
defeated while Burton is dead because victory is the map's (3.3, item 6).

### 8.2 The hospital spot

**Proposal, content only**: an object in the map's INI, `CorridorsHospital`, with a stock look (the tech hospital's
model by `ObjectReskin`, an existing INI block, `Core/GameEngine/Source/Common/INI/INI.cpp:138`) and an
`AutoHealBehavior` with a `Radius` (as the Ambulance heals around it), `KindOf = HERO` so it heals Burton and not the
waves, the amount and radius **unverified** (a full heal in about 10 s as a first try). It is placed in each base next
to the respawn point, owned by `teamStart<N>`, `objectIndestructible` and unselectable. `AutoHealBehavior` heals the
owner's and allied objects (`AutoHealBehavior.cpp`), so each base's hospital heals the Burton allied with that base and
never the other side. No engine change. The stock Tech Hospital itself is not used: it heals every infantry unit of its
owner anywhere on the map (`AffectsWholePlayer`).

## 9. Phases and pull requests

| Phase | Content | Done when |
|---|---|---|
| 0. Spikes | answers, no product code: a `map` controlled slot as a plain `AIPlayer` in a skirmish and a LAN game (3.3, item 5); which field takes a tower off when power is short (4.4); weapon overrides of a map cleaned for the next game (4.4); `aiAttackFollowWaypointPath` on a long corridor path with 10 units (stuck units, bunching); `AutoHealBehavior` with `KindOf = HERO` and a radius; the stock costs of 5.2's units | the answers written next to each item here |
| 1. The engine bricks | the slot rules (3.3), `objectForSide` and `objectContents` (4.2, 4.3), the trigger functions of 5.1, victory by triggers (6), the test tools (7.1) | each PR's tests green; old maps and replays unchanged |
| 2. The headless map and the runner | the generated test map with its slot rules, bases, towers, waves, respawn, hospital and victory; `run-corridors-map-tests-macos.sh`; `balance.py` and the Burton bot | the matrix runs end to end and prints its tables |
| 3. Balance rounds | map file changes only, one knob per round | the targets of 7.3 met |
| 4. The playable map | drawn in the editor (terrain, props, paths), the same triggers and INI | the owner plays it |

### 9.1 Pull requests, in order

"After" lists the PRs that must be merged first ("-": none). S-numbers are the sandworm plan's rows (11.1); PR #57 is
the open map INI layer (sandworm row 10). Each PR carries its own tests by the project's rules (unit tests where the
code allows, headless map tests where the engine's singletons are in the way, the CI's replays unchanged unless it
says why).

| # | PR | Tests | After |
|---|---|---|---|
| C1 | **Slot rules in the map file**: `map_slots` and `map_rules` in `Core/Libraries/Source/EndMap`, their checker, the canonical content, the format version step | library: round trip, refused rules, identity changes with a rule, a map without them byte-identical | - |
| C2 | **The map list carries the rules**: `MapCache::addMap`, `MapMetaData`, `MapCache.ini` read and write | unit: `MapCache.ini` round trip; a map with and without rules | C1 |
| C3 | **The game start obeys the rules**: the slot check in `startNewGame`, per-slot faction lists in the random pick, `starting_objects = none`, `start_positions = none` with the camera at the first ally | headless: `-testMap` on a generated 3-slot map, no Command Center or dozer for the slots, the human without a start spot, a broken setup refused; replays unchanged | C2 |
| C4 | **A slot controlled by the map**: `controller = map` gives a plain `AIPlayer`, the difficulty kept on the player | headless: such a slot builds nothing and moves nothing for 5 minutes, a placed unit of it still shoots an enemy; a LAN game of it (the LAN harness's CRC check) | C3 |
| C5 | **The skirmish and LAN lobbies obey the rules**: setup, locked controls, the faction and team lists, start spots, `startPressed` | the lobby's setup code split from its gadgets where needed for unit tests; a manual check in the gui-sandbox VM under a lease | C2 |
| C6 | **Victory by triggers**: the `victory = triggers` rule in `VictoryConditions`, the per-player defeat flag, `player.defeat(player)` | headless: a player with no objects is not defeated; `player.defeat` ends the game for the last alliance, on every client | C3, S13 |
| C7 | **`objectForSide`**: the property, its use at load next to `teamStart<N>`, the editor's property and side filter (both clients) | headless: three variants of one base, each faction's game has only its own; unit test of the rule | - |
| C8 | **`objectContents`**: the property, the units made inside at load, the checker against `ContainMax` and the container's rules, the editor's property | headless: a Firebase, a Bunker and a Tunnel Network with contents shoot from the first frame; an over-full list refused; save and load keep the riders | - |
| C9 | **Player calls**: `side`, `player.side`, `difficulty`, `player.difficulty`, `player.are_allies`, `slot_player` | library: checker and VM; headless: the values in a 3-slot game | S13, C4 |
| C10 | **`object.create`** (action and call) | library; headless: a created Ranger and a created Burton exist, belong to the player, count for the score, the CRC is the same on two clients | S14, S15 |
| C11 | **`object.attack_move_path`** | headless: a created squad walks a 3-waypoint path, fights an enemy on the way and goes on | C10 |
| C12 | **`object_type.cost`** | library; headless: the stock costs of 5.2's units | S13 |
| C13 | **Test tools**: `-testMapResult`, `-testMapDeathLog`, `-testMapTeam`, `-testMapAIDifficulty` per slot | headless runs on a stock map, the lines checked | - |
| C14 | **The corridors test map**: generated by editor agent commands, its slot rules, the three base variants with `objectForSide` and `objectContents`, the map INI (hospital, power, first numbers), the triggers of 5, 6 and 8, `run-corridors-map-tests-macos.sh` (the map starts, waves leave and meet, a tower falls, Burton dies and comes back in 10 s, the hospital heals him and not a Ranger, destroying a Command Center ends the game for its alliance) | the script on the CI's macOS map step | C3, C4, C6, C7, C8, C9, C10, C11, C12, C13, S17, S20, S21, S22, #57 |
| C15 | **The balance runner and the Burton bot**: `balance.py`, the matrix, the tables, a short run set on the CI and the full one on casablanca by hand | the runner's own unit tests on recorded lines | C14 |
| C16+ | **Balance rounds**: one knob per PR, its tables in the PR body | the runner's targets | C15 |
| C17 | **Editor: slot rules UI and the preset** (both clients, the agent server's commands) | editor core tests; the agent server round trip | C1 |
| C18 | **The playable map** drawn in the editor, for the owner's playtest | the map's tests of C14 on the real map | C14, C17, S34, S35, a balance round meeting 7.3 |

## 10. Tests that must stay green

The Cross-platform Replay Tests, `run-end-trigger-tests-macos.sh`, `run-hormuz-map-tests-macos.sh`,
`run-bay-of-pigs-map-tests-macos.sh`, `run-pripyat-map-tests-macos.sh`, the map INI layer's tests, the save migration
tests. Every playtest bug gets a test that fails before the fix and passes after.

## 11. Open questions for the owner

1. **Layout**: left and right bases with three corridors (2, my proposal), or Dota's corners?
2. **The Command Center's protection**: may it be attacked from the start, or only after the tier-3 towers in front of
   it fall (Dota's rule; the map would make it `objectIndestructible` until then, by triggers)?
3. **Burton after a respawn**: a new regular Burton (vanilla behaviour of a new object), or does he keep the rank he
   had?
4. **The human's faction** (his command bar's look, the announcer's voice, his general's promotions): always America,
   Burton's own, or his ally's faction?
5. **Start spots of the computer players**: may the human swap which base each one holds ("maybe" in the brief), or
   is faction 1 always west?
6. **What difficulty changes**: only the waves' size (5.2, my proposal), or also the towers?

By the balance runs, not questions: every number of 4.4, 5.2 and 8.2, the corridors' lengths, the wave interval and
growth, the hospital's heal, the side paths for Burton.
