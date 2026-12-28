# The sandworm map: engine features through content (plan)

Status: plan, 21/12/2026, revised the same day twice with the owner's answers (section 12); phase 0 (the spikes) done
the same day, its answers next to each spike ("Phase 0 answer", line numbers from dev `854df52cd`); phase 1 is
split into pull requests in 11.1; revised 23/12/2026 by the owner's rule of 1 (a map works from its own file). The
map idea is the owner's of 20.12/2026; it sits in Later, after Hormuz. Owner
decisions are marked **(owner)**; everything else is a proposal to confirm. Engine line numbers are from dev `62c45f71c`. The trigger system
this builds on is `END-TRIGGERS-DESIGN.md` (called "the design" below; section numbers like 9.10 are its sections).

## 1. Goal and the rule it follows

**(owner, 21/12)** The worm is a neutral-hostile unit whose behaviour comes from the map's triggers. It is not a one-off
engine module for one map: the engine gets general trigger functions and capabilities that any map can reuse, and the
worm itself is content (a model, animations, sounds, the map's INI and its triggers). This replaces the earlier
research's proposal of a dedicated `WormAIUpdate` module.

**(owner, 23/12)** A map works from its own file only: nothing it needs may sit in a shared static data file of the
game that the map silently depends on. When the map cannot express something and the engine is ours to change, the
engine gets it as a general mechanism any map or store can reuse, not a special case for this map. So the units'
`SWALLOWED` modules are the sandworm map's own INI (4.2), carried by the map INI layer (3.6); PR #54, which put them in
a static `Data/INI/EndSwallowedModules.ini` loaded by a fixed path, was closed.

**(owner, 20.12 and 21.12)** The map:
- a symmetric tournament map, bases in the corners, a desert in the centre (1/3 to 1/2 of the map) that armies must
  cross, like the strait on Hormuz;
- **one** creature lives under the sand; the point is that players must watch where it is to cross the centre;
- every ground unit of the players on the sand draws it at once, infantry included (nothing has to linger first), and
  so do weapon fire on the sand and, once, every bomb or fire strike that lands in it, as if a unit had appeared there
  for a moment;
- it keeps one target until that target is gone (swallowed, dead, or out of its zone), stops for about a second as if
  thinking, then picks the next (6.6);
- it crawls to it as a visible hump moving through the sand, surfaces (a transition animation), opens its mouth and
  swallows a ground unit, which dies and leaves nothing behind: infantry say their own death voice, vehicles get a
  crunch, and the owner hears "unit swallowed" instead of "unit lost";
- buildings are not eaten: its hump grazes them when it passes by;
- it never touches flying aircraft; a helicopter that has landed in the sand is a ground unit to it, as to a Scorpion;
- fast vehicles (Humvee, Technical) outrun it; infantry and the Nuke Cannon do not; players lure it on one flank and
  cross on the other;
- it can never be hurt (like a Warcraft III paladin under Divine Shield), never leaves the desert (it turns back at the
  edge), shows to everyone who sees its spot and never on the radar;
- it must look beautiful; its design and its name must not be Dune's.

What is content and what is engine:

| Part | Content (data of the map) | Engine (general, reusable) |
|---|---|---|
| The creature's object | an `Object` in INI: KindOf, body, locomotor, weapon, draw states, radar priority | nothing new |
| Its player | a side of the map (section 2) | nothing new; editor support for sides (9.3) |
| Invincible, not a target, never air | map object properties, KindOf and weapon flags (3.2, 3.3) | nothing new |
| Hump, surfacing, bite | `W3DModelDraw` condition states, `PreAttackDelay`, particle systems | nothing new |
| What draws it | the map's triggers | area events, a fire event, the impact events, positions, object variables, loops, game time (5, 6) |
| Hunting, thinking, turning back | the map's triggers | `object.attack`, `object.stop`, `object.move_to`, `object.position`, `distance`, `wait`, `trigger.run` (5, 6) |
| Swallowing | the creature's weapon (`DeathType = SWALLOWED`) | a new death type that leaves no remains (4) |
| The swallow's sound | a die module for `SWALLOWED` on each unit, in the map's INI (`Object X` + `AddModule`): infantry their own voice, vehicles a crunch | `FXListDie` and `DestroyDie` with `DeathTypes = NONE +SWALLOWED`; die modules obey their `DeathTypes` (4.2); the map INI layer changes the game's objects for one game only (3.6) |
| Grazing buildings | the map's triggers | a loop around an object, `object.is_moving`, `object.damage` (6) |
| The owner's alert | the map's triggers; a "unit swallowed" sound and a radar event kind in the map's INI | `object.will_announce_loss` with `event.prevent_default()` (5.6), `sound.play_for`, `radar.create_event_for`, radar event kinds in INI (4.5) |
| Art and sound | files inside the `.endmap` | models, textures and sounds carried by a map (8, phase 3) |

## 2. Its player: a built-in Neutral Hostile (owner, 21/12/2026)

**The owner asked**: why a separate player; is there no neutral-hostile player like Warcraft III's?

**Warcraft III** gives every map fixed extra players besides the slots: Neutral Hostile (the creeps: they attack every
player), Neutral Passive (critters, shops), Neutral Victim and Neutral Extra. A map puts a creep on Neutral Hostile and it
is everyone's enemy without any setup.

**Generals and Zero Hour have one built-in extra player only**, checked in the engine:
- **The neutral player.** `PlayerList` always makes it; it is the side with an empty name in the map's side list
  (`PlayerList::newGame`, `PlayerList.cpp:141-144`). Every player is set NEUTRAL toward it (`PlayerList.cpp:211-215`), and
  a relationship nobody set is NEUTRAL anyway (`Player::getRelationship` returns NEUTRAL when it has no entry,
  `Player.cpp:517-539`). It owns tech buildings nobody holds and the map's unowned objects (design 13.3, item 5). It is
  nobody's enemy and cannot be one: making it hostile would make every uncaptured derrick and every neutral prop
  hostile with it.
- **The civilians are not built in.** `PlyrCivilian` is a side every EA map defines by convention, with faction
  `FactionCivilian`. The engine knows only the faction: in a tournament game it keeps the sides of that faction and
  drops every other side of the map (`SidesList::prepareForMP_or_Skirmish`, `SidesList.cpp:484-496`), and such a player
  is not a playable side (no slot, no score screen line, `Player::isPlayableSide`). Its relationships are whatever its
  side lists (`playerEnemies`, `playerAllies`, applied in `PlayerList.cpp:191-209`); EA's maps list none, so the
  civilians are NEUTRAL to everyone. Civilian cars, buildings and their garrisons belong to it.
- **No hostile-to-all player exists.** EA's own campaign and challenge maps that need hostile neutrals define their own
  sides with enemies lists.

**The owner's decision (21/12/2026): END gets a built-in Neutral Hostile player, as Warcraft III has.** The creature
belongs to it. A map side of faction `FactionCivilian` with `playerEnemies = player0 .. player7` (the earlier draft) is
dropped as the main path: the spike below shows that list never reaches the game, and every map author would have to
know the trick. The two bugs that spike found stay as general fixes of their own (2.2); the creature does not depend on
them.

### 2.1 The Neutral Hostile player in the engine

- **What it is.** A second built-in extra player next to the neutral player: fixed name `PlyrNeutralHostile` (name to
  confirm; shown as "Neutral Hostile"), faction `FactionCivilian`, not human, one default team `teamPlyrNeutralHostile`,
  no build list, no scripts of its own. A map places objects in it as in the neutral player: the object's team is
  `teamPlyrNeutralHostile`.
- **Relationships, both ways.** In `PlayerList::newGame`, after the map's lists are applied: every player but the neutral
  player, the observer and itself is ENEMIES toward it and it is ENEMIES toward each of them. This is set by the engine,
  not by a list in the map, so the slot players' names and their number do not matter (the trap of 2.2, item 1). The
  neutral player stays NEUTRAL to it as to everyone.
- **No computer player behaviour.** It is a plain `AIPlayer` like any non-skirmish side; the spike saw such a player
  never move its units or build. Its units act only on their own (`AutoAcquireEnemiesWhenIdle`) or by triggers.
- **Out of the game's bookkeeping** by its faction, as the civilians are: not a playable side (`Player::isPlayableSide`),
  not counted for victory (`VictoryConditions`, `VictoryConditions.cpp:347-356`, skips `FactionCivilian`), no score
  screen line. One change is needed: the skirmish computer player picks its main enemy among all ENEMIES with objects
  (`AISkirmishPlayer::acquireEnemy`, `AISkirmishPlayer.cpp:494-495`), so it would send its army at the Neutral Hostile
  player; `acquireEnemy` skips it (Warcraft III's computer players do not make the creeps their enemy either). Its units
  still shoot creeps they meet, as any unit does at an enemy.
- **When it exists: only when the map asks, by a map flag.** The world dict (the map's `WorldInfo`, read by
  `WorldHeightMap`, `WorldHeightMap.cpp:786`) gets a bool `endNeutralHostile`. When it is true,
  `GameLogic::startNewGame` adds the side and its team right after the observer (`GameLogic.cpp:1602-1624`), in every
  game mode, before `validateSides` and `ThePlayerList->newGame()`. A flag, not "an object is placed in it", because:
  a map may give it objects only later, by triggers (a creep camp that spawns); the player then exists from the first
  frame on every client, decided by the map file alone; and deleting the last placed object does not silently change the
  player count. The editor sets the flag itself when the map saves with anything that uses the player (an object in its
  team, a trigger naming it) and clears it otherwise, so the author never sees it. An object that names its team on a map
  without the flag goes to the neutral player, as today for any unknown team (`PlayerList::validateTeam`), and the log
  says so.
- **Old maps, replays and saves stay byte-identical.** Without the flag no side, team or player is added:
  `PlayerList::crc` writes `m_playerCount` and every player (`PlayerList.cpp:406-412`), so the logic CRC is the same
  bytes, and `PlayerList::xfer` writes the same count and players (`:419-444`). With the flag every client adds the same
  player at the same index, so the CRCs agree; a save of such a map stores one more player, and its load rebuilds the
  players from the same map (flag included), so `PlayerList::xfer`'s check that the saved count equals the map's
  (`:434-438`) holds. No new save version is needed. Tests (phase 1): a replay of an EA map played before and after the
  change, the same CRCs; the same headless map with and without the flag, identical CRCs and player lists except for the
  added player; a save and load in the middle of a game of a flagged map; a LAN game of it (the CRC check of the LAN
  harness).
- **Room in `MAX_PLAYER_COUNT` (16).** A game has the neutral side (side 0 of every map), the map's `FactionCivilian`
  sides (EA's multiplayer maps: one, `PlyrCivilian`), up to 8 slot players (`MAX_SLOTS`) and the always-added
  `ReplayObserver`: 11 for a usual map, 12 with Neutral Hostile, so 4 more civilian sides fit. Past 16,
  `SidesList::addSide` drops the side silently in a release build (`SidesList.cpp:712-717`, only a debug assert). So the
  editor's checker counts: map civilian sides + 8 + neutral + observer + (Neutral Hostile) must be at most 16, else an
  error on save; and the engine logs an error when `addSide` drops a side.
- **Editor**: the players list shows "Neutral" and "Neutral Hostile" first, both fixed (not deletable, not renamable);
  placing an object offers both. The "Neutral hostile" preset of 9.3 is dropped.
- **Its other teams.** In version 1 the player has only its default team; extra teams for it (creep camps as teams)
  come with 2.2, item 2.

### 2.2 The map-side experiment and the two general bugs it found

**Spike (phase 0):** the side with its team and pre-placed creature survives a 4-player skirmish and a LAN game; what the
engine's computer player of a `FactionCivilian` side does with its units on its own (nothing is expected).

**Phase 0 answer (21/12/2026).** Tried headless on macOS (dev `854df52cd`, -noaudio): a copy of TournamentB with a side
`PlyrDesert` (faction `FactionCivilian`, not human, `playerEnemies = player0 .. player7`), its default team
`teamPlyrDesert` and a second team `DesertHunters`, Humvees as stand-ins for the creature and a slot player's Rangers next
to them, a 4-player skirmish (three computer players), 1800 frames. Found:
- **The side survives**: the game has a player `PlyrDesert`, and the objects of its default team `teamPlyrDesert` are its.
- **A second team of the side does not survive**: its object became the neutral player's. In a skirmish or a
  multiplayer game `SidesList::prepareForMP_or_Skirmish` clears the map's teams (`m_teamrec.clear()`, `SidesList.cpp:477`)
  and only the default teams come back (`SidesList::validateSides`); `PlayerList::validateTeam` then gives an object of a
  missing team to the neutral player (`PlayerList.cpp:274-281`).
- **The enemies list is lost**: the side is NEUTRAL to every slot player. `SidesList::validateSides` already runs when the
  map's sides are read (`SidesList.cpp:299`), before `GameLogic` adds the slot players, and `validateAllyEnemyList`
  (`SidesList.cpp:755-784`) drops every name that is no side yet, so `player0` .. `player7` are gone before
  `PlayerList::newGame` applies the list. Seen: the side's Humvee (`AutoAcquireEnemiesWhenIdle = Yes`) stood 36 units
  from a slot player's Ranger for 900 frames without a shot, and an EA `NAMED_HUNT` on another one left it standing; a
  forced `NAMED_ATTACK_NAMED` killed the Ranger (a forced attack needs no relationship, as said above). So the text above
  ("a name with no player in this game is only logged") holds for `PlayerList::newGame` only; the list never gets there.
- **Its computer player does nothing**: a plain `AIPlayer` (the side is not a skirmish side, `Player::setPlayerType`); none
  of its units moved in 1800 frames, and with `AutoAcquireEnemiesWhenIdle = No` (3.6) the creature acquires nothing itself.
- **The relationship is one way**: a side's list sets only its own view (`PlayerList.cpp:191-209`); the slot players stay
  NEUTRAL to it, so their units never auto-fire at it (fits `UNATTACKABLE`, 3.2).
- **A LAN game** takes the same path (`GameLogic` calls `prepareForMP_or_Skirmish` for a multiplayer session and a
  skirmish alike, `GameLogic.cpp:1455`), and behaves the same: run with the LAN harness
  (`scripts/qa/network/run-lan-test-linux.sh`, a Linux build of the same dev on casablanca, two human instances in
  their own containers and two computer players, 900 frames, the joiner received the map by transfer): the side's player
  owns the two Humvees of its default team, the neutral player the one of the second team, the slot player's two Rangers
  next to the side's Humvee were alive at the end, and the logic CRCs of both instances were equal.

These are bugs for any map that defines its own sides, not only for the creature, so they keep their own general fixes
(tentative, after the Neutral Hostile player; the creature does not need them):
1. **Enemies and allies naming slot players are erased at load** (engine, `SidesList::validateAllyEnemyList`): when the
   map's sides are read, a name of the slot players' form (`player0` .. `player7`, the names `GameLogic` gives the slots,
   `GameLogic.cpp:1476`) is kept; `PlayerList::newGame` already skips, and logs, a name with no player in this game
   (`PlayerList.cpp:196-198`). Any map side may then be hostile or allied to the slot players, whatever their number.
   EA's maps cannot name them (WorldBuilder offers only the map's own sides), so they load as before and no replay
   changes. Tests: a headless map test where the side's unit auto-acquires a slot player's unit, and the same map with
   two slot players (names up to `player7` with nobody behind them) loads and plays.
2. **A second team of a kept side goes to the neutral player** in a skirmish or a multiplayer game (engine,
   `SidesList::prepareForMP_or_Skirmish`): the teams of the sides it keeps (the `FactionCivilian` sides, and the Neutral
   Hostile player's teams once it has more than one) are kept with them instead of only the default teams coming back.
   On EA maps that would change who owns such objects (their CRCs and replays), so it applies only to END map files (the
   END map format version, 7); EA's maps keep today's behaviour. Until then the editor's checker warns about an object in
   another team of a `FactionCivilian` side on a multiplayer map ("in a skirmish or a multiplayer game this object
   becomes the neutral player's"). Tests: a headless skirmish of an END map, the second team's object stays its side's;
   the same with an EA map, it goes to the neutral player as before.

## 3. The creature in the engine

### 3.1 One creature, a placed map object

**(owner)** One creature. It is placed on the map (in its team of section 2) and given an object name, so the triggers
find it with `object_named` (6.2).

### 3.2 Invincible all the time, not a target

**(owner)** It can never be hurt. All content, no engine change:
- **Invincible**: the placed object's `objectIndestructible` property (WorldBuilder's "Indestructible" checkbox), which
  the engine applies when it creates the object (`Object.cpp:3332`) and which makes `ActiveBody::attemptDamage` return
  before any damage, of every type, `UNRESISTABLE` and script kills included (`ActiveBody.cpp:300-302`). Kept in save
  games (`ActiveBody.cpp:1490`). It is the engine's own "cannot be damaged at all", the Divine Shield.
- **Not a target**: KindOf `UNATTACKABLE`: `WeaponSet::getAbleToAttackSpecificObject` refuses such a victim for every
  attacker and every command (`WeaponSet.cpp:487-489`), so no unit and no AI wastes fire on something that cannot be
  hurt.
- **Not selectable**: KindOf `NO_SELECT` (`Object::isSelectable`, `Object.cpp:2846-2858`; compiled in because END builds
  have `RETAIL_COMPATIBLE_CRC` 0, `BaseDefines.h:22`). My call: never selectable, surfaced or not. Selecting it would give
  no command and no useful panel (it cannot be attacked), and a click on the sand near the hump should still order units
  as usual. What players need, its position, they get by seeing it.
- **Visible to whoever sees the spot, never on the radar** **(owner)**: the hump and the surfaced body are drawn like any
  object under the shroud rules; `RadarPriority = NOT_ON_RADAR`.
- **Not in the way**: KindOf `NO_COLLIDE`, no crushing. **Spike (phase 0):** whether the pathfinder still reserves cells
  for it (`TheAI->pathfinder()->updatePos`, `Object.cpp:2452`), so units would walk around the hump; if so, the fix is
  general (a KindOf the pathfinder skips), not creature code.

  **Phase 0 answer (21/12/2026): yes, it reserves them; a problem.** `Object::setTriggerAreaFlagsForChangeInPosition`
  calls `Pathfinder::updatePos` for every object with an AI (`Object.cpp:2452`), and `updatePos`
  (`AIPathfind.cpp:6590`) skips only `KINDOF_IMMOBILE` objects and objects not moving on the ground; `updateGoal`
  (`AIPathfind.cpp:6364`) reserves its goal cells the same way. Neither tests `NO_COLLIDE`. Its cells then carry its ID
  (`PathfindCell::setPosUnit`): while it stands (`UNIT_PRESENT_FIXED`) other ground units neither path into them nor take
  a goal there (`AIPathfind.cpp:1320`, `:1396`), and while it moves they are a moving obstacle. `NO_COLLIDE` only turns off
  physics collisions (`PartitionManager.cpp:1920`) and the object's own "get out of my way" to others (`moveAllies`,
  `AIUpdate.cpp:1681`). So units would walk around the still creature under the sand, which nobody sees. The code is
  unambiguous; not run.

  **The general fix, planned**: a new KindOf, `IGNORED_BY_PATHFINDER` (name to confirm), appended before `KINDOF_COUNT`:
  `Pathfinder::updatePos`, `updateGoal`, `removePos` and `removeGoal` do nothing for such an object, so it never enters a
  cell, while it still finds its own paths like any unit. Not `NO_COLLIDE` itself: EA's Angry Mob members (GLA and its
  generals) and the Firestorm wall segments are `NO_COLLIDE` objects with an AI and a ground locomotor, and changing what
  `NO_COLLIDE` means would change how every unit paths around them, so replays with a mob would change. KindOfs are saved
  by name (`BitFlags::xfer`), and with one more the KindOfs (about 120 in Zero Hour) still fit the mask's two 64-bit
  words, so saves and the template CRCs stay as they are. Tests: a headless map test where a unit's path crosses the
  still creature (no detour) and passes a still unit of the same template without the KindOf (a detour, as today).

The earlier draft's `object.set_status` and the "attackable while surfaced" branch are dropped.

### 3.3 Flying aircraft are immune, landed ones are not

**(owner)** Only flying aircraft are immune; a landed helicopter is prey, as a Scorpion can attack it. The engine draws
this line already: an object is an air target while its locomotor marks it `OBJECT_STATUS_AIRBORNE_TARGET`
(`Object::isAirborneTarget`, `Object.h:222`), which a landed helicopter is not.
1. **The weapon** (content): `AntiGround = Yes`, `AntiAirborneVehicle = No`, `AntiAirborneInfantry = No`,
   `AntiParachute = No`. The engine refuses an attack its weapon cannot make, so it cannot bite a flying aircraft or a
   paratrooper whatever the triggers do, and can bite a landed one.
2. **The triggers** skip objects that are airborne targets now (`object.is_airborne`, 6.2), not objects of KindOf
   `AIRCRAFT`.

### 3.4 The hump, the surfacing, the bite: the weapon's own timing

The engine already sequences an attack with states the draw module shows:
- moving under the sand: condition state `MOVING`: the hump (a crawling mound) with sand particle systems on bones;
- still: `DefaultConditionState`: nothing above the sand, or a faint ripple;
- surfacing and opening the mouth: the weapon's `PreAttackDelay` (`PreAttackType = PER_SHOT`), during which the object
  has `PREATTACK_A`: the transition animation;
- the bite: `FIRING_A` and the weapon's `FireFX` (sand, the jaws; the victim's sounds are 4.2's);
- the dive back: `BETWEEN_FIRING_SHOTS_A` / `RELOADING_A`, or a model condition the triggers set (phase 2).

So "crawls, surfaces, opens its mouth, bites" is one forced attack of its weapon, and the timings are the weapon's INI
values (by playtest). EA's terrain deformation `SeismicSimulation` (`TerrainVisual.h`, used by `BunkerBusterBehavior`,
disabled in the stock game) is an optional client-only layer for the hump in phase 3; the logic never reads it.

The bite weapon kills: `DamageType = UNRESISTABLE` (armor cannot lower it, `Armor.cpp:64`), a damage larger than any
ground unit's health (a technical value meaning "always kills", not a balance number), and `DeathType = SWALLOWED`
(section 4). The AI only attacks with a weapon whose estimated damage is not zero (`WeaponSet.cpp:731`), which this one
is not.

### 3.5 Movement and staying in the desert

- Speed and turning are its `Locomotor` (content, by playtest); that is what makes a Humvee or a Technical outrun it and
  infantry or a Nuke Cannon not.
- **(owner)** It never leaves the desert and turns back at its edge. The triggers send it only to targets and points
  inside the desert area, give up a target that leaves it, and when the creature itself crosses the edge send it back to
  the last point inside where it was seen (6.6).

### 3.6 Its INI (sketch, every number by playtest)

```
Object DesertCreature                    ; name to choose with its look (12, item 1)
  Draw = W3DModelDraw ModuleTag_Draw
    DefaultConditionState                ; under the sand, still
    ConditionState = MOVING              ; the hump
    ConditionState = PREATTACK_A         ; surfacing, the mouth opens
    ConditionState = FIRING_A            ; the bite
  End
  KindOf = UNATTACKABLE NO_SELECT NO_COLLIDE
  RadarPriority = NOT_ON_RADAR
  WeaponSet  Weapon = PRIMARY DesertCreatureBite
  Behavior = AIUpdateInterface ...       ; AutoAcquireEnemiesWhenIdle = No: only the triggers choose
  Locomotor = SET_NORMAL DesertCreatureLocomotor
End
Weapon DesertCreatureBite                ; AntiGround only (3.3); UNRESISTABLE, DeathType = SWALLOWED (3.4, 4)
```

The placed object has `objectIndestructible` set (3.2). **Spike (phase 0):** which of these blocks the map's INI layer
accepts as new definitions (`Object` and `Weapon` are used by the shipyard map already; `Locomotor`, `ParticleSystem`,
`AudioEvent` to check).

**Phase 0 answer (21/12/2026).** The map's INI rows go through the engine's own parser (`GameLogic::loadMapINI`,
`INI::loadText` with `INI_LOAD_CREATE_OVERRIDES`), so every block of the engine's block table (`theTypeTable`,
`INI.cpp:94-158`) is read; a block name not in it ends the map load (`INI_UNKNOWN_TOKEN`, `INI.cpp:481-485`). Tried
headless on macOS: one map INI with new `Locomotor`, `ParticleSystem`, two `AudioEvent`s (`Type = world shrouded
everyone` and `Type = ui voice player`), `FXList`, `ObjectCreationList`, `Armor`, `Weapon` (`DamageType = UNRESISTABLE`,
a spare death type) and an `ObjectReskin` completed by an `Object` block with that armor and weapon: the map loads and the
object exists (`TEST_MAP object SpikeCreature template=yes`). Every block of the sketch above is accepted. Two rules
found on the way: an `ObjectReskin` takes only the fields of its reskin table (a `Locomotor` line there fails the load:
it goes in a following `Object` block of the same name), and a name another block refers to must be defined above it
(`INI::parseFXList`, `parseArmorTemplate` and the like look it up while parsing and keep null for an unknown name).

**A problem found: some blocks outlive the map.** Only some stores keep a map's definitions as overrides that
`GameLogic::reset` removes at the end of the game: `Object` / `ObjectReskin` (`ThingFactory`), `Weapon`, `Locomotor`,
`SpecialPower`, `Science`, `CommandButton`, `CommandSet`. The others write into the game's own data and nothing undoes
it: `Armor`, `ObjectCreationList`, `FXList` (their `reset()` is empty, `Armor.h:105`, `ObjectCreationList.h:193`,
`FXList.h:198`), `DamageFX` (`DamageFX.cpp:306`), `Upgrade` (`UpgradeCenter::parseUpgradeDefinition` writes into the
existing or a new entry), `ParticleSystem` (parsed into the existing template) and `AudioEvent` (`AudioManager::reset`
keeps the event list). So a map that defines one of those under a name the game has (say `Armor HumveeArmor`) changes it
for every later game of that process, on any map, and only on the clients that played the map: `Armor`, `ObjectCreationList`,
`Upgrade` and `DamageFX` are logic, so a later multiplayer game would desync. A new name stays too, and a second map
defining the same name inherits the first map's fields (a `ParticleSystem` is not cleared before it is parsed again).
Read in the code, not run (a headless run prints none of these stores; `-testMapThen` plays two maps in one process, but
nothing it prints reads them).

**The general fix, planned**: one map INI layer, a general mechanism every store plugs into, the same idea as
`Overridable`. A map's INI may change the game's existing definitions as the game's own INI can, `Object X` with
`AddModule` / `ReplaceModule` / `RemoveModule` included (the units' `SWALLOWED` modules, 4.2), and everything it changes
lasts one game. For the stores of the second list: before
the map's INI is read, the store starts recording; the first time a map block touches a name, the store keeps the
entry as it was (a copy, or "absent"); `GameLogic::reset` restores them in reverse order and ends the layer. One small
class per store, or one template over the store's map type (`MapIniLayer`, name to choose), with a unit test per store
(define, redefine, restore) and a headless `-testMapThen` test: map A redefines an `Armor`, an `ObjectCreationList` and
an `Upgrade` of the game, map B (no INI) plays with the game's own, and its logic CRC equals that of B played alone.
The first PR of it (11.1 row 10) brings the layer, `Armor` and a test that a map's `AddModule` on a game object (the
Ranger) works in its game and is gone in the next; the other stores follow (rows 11, 12). Until then the creature's map defines only new
names of those stores, which is safe for logic as long as no other map uses the same names.
The editor's INI help says both rules above (the reskin table, defined above use).

## 4. The swallow: a real death that leaves nothing

**(owner)** A swallowed unit must count as dead: death counters, `did_die`-style events and score losses see it, but
there is no wreck, no body, no pilot and no debris. Its own normal death voice plays, as the game already does; no shared
scream. Its owner hears "unit lost" and gets a radar mark. The earlier draft's "leave the world without dying"
(`object.destroy`) is dropped.

### 4.1 What the engine does at a death today

`Object::onDie` (`Object.cpp:4390`):
1. raises `object.did_die` (design 9.10);
2. calls every die module (4414-4419): each decides by its `DieMuxData` (`DieModule.cpp:71`) whether it applies: the
   death type in its `DeathTypes`, its veterancy levels, exempt and required statuses, and since 15/12/2026 the surface;
3. removes it from the radar, notifies its spawner and its team;
4. for its owner, if that player is watching: EVA "unit lost" and a radar event the space bar jumps to
   (`TheEva->setShouldPlay(EVA_UnitLost)`, `TheRadar->tryEvent(RADAR_EVENT_FAKE, ...)`, 4476-4483). `RADAR_EVENT_FAKE` is
   not drawn on the radar (`W3DRadar.cpp:581`): it only gives the space bar a place.

The kill was scored before (`ActiveBody` calls `Object::scoreTheKill`): the victim's player counts a unit lost
(`ScoreKeeper::addObjectLost`, `Object.cpp:2749-2751`).

What leaves remains are die modules: the units' INI chooses them by death type, and almost all take "every type except
a few". In Zero Hour's INI the Humvee's wreck is `SlowDeathBehavior` with `DeathTypes = ALL -CRUSHED -SPLATTED` and its
pilot `EjectPilotDie` with the same; the Ranger's fall and body are `SlowDeathBehavior` with `ALL -CRUSHED -SPLATTED
-EXPLODED -BURNED -POISONED ...`. The spare death types `EXTRA_2` .. `EXTRA_8` (`Damage.h:187-194`) are inside `ALL`, so
they leave the same remains. **The death voice is in the same modules**: Zero Hour plays it from the death's FX list (the
Ranger's `FX = INITIAL FX_RangerDie` in its slow death); the base game's `SoundDie` code in `onDie` is compiled only for
that game (4449-4473).

### 4.2 The swallow: a die module in content, and die modules that obey their `DeathTypes`

**(owner, 21/12/2026)** The swallow is content: a dedicated die module for `SWALLOWED` in the units' INI. The engine's
only part is that every existing die module obeys its `DeathTypes`. The two are separate below. **(owner, 23/12)** That
INI is the sandworm map's own (1, the rule): the map adds the modules to the game's units through the map INI layer
(3.6), so they exist only in a game on that map.

**The death type** (engine, small):
- **`DEATH_SWALLOWED`**, appended after `DEATH_POISONED_GAMMA` (every existing number stays, so saves and data keep their
  meaning; `DEATH_NUM_TYPES` stays far below the 32 bits of `DeathTypeFlags`, `Damage.h:239`). INI name `SWALLOWED`; the
  library's `death_type_names.h` gets it too (the game compares the names at load, design 9.10). The creature's bite
  weapon has `DeathType = SWALLOWED` (3.6).
- **`ALL` does not include it.** `ALL` in a `DeathTypes` line keeps meaning "every way to die that existed", so the
  game's and every mod's existing INI stays as it is and no existing module matches a swallow by accident. A module
  matches it only when its line names it: `DeathTypes = NONE +SWALLOWED`.

**The content part: this IS the content path.** A swallowed unit's look and sound are its own die modules for
`SWALLOWED`, in INI, with module classes that exist today; no engine code is written for them:
- every infantry and vehicle object the map can have gets, in the map's INI (`Object X` + `AddModule`), a `DestroyDie`
  with `DeathTypes = NONE +SWALLOWED`: the body is
  removed at once, nothing is left (the module that does nothing visible);
- infantry also get an `FXListDie` with `DeathTypes = NONE +SWALLOWED` naming an FX list that holds only the unit's own
  death voice (one sound-only FX list per voice set, `FX_SwallowedRanger` and the like): the Ranger says its own line;
- vehicles get an `FXListDie` with `DeathTypes = NONE +SWALLOWED` naming one shared FX list with the crunch sound
  (`FX_SwallowedVehicle`, its `AudioEvent` in the map's INI; until phase 3 a stock sound as placeholder, then the
  map's own sound, 8).
  **(owner)** Vehicles usually have no death voice, so they get the crunch;
- a map or a mod may give its own units other `SWALLOWED` modules (a dust puff, a scream) in the same way.
A content test (headless, phase 1) loads the sandworm map, lists every object of KindOf `INFANTRY` or `VEHICLE` that
can be built or placed and fails for one without a `DestroyDie` for `SWALLOWED`, so a new unit cannot forget it; the same
list without the map has none of them. The earlier draft's engine pieces
for this (a sounds-only mode of `FXList::doFXPos`, the engine destroying a swallowed object itself, the trigger's
`sound.play_at` crunch) are dropped.

**Found on the way (PR #54, 23/12), two general fixes in their own PR:** a module of an `AddModule` block no longer drops
the modules an object has from the default object (the campaign battleship lost its only `DestroyDie`, and the shipyard
map's INI failed to load); a file that continues objects (`INI_LOAD_MULTIFILE`) naming an object that does not exist is
an error, not a new object of only those lines.

**The engine part: every die module obeys its `DeathTypes`.** Today a die module's `DeathTypes` is only a promise:
`Object::onDie` calls every die interface, and each class decides whether to look at its `DeathTypes`. 22 of the 44
classes never do (the table below), so a `SWALLOWED` death would still run, for example, `NeutronBlastBehavior`'s blast,
`GenerateMinefieldBehavior`'s mines or a landed jet's wreck. The change, general for every death type:
1. **The test moves into `Object::onDie`'s module loop** (`Object.cpp:4413`): a remains module whose death types do not
   include the death is not called. The die interface gets `appliesToDeath(DeathType)`: a class with `DieMuxData`
   answers from it (its `DeathTypes`, `VeterancyLevels`, `ExemptStatus`, `RequiredStatus`, as `isDieApplicable` does
   today); a class with its own fields answers from them; a class with no death types at all answers as `ALL`. Old
   death types therefore reach every module exactly as today, and only `SWALLOWED` is held back, except where a module
   names it.
2. **Bookkeeping modules** (the table) are not remains: they keep other engine state right (an upgrade removed from its
   producer, production refunded, a container's riders, 4.3, parked aircraft, a tech building given back, slaves told),
   so they run for every death, `SWALLOWED` included; for them `appliesToDeath` is what it is today, and a `SWALLOWED`
   death counts as inside `ALL`. The kind is a property of the class (what its code does), not INI data.
3. **Classes that already test** keep their own test (it gives the same answer), so nothing else changes for them.
4. **`JetSlowDeathBehavior`'s ground path** runs today for every death type, its `DeathTypes` ignored
   (`JetSlowDeathBehavior.cpp:147-165`). With rule 1 it obeys them for every death type, which is the bug fixed; it could
   change an EA replay where a jet dies on the ground by a type its slow death does not list. Tentative: the replay check
   of the CI's replays decides; if one changes, rule 1 applies to `SWALLOWED` only for this class.
   **Done in phase 1 PR 2 (22/12/2026) for `SWALLOWED` only, and for every class:** an older death type reaches every
   module exactly as before (its own test decides), so no existing death changes; obeying the `DeathTypes` on the
   ground for every type would also leave a dead jet standing when no other module of it removes it. The fix for
   older types stays open (its own PR, with a headless test of a jet dying on the ground).
Tests: unit tests of `appliesToDeath` per kind of class; headless map tests: a swallowed Ranger, Humvee, loaded
transport, Overlord with a turret and a landed jet leave no object, no crate, no pilot, no wreck; a normal death of each
still does what it did; the CI's replays keep their CRCs.

**Phase 0 answer (21/12/2026): every class with a die interface, sorted.** `Object::onDie` (`Object.cpp:4413`) calls
`onDie` of every module that has a die interface and never asks `isDieApplicable` itself; each class decides. 44 classes
implement it in Zero Hour (nothing under `Core/`); paths under `GeneralsMD/Code/GameEngine/Source/GameLogic/Object/`:

| Kind for `SWALLOWED` | Classes | What their death does | Ask `isDieApplicable` |
|---|---|---|---|
| remains | `CreateCrateDie`, `CreateObjectDie`, `EjectPilotDie`, `FXListDie`, `CrushDie`, `DestroyDie`, `KeepObjectDie`, `RebuildHoleExposeDie` (`Die/`) | crates, an OCL, a pilot, an FX list, the crushed look, removal, keeping the husk, a rebuild hole | yes |
| remains | `InstantDeathBehavior`, `SlowDeathBehavior` and its `HelicopterSlowDeathBehavior`, `NeutronMissileSlowDeathBehavior`, `BattleBusSlowDeathBehavior`, `JetSlowDeathBehavior` | FX, OCLs, weapons, sinking, the fall, the wreck; the slow death's weighted roll | yes, except `JetSlowDeathBehavior` on the ground or a deck (`JetSlowDeathBehavior.cpp:147-165`: FX, OCL and removal for every death type) |
| remains | `FireWeaponWhenDeadBehavior`, `StructureCollapseUpdate`, `StructureToppleUpdate` | the death weapon, the collapse, the topple | yes (own fields) |
| remains | `GenerateMinefieldBehavior`, `MinefieldBehavior`, `RebuildHoleBehavior`, `NeutronBlastBehavior`, `BunkerBusterBehavior`, `LeafletDropBehavior` (in `EMPUpdate.cpp`) | mines laid or removed, the hole and its worker removed, a blast, a detonation in a building, a disable pulse | no |
| bookkeeping | `UpgradeDie`, `SpecialPowerCompletionDie`, `DamDie` (`Die/`) | the producer's upgrade removed, the script engine told, the flood started | yes |
| bookkeeping | `SpawnBehavior` | its slaves told (and killed with a normal death when they need a master) | yes (own fields) |
| bookkeeping | `ProductionUpdate`, `ParkingPlaceBehavior`, `FlightDeckBehavior`, `TechBuildingBehavior`, `BridgeBehavior`, `BridgeTowerBehavior`, `PropagandaTowerBehavior`, `NeutronMissileUpdate` | production refunded, parked aircraft killed, the building given back to neutral, the bridge and its towers, an aura removed, a decal cleared | no |
| containers (4.3) | `OpenContain` and its `TransportContain`, `GarrisonContain`, `HealContain`, `MobNexusContain`, `InternetHackContain`, `RailedTransportContain`, `RiderChangeContain`, `HelixContain`, `OverlordContain`, `ParachuteContain`, `TunnelContain`, `CaveContain` | riders not free to exit killed (`BURNED` or `NORMAL`), `DamagePercentToUnits` (default 0) dealt, the rest released alive; `HelixContain` and `OverlordContain` first kill their carried structure or turret; `ParachuteContain` drops its rider in free fall; tunnels and caves unregister | yes (own fields), the three extra steps before it |

`UndeadBody` (the Battle Bus's second life) is a body, not a die module: it caps a killing hit at 1 health and starts the
second life, but not for `UNRESISTABLE` damage, so the bite (3.4) kills a Battle Bus in one go.

What the table means for the two parts above:
1. Every "remains" class is held back for `SWALLOWED` by the engine part's rule 1, whether it tests today or not.
2. **The containers** are bookkeeping, with 4.3's change in `OpenContain::onDie`: for `SWALLOWED` every rider dies
   `SWALLOWED`; `HelixContain`'s and `OverlordContain`'s carried structure or turret is killed `SWALLOWED` too (else it
   leaves a wreck); `ParachuteContain` is never on the ground, so its free fall stays.
3. **Slaves and parked aircraft** a bookkeeping module kills die their own normal deaths where they are: they were not
   swallowed.

Everything else of a death stays as it is: `object.did_die` with `event.death_type() == death_type("SWALLOWED")` and
`event.killer()` (the creature), the kill scored (the victim's player loses a unit), EVA's "unit lost" for its owner
(which the map's content replaces with its own line, 4.5) and the space bar place, the team's death notice. The death type
changes what is left on the ground, not what is announced.

### 4.3 A transport's riders die with it

**(owner)** Passengers of a swallowed transport count as lost. Today a container's riders depend on its
`DamagePercentToUnits` (the Humvee: 100 %) and die with `DEATH_NORMAL` or `DEATH_BURNED`
(`OpenContain::processDamageToContainedInternal`, `OpenContain.cpp:1515-1530`), so they would leave bodies. For a
`SWALLOWED` container death `OpenContain::onDie` kills **every** rider with a `SWALLOWED` death from the same killer
(whatever its `DamagePercentToUnits`): each is a death of its own, counted lost, with its own voice and no remains.
**Done in phase 1 PR 3 (23/12/2026):** `ContainerSwallowRule` decides it and builds each rider's death (unresistable,
certain, the container's source); `OpenContain::onDie` takes the rider out of the list and kills it, as
`killAllContained` does, then empties the container; `HelixContain`'s carried structure and `OverlordContain`'s turret or
bunker die `SWALLOWED` first, so their own riders follow through their own container. Every other death type keeps the old
path. Like every rider removal today, each rider plays the container's exit sound and its own "falling" sound
(`OpenContain::onRemoving`); whether a swallow should keep them is the owner's call.

### 4.4 Kill credit and score

| Who | What the engine records |
|---|---|
| The victim's player (and each rider's) | one unit lost each (`addObjectLost`), as for any death by an enemy |
| The killer | the creature (`event.killer()`); its player counts the kill in its own score keeper, but it is not a playable side, so nobody sees it |
| Every playable side | no kill: nobody "killed" a unit the desert ate |
| `event.kill_scored()` | true: the engine's score did count it (design 9.10's rule) |

### 4.5 The owner's alert: "unit swallowed" plus its own radar mark, by content

**(owner)** The "unit swallowed" line is content, not an engine rule tied to `SWALLOWED`: the engine keeps playing its own
"unit lost" (`EVA_UnitLost`) as for any death, and offers the map a general way to replace it.

- **The engine moment.** `Object::onDie` decides to announce a loss to its owner: `EVA_BuldingLost` for a structure that
  counts for victory, `EVA_UnitLost` for an infantry or vehicle that is announced (`isAnnouncedAsLostUnit`), not when
  the death is self-inflicted (`Object.cpp:4476-4483`). Today that test is wrapped in `isLocallyViewed()`, so only the
  owner's client even gets there. The new event **`object.will_announce_loss()`** is raised at that decision, **before
  and outside** the `isLocallyViewed()` test: on every client, for every such death, whoever watches. Its responses:
  `event.object()` (who dies), `event.player()` (its owner, the player the line is for), `event.death_type()`,
  `event.killer()`. Its default is the engine's line; a trigger may prevent it with `event.prevent_default()` (5.6).
  After the raise the engine plays its line only if the default was not prevented **and** the client is the owner's
  (the existing `isLocallyViewed()` test, unchanged). The space bar place (`RADAR_EVENT_FAKE`) stays either way.
- **Why not also a "will play death sound" event.** In Zero Hour there is no single engine moment for a death sound: the
  voice is a sound nugget inside the FX list of whichever die module runs (the Ranger's `FX_RangerDie` in its slow death,
  4.1), and the base-game `SoundDie` code is not compiled for Zero Hour. An event there would fire for some deaths and
  not others, so none is added. The infantry's own voice on a swallow is its `SWALLOWED` die module's FX list (4.2): a
  death that leaves no remains still sounds like the unit.
- **The map's line**: a new action **`sound.play_for(player, audio_event)`** plays an `AudioEvent` of the map's INI
  for one player: its player index is set to that player, and an event of `Type = ui voice player` is heard only on the
  client whose local player it is (the audio system's own test, `ST_PLAYER`, `GameAudio.cpp:1001`). Its file is carried by
  the map (8). The map's trigger: on `object.will_announce_loss`, if the death type is `SWALLOWED`, play "unit swallowed"
  for `event.player()` and prevent the default (6.6). One line for every faction at first; a line per faction later
  needs a "faction of a player" call, not planned now.
- **Determinism when one player hears it and another does not.** The event is raised on every client in the same logic
  frame, at the same point of `onDie`, for the same deaths, because the test for "is this my unit" comes after it. The
  triggers that run are the same on every client, read only logic state (the language has no local-player function,
  design 9.4) and so take the same branches, make the same logic writes and reach the same `prevent_default` answer. The
  only things that differ between clients are what the engine does with that answer afterwards (play "unit lost" here,
  nothing there) and what the audio and radar systems do with `sound.play_for` and `radar.create_event_for` (heard or
  shown here, ignored there); no logic reads either (`Radar::crc` is empty, audio is client only). The logic CRC never
  sees the difference, and a replay plays the same triggers whoever's view it is played from.
- **A radar mark of its own kind** **(owner)**, only on its owner's radar:
  - the action `radar.create_event_for(player, object, radar_event_type)`: `Radar::createEvent` at the object's
    position on the client whose local player is that player (the existing `radar.create_event`, design 13.2, marks
    every player's radar);
  - **radar event kinds defined in INI, by content.** Today the kinds are an engine list with a fixed colour table
    (`RadarEventType`, `Radar.h:61`; `radarColorLookupTable`, `Radar.cpp:870-884`) and one shared sound (`"RadarEvent"`,
    `W3DRadar.cpp:587`). A new INI block, for example `RadarEvent CreatureSwallowed` with `Color1`, `Color2`,
    `SecondsToLive` and `Sound`, defines a kind in the game's or the map's INI. The engine's own kinds stay as they are;
    an INI kind gets an index after them, and the radar keeps it by name in its save (`Radar::xfer` writes events by their
    enumerator today; its version goes up and INI kinds are written by name). Client display, outside the logic CRC.
  - `radar_event_type("CreatureSwallowed")` finds an engine kind or an INI kind by name (a constant, checked at load as
    today). **The fallback**: `radar_event_type("CreatureSwallowed", "INFORMATION")` with a second name, one of the
    engine's kinds, used when the map defines no such kind; so the creature's triggers can be copied to a map that does
    not carry the kind and still mark the radar. The one-name form stays strict (an unknown name is a checker error).

**Phase 0 answer (21/12/2026), the sound for one player: yes, with two conditions.** `AudioManager::addAudioEvent` drops
an event that is not for the local client (`GameAudio.cpp:430-434`), and `AudioManager::shouldPlayLocally`
(`GameAudio.cpp:953-1015`) decides by the event's `Type`: with `player` it plays only where the event's player is the
local player (`:1001-1003`). A map's `AudioEvent` with `Type = ui voice player` is parsed like the game's (3.6's run
loaded one). The conditions, both for `sound.play_for`:
- it must set the event's player index: a `ui` + `player` event with no player plays on **every** client (`:979-984`,
  EA's rule for UI sounds started outside the logic);
- the `Type` must name `player` and not `everyone` (`everyone` wins, `:973-975`). Planned: `audio_event(name)` used in
  `sound.play_for` is checked when the map's triggers are linked; an event without `player` in its `Type` is a link error
  ("this sound would be heard by every player").
A defeated player who watches that player also hears it (`:955-959`, the observer's look-at player), as EVA's lines.
Only uninterruptible script speech bypasses the test (`ScriptActions.cpp:2660`), not used here. In END builds audio is
outside the logic CRC (`RETAIL_COMPATIBLE_CRC` 0, `:425-431`). Read in the code: headless runs are `-noaudio`, and a unit
test of `shouldPlayLocally` needs `ThePlayerList` and `TheControlBar` injected first (it gets its `TEST_CASE` then).

**Phase 0 answer (21/12/2026), a radar event kind in a map's INI: not possible today.** There is no `RadarEvent` block in
the engine's block table (`INI.cpp:94-158`). Tried: a map whose INI has `RadarEvent CreatureSwallowed` fails to load
("exception caught at line 1: 'RadarEvent'"); the editor's converter wrote the map without a word. What is missing, all of
it the planned feature above, now with what the code already offers:
- the block and its store (`Color1`, `Color2`, `SecondsToLive`, `Sound`), kinds numbered after `RADAR_EVENT_NUM_EVENTS`,
  a map's kinds removed at the end of the game (the map layer of 3.6's answer);
- `Radar::createEvent` taking an INI kind's colours: today the colours come from the fixed table
  (`Radar.cpp:870-884`, an unknown kind falls back to white with a `DEBUG_CRASH`, `:914-923`), but every event already
  stores its own two colours (`internalCreateEvent`, `:995-996`) and the drawing reads those, so only the lookup changes;
- a sound per kind in `W3DRadar::drawEvents` (today one `"RadarEvent"` for every kind but the beacon,
  `W3DRadar.cpp:585-590`);
- the save: `Radar::xfer` already writes each event's colours, position and "sound played" (`Radar.cpp:1419-1428`) and
  the kind as its number; the number of an INI kind is the same in a load of the same map (the same INI in the same
  order), and a number past the known kinds is drawn as a generic event with its saved colours. So the plan's "kinds by
  name in the save, a new radar xfer version" is not needed;
- the editor: its INI reader knows the engine's block names (`Editor/core/src/ini_text.cpp:45-108`); a block name not in
  that list becomes a checker warning when the map is saved, so a map that the game cannot load is caught in the editor.

## 5. The trigger language: what it needs

The design's version 1 has no loops, no waits, variables of integer, boolean and player only, no arrays (design 1, 6.4).
Looking at every object in the desert and around the creature, choosing the nearest, pausing to "think", and
remembering a point need the following general parts.

### 5.1 Object and position variables

- `variable object Creature = no_object()`. A value is an `ObjectID` (as `event.object()` already is, design 9.6); an
  object that died or left resolves to "no object" and every function treats it so. IDs are not reused within a game
  (`GameLogic` counts them up; to confirm in the spike). Equality on objects already type-checks
  (`check_pass.cpp:741-747`).

  **Phase 0 answer (21/12/2026): confirmed, never reused within a game.** Every object gets its ID once, in its
  constructor (`Object.cpp:260`, `GameLogic::allocateObjectID`, `GameLogic.cpp:4206-4211`): a counter that starts at 1
  for a new game (`GameLogic.cpp:500`, `:1286`) and only counts up; the "find an unused value" of EA's `@todo` was never
  written. Only a save game's load sets an ID (`Object::xfer`, `Object.cpp:3812`), and the counter is saved early in the
  map block (`GameStateMap.cpp:387-393`) and after the load is never set below the saved counter
  (`GameLogic::loadPostProcess`, END's fix of 04/12/2026, `GameLogic.cpp:5574-5581`), so an ID handed out before a save is
  not handed out again after the load. `ObjectID` is a 32-bit signed enum (`GameType.h:36`): a wrap would need 2
  billion objects in one game. No problem; read in the code.
- A new value type **`position`**: a point on the map in whole world units, x and y each a signed 16-bit number packed in
  the VM's one cell (the playable area of the largest maps fits; a border point too). The language does no arithmetic on
  it; `==` compares. Made by `waypoint("Name")` (constant), `object.position(object)` and `event.position()` (6.2).
  `variable position LastInside = waypoint("Creature home")`.
- Saved as their cell (an ID, a packed point) in `variable` records with the type's text name (design 9.13).

  **Built (PR 14, 27/12/2026): object variables.** Trigger text format 2 allows `variable object`; the parser reads
  formats 1 and 2 and keeps the version a text was written in (both print back byte for byte), format 1 still refuses
  object variables, and the map file's trigger rows (which carry no version) are format 2. `no_object()` is a library
  builtin, the constant 0 (`INVALID_ID`). `object_named(name)` is called each time it runs and never linked
  (`FunctionEntry::evaluatedAtRunTime`): the map's objects do not exist when the set links. So it is no constant and
  cannot be an initial value; a map sets the variable in `map.init`. Its name is checked against the map's placed
  objects (`NameKind::objectName`, `MapNames::hasObjectName`). The `variable` record already saved the type by name,
  so the save format did not change. The editor's object presets (`no_object()` and each named placed object) came
  forward from PR 35; the clients needed no change (`object` was already in their variable types).

  **Built (PR 15, 27/12/2026): positions.** `position` is a value type (appended to `ValueType`, its text name
  `position`), allowed in variables from trigger text format 2. A cell holds x in its high 16 bits and y in its low
  16 bits (`etg::Position`, `position.h`); a real point has each coordinate in -32767 .. 32767 (the engine clamps
  into it), and `no_position()` is a library constant outside them (x = y = -32768, comparable with `==`).
  `object.position` gives `no_position()` for no object, so a wave sent by mistake goes nowhere instead of to the map's
  corner (0, 0); `distance` gives -1 when either side is `no_position()`. `waypoint(name)` is linked at the load (not
  `evaluatedAtRunTime`): `TerrainLogic::loadMap` reads the waypoints before the triggers are checked and linked
  (`GameLogic.cpp`, loadMap then `EndTriggers::compile` then `link`), so it may be an initial value; its name is
  checked against the map's waypoints (`NameKind::waypointName`, `MapNames::hasWaypointName`). `distance` is a
  library builtin (an exact integer square root in `Arithmetic`), never the engine's. `virtualMachineVersion` stays 5
  (phase 1, not released). The editor's position presets (`no_position()` and each waypoint) came forward from PR 35,
  and `position` joined the three clients' variable types (from PR 34). `scripts/qa/maps/test_map_extents.py` checks
  that Bay of Pigs (-300 .. 6300), Straight to Hormuz and Pripyat V3 fit the positions.

### 5.2 Keyed variables: dropped

The first revision had `variable integer EnteredDesertAt[object] = 0` to measure how long a unit lingered. **(owner,
21/12)** Nothing has to linger, so nothing per object is remembered, and the keyed variable is not built now (the
reserved syntax stays for a later map).

### 5.3 Loops over objects: `for each object in <area>` and `for each object near <object> within <distance>`

WC3's "Pick every unit in region / in range and do actions". The design kept room for it (6.4: a body of actions like
`IfThenElse`, jumps the VM has, a hidden per-run register):
- `for each object in area("Desert") { ... }`: objects whose position is inside the area by the rule of `area.contains`
  (`PolygonTrigger::pointInTrigger` on the position cut to integers);
- `for each object near Creature within <integer> { ... }`: objects whose 2D distance from the object's position is at
  most the given world units (the partition manager's range search from the centre, the same as weapons use);
- both: not effectively dead, not DESTROYED, the centre object itself excluded, in **object ID order**; the list is taken
  when the loop starts; an object made during the loop is not visited, one destroyed during it is skipped at its turn;
- `loop.object()` is the current turn's object; the checker allows it only inside a body;
- first version: no loop inside a loop, no `wait` inside a body (checker errors, "not in format version N"), so a loop is
  never saved;
- every turn counts against the instruction budget (design 9.5);
- the VM asks the engine for the list through new `EngineFunctions` methods (`objectsInArea`, `objectsNear`).

### 5.4 Game time: `time.seconds()`

The game time in whole seconds (the logic frame / `LOGICFRAMES_PER_SECOND`, truncated), computed by the library from
the frame it already counts for `time.every`.

### 5.5 `wait(seconds)` and decimal numbers (phase 1)

**(owner)** `wait` takes seconds, Warcraft III style: `wait(1.5)`. It is needed in phase 1 now: the creature's pause "as
if thinking" after a target is gone (6.6). The design kept the room (6.4).

- **Fractions**: the design planned a `fixed` type "when a map needs fractions" (9.2: Q16.16 in an `int32`, multiply in
  `int64`, the same trap and wrap rules; `*` and `/` round to the nearest, ties to even, see below). This map needs it. Decimal literals (`1.5`, `0.25`) are
  of type `fixed`; `+ - * /` and comparisons on two `fixed` values by 9.2's table; an integer literal written where a
  `fixed` is expected is read as one (`wait(2)`); an integer expression is converted only explicitly (`fixed(n)`).
  `variable fixed Pause = 1.0` works. A literal that does not fit Q16.16 exactly enough (more than 4 decimals, out of
  range) is a compile error. No floats anywhere: the parser reads the literal's digits into Q16.16 itself.
- `wait(s)` is an action statement (`wait` is already a reserved word, design 6.5); `s` is a `fixed` expression evaluated
  at the wait; frames = `s * 30` rounded up, at least 1, computed exactly from the Q16.16 value in `int64`; `s <= 0` is
  the runtime error `out_of_range`.
- The run is suspended at a statement boundary, where no register holds anything (a statement starts at register 0,
  design 9.9): a suspended run is the trigger, the place after the wait (instruction and line path), the frame to resume
  at and the run's event responses. Nothing else.
- Resumed in the END trigger pass (design 9.1) of its frame, after map.init and the periodic triggers, in suspension
  order; a run suspended inside an engine event resumes in the pass. A response whose object is gone answers "no object".
- A run started by `trigger.run` (6.3) that waits is suspended on its own; the run that started it goes on with its next
  line (as WC3's "Run trigger" returns at a wait).
- Several suspended runs per trigger are allowed; `trigger.enable` stops new runs, not suspended ones; a fixed technical
  limit per map (a value for the implementation, not a balance number), beyond it the runtime error `too_many_waits`.

  **Built (PR 16, 28/12/2026): decimal numbers.** `fixed` is a value type (appended to `ValueType`, its text name
  `fixed`), allowed in variables from trigger text format 2, and so are decimal literals (in a format 1 text a decimal is
  the checker's `futureSyntax`). A literal is digits, `.`, digits; `FixedDecimal` reads it into Q16.16 with integers
  only, the fraction rounded to the nearest 1/65536 (with at most 4 decimals no literal lies halfway, and two literals
  never share a value); more than 4 decimals is the parse error `tooManyDecimals`, a value outside -32768.0 ..
  32767.9999 `fixedTooLarge`. The printer writes the shortest decimal that reads back to the value, with at least one
  decimal (`1.50` prints `1.5`, `2.0` stays `2.0`). `+` and `-` add the cells; `*` and `/` round the exact product
  and quotient to the nearest cell, a result exactly halfway to the even one, like C's `double` arithmetic (owner,
  28/12/2026), with `int64` integers only (`0.0001 * 0.5`, 3.5 steps, is 4 steps; -1 step `* 0.5` is 0; `2.0 / 3.0` is
  43691 steps); a result outside the cell (after the rounding) is `overflow`, a zero divisor
  `division_by_zero`, at run time and for constants in the checker ("fixed overflow in ..."). They run as
  `ApplyFixedOperator`, appended to the instruction set (the bytes of every existing program are unchanged);
  comparisons and unary `-` (which traps on -32768.0 like the integer one on INT32_MIN) are the integer instructions
  on the cells. `%` and the wrapping operators `&+ &- &*` stay integer only: 5.5 lists `+ - * /`. An integer literal
  is read as fixed where a fixed number is expected: a fixed variable's value, a fixed parameter, and next to a
  fixed operand (`F * 2`, `F > 1`); it must be a whole number of -32768 .. 32767. `fixed(n)` is a library builtin
  whose parameter range is -32768 .. 32767 (a constant outside it is a compile error, a value at run time
  `out_of_range`); it folds for an initial value (`variable fixed F = fixed(3)`). The compiler needs the operands'
  types, so the editor core's `ExpressionTyper` moved into the library. A fixed variable is saved as a `variable`
  record with the type name `fixed` and its cell, so a save gives it back bit for bit. `virtualMachineVersion` stays 5
  (phase 1, not released). `fixed` joined the three clients' variable types (from PR 34).

  **Built (PR 22, 28/12/2026): wait.** `wait` is an action of the function table (`Builtin::waitSeconds`, category
  Time, phrase "Wait {0} seconds", its parameter `seconds` of type `fixed`), so the text is `wait(1.5)` as 5.5's
  grammar writes it; in a format 1 text it is the checker's `futureSyntax` ("waits are not in format version 1"). The
  compiler puts the seconds into the line's register 0 and emits `Suspend`, appended to the instruction set; the next
  line starts right after it. `Arithmetic::waitFrames` is `ceil(cell * 30 / 65536)` in `int64` (1.5 s is 45 frames,
  0.05 s two, 32767.9999 s 983040). A run that waits is a `SuspendedRun` in `Process::suspendedRuns` (trigger index,
  the instruction after the wait, the resume frame, the event's responses), appended in suspension order; `runPass`
  resumes every run whose frame has come (`resumeFrame <= frame`, so a pass the script engine skips loses none) after
  map.init and the periodic triggers, in that order, each with its own instruction budget, and a resumed run that
  fails marks its trigger failed like any run. An object of the responses (`event.object()`, `event.killer()`,
  `event.attacker()`) that is gone by then answers no object: `EngineFunctions::hasObject` (the engine:
  `findObjectByID`). A run of an engine event raised inside another run waits on its own and the other run goes on;
  `trigger.run` (PR 20, not built yet) gets the same. `trigger.enable` stops only new runs. The limit is
  `maximumSuspendedRuns` = 4096 waiting runs per game; a wait beyond it is `too_many_waits`. The save keeps each run
  as a `suspended_run` record (trigger, line_path of its wait, resume_frame and the six responses by name) and maps it
  back by trigger name and line path (a line that is no wait refuses the save with the "does not fit" sentence). The
  logic CRC adds the runs (trigger, place, frame, responses) only when there are any. A `-headless` game prints
  `TEST_MAP trigger_resumed` for each run its pass resumes and `TEST_MAP suspended_run` for those still waiting at
  the end (`scripts/qa/maps/run-end-trigger-wait-test-macos.sh`). `virtualMachineVersion` stays 5. The checker rule
  "no prevent after a wait" (5.6) comes with `event.prevent_default()`.

### 5.6 Will-events that can prevent the engine's default

`object.will_announce_loss` is the first event whose triggers may change what the engine does next. The general rule, for
it and for every later will-event of that kind:

- **An event entry is marked preventable** in the function table (a `Responses` flag, like the responses it gives),
  and its "?" help says what its default is ("the engine plays its unit lost line").
- **`event.prevent_default()`** is an action that marks the event being handled as prevented;
  **`event.is_default_prevented()`** is a call that reads it. Both are allowed only in a trigger whose every event is
  preventable (the checker, as for event responses, design 5.4).
- **Several listeners, written out** **(owner)**:
  1. every enabled trigger that listens to the event runs, in trigger-list order (the run order, design 9.11), each with
     its conditions and all of its actions;
  2. the event counts as prevented if any one of them prevented it;
  3. a prevention cannot be undone: there is no "allow" action, and a later listener can only read it
     (`event.is_default_prevented()`).
  So two triggers on one event that both play a sound play two sounds, and the engine's default is skipped once.
- **How the answer is combined**: every trigger listening to the event runs, in run order (design 9.11); the default is
  prevented if any of them prevented it; nobody can undo it, and a later trigger can read it. The engine reads the answer
  when `VirtualMachine::raiseEvent` returns (it returns the event's outcome), then does or skips its default.
- **Why a one-way mark and not a return value.** A trigger is a list of actions, not a function: several triggers listen
  to one event, each may stop early (a failed condition, a runtime error), and a value "returned" by each would need a
  rule to combine them. "Any trigger prevents" is that rule, the one web pages use (`preventDefault`), and it reads as
  an action like every other line of the editor. A trigger that fails with a runtime error before the line has not
  prevented anything: the engine's default happens.
- **The editor warns** when two or more enabled triggers listen to the same preventable event (for example
  `object.will_announce_loss`): a checker **warning**, not an error. Text: "N triggers listen to object.will_announce_loss:
  they all run in trigger-list order, the engine's default is skipped if any of them prevents it, and all their own
  actions run, so two sounds can play." It is shown with the other checker messages of the Triggers tab (both clients) and
  in the agent server's answer, on each trigger's event line, and lists the triggers involved as links that select them.
  It does not block saving or Play. The library: the checker's result gets warnings next to its errors (a severity on
  the diagnostic, one kind `sharedPreventableEvent` with the indices of every trigger involved); the editor core stores
  them with their severity, and only errors refuse Play (design 12.3). A disabled trigger and a commented-out event line
  do not count.
- **No prevent after a wait.** A run resumed after a `wait` is no longer inside its event; the checker refuses
  `event.prevent_default()` that comes after a `wait` in the trigger's actions (in text order).
- **Nesting**: an event raised inside a run has its own mark. The mark lives only during the raise: it is not saved and
  not in the logic CRC (its effect, when it has one on logic in a later event, is).

## 6. The new functions

In the design's text syntax. "Phase" is when it is needed (11). Every entry is appended at the end of the function table
(the `FunctionId` is the index, design 11.1); every engine term gets its "?" help (design 12.6).

### 6.1 Events

| Signature | Responses | Raised in (engine data read) | Phase |
|---|---|---|---|
| `object.did_enter_area(area)` | `event.object()`, `event.area()` | `Object::setTriggerAreaFlagsForChangeInPosition` (`Object.cpp:2432`), when it sets an area's `entered` flag in the object's `m_triggerInfo` (the engine's own per-object area tracking, which EA's "team entered area" conditions read) | 1 |
| `object.did_exit_area(area)` | `event.object()`, `event.area()` | the same function, when it sets `exited` | 1 |
| `object.did_fire_weapon(area)` | `event.object()` (shooter), `event.target()` (victim, or no object for a shot at the ground) | `Object::fireCurrentWeapon` (`Object.cpp:1408`, `:1433`), after `Weapon::fireWeapon`, when the shooter's position is inside the area | 1 |
| `object.will_announce_loss()` | `event.object()`, `event.player()` (the owner), `event.death_type()`, `event.killer()`; preventable (5.6) | `Object::onDie`, where it chooses EVA's "building lost" or "unit lost" for the owner, before the `isLocallyViewed()` test, so on every client (4.5) | 1 |
| `weapon.did_impact(area)` | `event.position()`, `event.attacker()`, `event.attacking_player()` | `WeaponTemplate::dealDamageInternal` (`Weapon.cpp:1311`), where a shot or a projectile's detonation lands (the branch at `Weapon.cpp:1339`), before the victims are looked up and whatever the damage: instant shots, projectiles, bombs, the weapons of special powers, a weapon with `PrimaryDamage = 0`, a landing with no victim; when that position is inside the area; the attacker and its player as `object.did_take_damage` gives them (design 13.4). Launching a projectile does not raise it, its detonation does | 1 |
| `particle_cannon.did_pulse(area)` | the same three | `ParticleUplinkCannonUpdate`, once per damage pulse of the beam (`ParticleUplinkCannonUpdate.cpp:731` deals it with `attemptDamage`, no weapon), at the pulse's position; the attacker is the uplink building | 1 |
| `nuclear_missile.did_blast(area)` | the same three | `NeutronMissileSlowDeathBehavior`, once per blast ring it sets off (`NeutronMissileSlowDeathUpdate.cpp:438`): China's and SupW's nuclear missiles, the campaign's nuke truck and Baikonur rocket; the attacker is the missile | 1 |
| `neutron_blast.did_blast(area)` | the same three | `NeutronBlastBehavior`, when it goes off (`NeutonBlastBehavior.cpp:119`, `:135`): the Nuke Cannon's neutron shells; the attacker is the shell | 1 |
| `emp.did_pulse(area)` | the same three | `EMPUpdate`, once when its pulse goes off (`EMPUpdate.cpp:282`, not once per object it disables): EMP Pulse; no damage | 1 |
| `leaflets.did_drop(area)` | the same three | `LeafletDropBehavior`, once when its leaflets go off (`EMPUpdate.cpp:530`): Leaflet Drop; no damage | 1 |

Rules for all of them:
- The parameter is a constant (like `time.every`'s seconds); the engine raises the event only for that area, and only
  when a trigger of the map listens to it, as for `object.did_take_damage`. `object.did_fire_weapon` and
  `weapon.did_impact` are frequent, so the area test runs in the engine before the virtual machine.
- **One engine moment, one event; one trigger may list several.** The impacts have six different engine paths, so they
  are six events, each named for its own moment (`did`: raised after the engine did it), not one event that pretends
  they are one. A trigger that reacts to all of them lists them all in its `events` block: the language allows several
  events per trigger (`events = "events" "{" { call | comment } "}"`, design 6.2), the trigger runs when any of them is
  raised, and the accessors it may use are those every listed event gives (`CheckPass::responsesOfEvents`,
  `check_pass.cpp:262-276`). So the six impact events give the same three (`event.position()`, `event.attacker()`,
  `event.attacking_player()`; the attacker is the object that caused it, "no object" if it is gone). Later, when the
  language gets functions of its own, a map may instead write one function and call it from separate triggers (a
  future option, not phase 1).
- The engine tracks at most 5 areas an object is inside at once (`MAX_TRIGGER_AREA_INFOS`, `Object.h:1008`); projectiles
  and inert objects enter no area (`Object.cpp:2434-2438`). The "?" help says both.
- An effect that is not a weapon and not one of the five other paths (a pure FX, burn or poison ticks) raises none of
  them. The "?" help of `weapon.did_impact` says which special powers land through it and points to the other five.

  **Phase 0 answer (21/12/2026): most do; the particle cannon and the nukes' main blasts do not.** Traced from every
  `SpecialPower` of Zero Hour's `SpecialPower.ini` (the patch changes none) to the module that deals the damage:
  - **Through weapons** (reach `WeaponTemplate::dealDamageInternal`): Daisy Cutter, MOAB, both carpet bombs (USA, China,
    Nuke), A-10 strike, Spectre gunship (gun and howitzer, `SpectreGunshipUpdate.cpp:602`), napalm strike, artillery
    barrage, Scud Storm, Anthrax bomb, the GLA nuke of the campaign, SupW's cruise missile, cluster mines (when a mine
    goes off, `MinefieldBehavior.cpp:276`), the campaign's battleship bombardment, and the fields they leave (fire,
    radiation, poison: `FireWeaponUpdate`). Bombs and shells land through `FireWeaponWhenDeadBehavior`, a slow death's
    weapons, `MissileAIUpdate` and `DumbProjectileBehavior` detonations.
  - **Not through weapons**: the particle cannon's beam (`ParticleUplinkCannonUpdate.cpp:731` calls `attemptDamage` for
    each victim of a pulse; only its trail remnant is a `FireWeaponUpdate`); the blast rings of China's nuclear missile,
    SupW's nuclear missile and the dirty nuke truck (`NeutronMissileSlowDeathUpdate.cpp:438`, and
    `NeutonBlastBehavior.cpp:119`, `:135`); EMP Pulse (it disables by `setDisabledUntil`, `EMPUpdate.cpp:282`, and kills flying aircraft with
    `Object::kill`, `:262`). Also not: burn and poison ticks after a hit (`FlammableUpdate.cpp:240`,
    `PoisonedBehavior.cpp:125`), which only follow a weapon hit that has raised the event already.
  - **No damage at all** (nothing lands): paradrops, Rebel Ambush, Sneak Attack, Leaflet Drop (it disables,
    `EMPUpdate.cpp:530`), Frenzy, GPS Scrambler, Cash Hack, Spy Satellite, Spy Drone, radar scan, CIA Intelligence,
    Emergency Repair, crate drop, Cash Bounty, battle plans.

  So a weapon-only event misses the particle cannon and the nuclear missiles, two of the most visible strikes. **The
  general fix, planned**: an event for each engine path, raised where that path lands, once per landing (not once per
  victim): `weapon.did_impact`, `particle_cannon.did_pulse`, `nuclear_missile.did_blast`, `neutron_blast.did_blast`,
  `emp.did_pulse` and `leaflets.did_drop` (the table above). Burn and poison ticks, mines draining themselves, falls and
  script kills raise none. The earlier idea of one `damage.did_land` raised from all of them is dropped **(owner)**: an
  event is one moment of the engine.

  **EMP Pulse and Leaflet Drop draw it (owner, 21/12/2026)**: the pulse travels on the ground and the leaflets fall to
  the ground, so each draws the creature once, like any other impact on the sand, though neither deals damage; hence
  `emp.did_pulse` and `leaflets.did_drop`. In the same way `weapon.did_impact` never looks at the damage: a weapon with
  `PrimaryDamage = 0`, one that only disables or marks, and a landing with no victim raise it all the same.
  Tests: a headless map test per event: a weapon with zero damage landing on empty sand, the particle cannon (once per
  pulse), a nuclear missile (once per ring), a neutron shell, EMP Pulse and Leaflet Drop on the sand, each raising its
  event the expected number of times; and the trigger below, listing all six, running once per raise.
- **Not raised during the map load**: the map's objects are created after `link()` (`GameLogic.cpp:1645` vs `:1854`) and
  placing them sets their area flags; the area events are raised only once the first pass (map.init) has run, and a map
  initializes what is already in its desert with a loop at map.init (6.6). Not raised while a save game loads (as every
  object event, design 9.10).
- Nesting: actions inside these triggers may raise other events; the limit of 8 runs and `event_depth` apply (design 9.1).

### 6.2 Calls (values)

| Signature | Returns | Engine data | Phase |
|---|---|---|---|
| `event.area()` | area | the area of the event (response) | 1 |
| `event.target()` | object | the victim of the shot (response) | 1 |
| `event.position()` | position | where the damage landed (response) | 1 |
| `event.player()` | player | the player the loss is announced to (response) | 1 |
| `event.is_default_prevented()` | boolean | whether a trigger has prevented the event's default (5.6) | 1 |
| `radar_event_type(name, fallback)` | radar_event_type | constant: an engine or INI radar event kind; the second name, an engine kind, when the map defines no kind of the first (4.5) | 1 |
| `loop.object()` | object | the current turn of a loop (5.3) | 1 |
| `distance(position, position)` | integer | the 2D distance in whole world units, computed by the library as the exact integer square root of `dx * dx + dy * dy` in `int64`: no floats, the same on every platform | 1 |
| `no_object()` | object | constant: the ID that names no object | 1 |
| `object_named(name)` | object | the map object with that name (WorldBuilder's object name, the map object's `objectName`; at run time through the engine's named objects, `ScriptEngine::getUnitNamed`, because objects do not exist yet at link); no object when there is none or it is gone. `name` is a constant checked against the map's named objects (a new `NameKind`) | 1 |
| `object.is_alive(object)` | boolean | resolves, not effectively dead, not DESTROYED | 1 |
| `object.is_moving(object)` | boolean | `AIUpdateInterface::isMoving()` (`AIUpdate.h:485`); false without an AI | 1 |
| `object.is_airborne(object)` | boolean | `Object::isAirborneTarget()` (`Object.h:222`): what anti-air weapons test; false for a landed helicopter | 1 |
| `object.position(object)` | position | the object's position cut to whole world units (the rule of `area.contains`) | 1 |
| `waypoint(name)` | position | constant: a waypoint of the map, linked once per load by walking `TerrainLogic`'s waypoints by name (no name key made, design 9.9) | 1 |
| `damage_type(name)` | damage_type (new type) | constant: a `DamageType` name (`CRUSH`, ...), a library copy of the engine's names checked at load like `kind_of` (design 9.10) | 1 |
| `time.seconds()` | integer | the logic frame / 30 (the library, 5.4) | 1 |
| `fixed(integer)` | fixed | the integer as a `fixed` (5.5); `out_of_range` when it does not fit | 1 |
| `audio_event(name)` | audio_event (new type) | constant: an `AudioEvent` of the game's or the map's INI, linked once per load without making a name key | 1 |
| `model_condition(name)` | model_condition (new type) | constant: a `ModelConditionFlags` name (`USER_1`, ...), checked like `kind_of` | 2 |
| `random(low, high)` | integer | `GameLogicRandomValue(low, high)` (the logic generator only, design 9.3); `low > high` is `out_of_range` | 2 |

### 6.3 Actions

| Signature | Engine data written | Phase |
|---|---|---|
| `object.attack(object, target)` | the object's AI: `leaveGroup`, `chooseLocomotorSet(LOCOMOTORSET_NORMAL)`, `aiForceAttackObject(target, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT)`, as `NAMED_ATTACK_NAMED` (`ScriptActions.cpp:1011-1031`). Nothing when either does not resolve, is dead, or the object has no AI | 1 |
| `event.prevent_default()` | the event's outcome: the engine skips its default when the raise returns (5.6) | 1 |
| `sound.play_for(player, audio_event)` | nothing of the logic: the audio event with that player's index, heard where the event's `Type` allows (`player`: that player only); client output (4.5) | 1 |
| `object.stop(object)` | the object's AI goes idle (`aiIdle(CMD_FROM_SCRIPT)`), as `NAMED_STOP` (`Scripts.h:405`) | 1 |
| `object.move_to(object, position)` | the object's AI: a move to the point, as `MOVE_NAMED_UNIT_TO` does for a waypoint (`ScriptActions::doNamedMoveToWaypoint`, `:408`) | 1 |
| `object.damage(object, amount, damage_type, source)` | `Object::attemptDamage` with that amount and damage type, `DEATH_NORMAL`, the source as the damage's source (so a death by it is the source's kill); `amount` 1 .. a range in the table; nothing for an object that does not resolve or is dead | 1 |
| `sound.play_at(object, audio_event)` | nothing of the logic: `TheAudio->addAudioEvent` of a copy of the event at the object's position, as the engine plays a death sound; client output. Not needed by the creature any more (its crunch is a die module, 4.2); kept only if a map asks for it | later |
| `trigger.run(trigger)` | the process: runs the trigger's conditions and, if they hold, its actions now, nested in this run (the 8-run limit and `event_depth` of design 9.1 bound any cycle, as design 5.4 foresaw); the started run has no event responses, so the checker allows `event.*` only in triggers with events, and a trigger with no events runs only this way | 1 |
| `radar.create_event_for(player, object, radar_event_type)` | `Radar::createEvent` at the object's position on the client whose local player is that player only; client display (4.5) | 1 |
| `object.set_model_condition(object, model_condition, on)` | the drawable's model condition flags, as END's `NAMED_SET_MODEL_CONDITION` (`ScriptActions.cpp:3894-3935`); look only, outside the logic CRC | 2 |

### 6.4 Statements and declarations

| Form | Meaning | Phase |
|---|---|---|
| `variable object X = no_object()`, `variable position P = waypoint("...")`, `variable fixed F = 1.0` | object, position and fixed variables (5.1, 5.5) | 1 |
| `1.5` | a decimal literal of type `fixed` (5.5) | 1 |
| `for each object in <area> { }`, `for each object near <object> within <integer> { }` | the loops (5.3) | 1 |
| `wait(<seconds>)` | suspend the run (5.5) | 1 |

Grammar additions to the design's 6.2:

```
variable   = "variable" type NAME "=" expr
primary    = INT | FIXED | "true" | "false" | STRING | varref | call | "(" expr ")"   -- FIXED: 1.5
action     = call | "set" varref "=" expr | if | foreach | wait
foreach    = "for" "each" "object" ( "in" expr | "near" expr "within" expr ) "{" { action | comment } "}"
wait       = "wait" "(" expr ")"
```

`near` and `within` become reserved words. The editor's line paths gain `actions/<n>/body/<m>` (like `then` / `else`,
design 12.5).

### 6.5 Library, VM and engine changes behind them

- New instructions (one header each, design 9.9): iterate a loop's objects (start, next, end, the hidden list in the run),
  load the turn's object, suspend, start a nested run (`trigger.run`), the `fixed` operations.
- `EngineFunctions` gains `objectsInArea` and `objectsNear`; `ValueType` gains `position`, `fixed`, `damageType`, `audioEvent`, `modelCondition`;
  `Responses` gains `area`, `target`, `position`; `RuntimeErrorKind` gains `too_many_waits`.
- `virtualMachineVersion` 5 for phase 1 (phase 2 only adds table entries; the program's hash changes either way; saves
  are restored by name, design 9.12).
- Engine, not trigger functions: the `SWALLOWED` death type, die modules obeying their `DeathTypes` (4.2, 4.3),
  map-carried art (8).

### 6.6 Choosing a target, and the creature's triggers

**(owner, 21/12)** The target rules, written out:

1. **Candidates**: every object inside the desert area that is of a playable side, of KindOf `INFANTRY` or `VEHICLE`,
   alive and not an airborne target (a landed helicopter is a candidate, a flying one is not). Nothing has to linger. Besides
   them, at most one **noise point**: the latest shot fired from the sand or blast landed in it (6.1), "as if a unit had
   appeared there for a moment": it is a candidate once, at that moment, and is forgotten if it is not taken right
   away **(owner, confirmed)**.
2. **Which one**: the candidate **nearest to the creature** (2D, `distance`). A tie goes to the lower object ID (the
   loop's order); a noise point loses a tie to a unit. "Nearest" is my proposal, because it reads as "it goes for what
   is close" and gives players a rule they can see; alternatives to try: the one that has been on the sand longest, the
   biggest. **By playtest.**
3. **Keeping it**: the creature keeps its target while it stays a candidate (alive, in the desert, on the ground). Nobody
   entering the desert takes it off, whether the target is already within its reach or still far. A noise point is kept
   until the creature reaches it (the reach by playtest); there is nothing to eat there.
4. **Gone**: when the target is swallowed, dies otherwise, leaves the desert or takes off, or the noise point is
   reached, the creature **stops** (`object.stop`), waits about a second as if thinking (`wait(<by playtest>)`), then
   chooses again by rules 1 and 2. If the creature itself reaches the edge, it turns back to the last point inside
   (3.5) and thinks on the way.
5. **Nothing to choose**: it stays still under the sand; the next entrant, shot or blast makes it choose at once (no tick
   to wait for).

The set, with phase 1's functions. `<by playtest>` marks every number; it is not valid syntax on purpose. The once-a-second
checks (a target that takes off, a noise point reached) may also be done finer later; once a second is the first try.

```
etg 2

category "Desert creature"

variable object Creature = no_object()
variable object CreatureTarget = no_object()
variable boolean ChasingNoise = false
variable boolean HasNoise = false
variable position Noise = waypoint("Creature home")
variable boolean Thinking = false
variable position LastInside = waypoint("Creature home")
variable object Chosen = no_object()
variable integer ChosenDistance = 0

trigger "Wakes" category "Desert creature" {
  events {
    map.init()
  }
  actions {
    set Creature = object_named("Desert creature")
    trigger.run(trigger("Chooses"))
  }
}

// Rules 1, 2, 3 and 5: runs only when something happens, and does nothing while a target is kept.
trigger "Chooses" category "Desert creature" {
  events {
  }
  conditions {
    not Thinking
    not object.is_alive(CreatureTarget)
    not ChasingNoise
  }
  actions {
    set Chosen = no_object()
    for each object in area("Desert") {
      if player.is_playable_side(object.controlling_player(loop.object())) and (object.is_kind_of(loop.object(), kind_of("INFANTRY")) or object.is_kind_of(loop.object(), kind_of("VEHICLE"))) and not object.is_airborne(loop.object()) {
        if Chosen == no_object() or distance(object.position(Creature), object.position(loop.object())) < ChosenDistance {
          set Chosen = loop.object()
          set ChosenDistance = distance(object.position(Creature), object.position(loop.object()))
        }
      }
    }
    if HasNoise and (Chosen == no_object() or distance(object.position(Creature), Noise) < ChosenDistance) {
      set HasNoise = false
      set ChasingNoise = true
      object.move_to(Creature, Noise)
    } else {
      if Chosen != no_object() {
        set CreatureTarget = Chosen
        object.attack(Creature, CreatureTarget)
      }
    }
  }
}

// Rule 4.
trigger "Thinks" category "Desert creature" {
  events {
  }
  conditions {
    not Thinking
  }
  actions {
    set CreatureTarget = no_object()
    set ChasingNoise = false
    object.stop(Creature)
    set Thinking = true
    wait(<by playtest, about 1>)
    set Thinking = false
    trigger.run(trigger("Chooses"))
  }
}

trigger "Something enters" category "Desert creature" {
  events {
    object.did_enter_area(area("Desert"))
  }
  actions {
    trigger.run(trigger("Chooses"))
  }
}

trigger "Hears a shot" category "Desert creature" {
  events {
    object.did_fire_weapon(area("Desert"))
  }
  conditions {
    event.object() != Creature
  }
  actions {
    set Noise = object.position(event.object())
    set HasNoise = true
    trigger.run(trigger("Chooses"))
    // Not taken right away: forgotten.
    set HasNoise = false
  }
}

trigger "Feels a blast" category "Desert creature" {
  // A bomb, a fire strike, a beam, a nuke, an EMP or leaflets on the sand: once, as if a unit had appeared there.
  events {
    weapon.did_impact(area("Desert"))
    particle_cannon.did_pulse(area("Desert"))
    nuclear_missile.did_blast(area("Desert"))
    neutron_blast.did_blast(area("Desert"))
    emp.did_pulse(area("Desert"))
    leaflets.did_drop(area("Desert"))
  }
  conditions {
    event.attacker() != Creature
  }
  actions {
    set Noise = event.position()
    set HasNoise = true
    trigger.run(trigger("Chooses"))
    set HasNoise = false
  }
}

trigger "The target dies" category "Desert creature" {
  events {
    object.did_die()
  }
  conditions {
    event.object() == CreatureTarget
  }
  actions {
    trigger.run(trigger("Thinks"))
  }
}

trigger "Swallowed" category "Desert creature" {
  events {
    object.did_die()
  }
  conditions {
    event.killer() == Creature
    event.death_type() == death_type("SWALLOWED")
  }
  actions {
    radar.create_event_for(object.controlling_player(event.object()), event.object(), radar_event_type("CreatureSwallowed", "INFORMATION"))
  }
}

trigger "Announces a swallow" category "Desert creature" {
  // The owner hears "unit swallowed" instead of the engine's "unit lost".
  events {
    object.will_announce_loss()
  }
  conditions {
    event.death_type() == death_type("SWALLOWED")
  }
  actions {
    sound.play_for(event.player(), audio_event("CreatureUnitSwallowed"))
    event.prevent_default()
  }
}

trigger "Leaves the desert" category "Desert creature" {
  events {
    object.did_exit_area(area("Desert"))
  }
  actions {
    if event.object() == Creature {
      // It turns back at the edge and thinks on the way.
      trigger.run(trigger("Thinks"))
      object.move_to(Creature, LastInside)
    } else {
      if event.object() == CreatureTarget {
        trigger.run(trigger("Thinks"))
      }
    }
  }
}

trigger "Keeps watch" category "Desert creature" {
  events {
    time.every(1)
  }
  actions {
    if area.contains(area("Desert"), Creature) {
      set LastInside = object.position(Creature)
    }
    if object.is_alive(CreatureTarget) and object.is_airborne(CreatureTarget) {
      trigger.run(trigger("Thinks"))
    }
    if ChasingNoise and distance(object.position(Creature), Noise) <= <by playtest> {
      trigger.run(trigger("Thinks"))
    }
  }
}

trigger "Grazes buildings" category "Desert creature" {
  events {
    time.every(1)
  }
  conditions {
    object.is_moving(Creature)
  }
  actions {
    for each object near Creature within <by playtest> {
      if object.is_kind_of(loop.object(), kind_of("STRUCTURE")) {
        object.damage(loop.object(), <by playtest>, damage_type("CRUSH"), Creature)
      }
    }
  }
}
```

An empty `events { }` block is how a trigger that only `trigger.run` starts is written (the grammar already allows an
empty list).

The graze is an area damage along its path, once a second while it moves (the owner's second option). Its numbers (the
reach, the damage) are by playtest; the damage type is the map's choice (`CRUSH` is a guess to try). Buildings it grazes
to death die normally (their collapse, their hole), credited to the creature. The alternative of a second weapon fired
only while moving would need a new INI field (a "fire only while moving" for `FireWeaponUpdate`) and a damage that hurts
only structures, which a weapon's `RadiusDamageAffects` cannot say (it filters by relationship, not KindOf); the triggers
say both plainly.

Phase 2 adds the staged bite (it stays up a moment, dives) with model conditions and lets it prowl between points with
`random` when nothing draws it.

## 7. Determinism, replays, save games, versions

Following the design's rules (9, 7.8, 9.12, 9.13):

- **Where things run.** The new events run when the engine raises them, inside logic code every client runs in the same
  order on the same state (movement, weapon fire, damage under `GameLogic::update`), like `object.did_die` (design 9.1).
  Resumed waits run in the END pass at a fixed place.
- **Order.** Loops walk object IDs ascending; suspended runs resume in suspension order; `trigger.run` runs at once,
  nested, in the order written. No hash maps, no pointer order (design 9.3). The near-loop's distance test is the partition manager's, the same
  float code weapons use (identical on every platform: what the replay CI checks).
- **Randomness.** `random` uses `GameLogicRandomValue` only. The `SWALLOWED` death voice takes the first module, not a
  random pick, so it draws nothing from the logic generator.
- **Arithmetic.** `fixed` follows the design's 9.2 table (Q16.16, trap and wrap); `distance` is an integer square root:
  no floats in the VM.
- **Will-events raised everywhere.** `object.will_announce_loss` is raised on every client before the engine's
  local-player test, so its triggers and their logic effects are the same everywhere; only the client-side use of the
  answer differs (4.5).
- **No client state in logic.** The death voice and the crunch (FX lists of die modules, 4.2), the announcer line
  (`sound.play_for`), the engine's own "unit lost", `radar.create_event_for` and `object.set_model_condition` change only
  what one client draws or plays; no logic reads them. A per-player radar mark is like the local player's EVA line:
  client output. `object_named`, `waypoint`, `damage_type` read map and INI data every client has.
- **The new death type.** No existing data names `SWALLOWED` and `ALL` excludes it, so every existing game, map and mod
  dies exactly as before: no CRC change anywhere until a weapon uses it.
- **Logic CRC** (`MARKER:EndTriggers`, only for maps with END triggers, design 9.8): object and position variables are
  variables (already in it by place); suspended runs (trigger, place, frame, responses) are added only
  when there are any, so the CRC of every existing replay, Hormuz's included, stays the same. What the actions change
  (AI orders, damage, deaths, score) is in the engine's CRC already.
- **Replays.** `Tests/replays` must play unchanged (Cross-platform Replay Tests, no re-base). A new headless replay on a
  generated sandworm test map (like `macos_1p_hormuz_end_triggers.rep`, design 13.1) is added, so the replay CI checks the
  creature on Windows, macOS and Linux.
- **Save games** (`CHUNK_EndTriggers` version 4, records of named fields, design 9.13): object and position variables are
  `variable` records with their types' text names; a new record kind
  `suspended_run` (trigger name, the wait's line path, resume frame, responses by name). New kinds and fields need no new
  chunk version; an older build refuses such a save with its "holds END trigger data this version of END does not know"
  sentence. A suspended run restored into another program maps by trigger name and line path; a path that no longer
  exists refuses the save with the "does not fit" sentence. The engine side (the creature's AI state and target, its
  indestructible body, model conditions, a pending death) is kept by the engine's own xfer (to confirm for model
  conditions in the spike). A `SWALLOWED` death in flight is not a state: it happens within one frame.

  **Phase 0 answer (21/12/2026): model conditions are kept.** `Drawable::xfer` (version 2 and later, the current is 9)
  writes `m_conditionState` and on load applies it with `replaceModelConditionFlags(m_conditionState, TRUE)`
  (`Drawable.cpp:4920-4927`); the flags are written by name (`BitFlags::xfer`, `BitFlagsIO.h:156-216`), so an appended
  flag does not shift older ones, and an unknown name refuses the load. `W3DModelDraw::xfer` version 2 keeps the current
  animation's frame too, except during a transition state (`W3DModelDraw.cpp:4432-4438`: EA does not save the frame of a
  transition, so a load in the middle of a transition animation does not resume it at that frame; look only). So a
  flag set by `object.set_model_condition` survives a save and a load. No problem; read in the code
  (`run-end-trigger-save-migration-tests-macos.sh` covers the trigger side, the creature's own save test is in 10).
- **Format versions.** The trigger text format goes to 2 with phase 1 (object, position and fixed variables, decimal
  literals, loops, `wait`, `trigger.run`). The END map format version is "the oldest END that can play the map"
  (`end_map::FormatVersionRule`, design 7.2): a map that needs a newer trigger format, a newer function, the `SWALLOWED`
  name in its INI, the Neutral Hostile flag (2.1) or carried art (8) gets the next END map format number, so older
  builds show it as "needs a newer END" instead of failing at load. For that a function table entry gets the first map
  format that has it, and the rule takes the largest over what the map uses.
- **Multiplayer.** The Neutral Hostile flag, the creature's object and art are map data, the same on every client (the
  map's digest covers every table, design 7.3); the lobby already refuses another build (design 7.2).

## 8. Art and sound inside the map file

**(owner)** The creature's art lives inside the map file; this is part of the main path (phase 3), not optional.

Today a map carries only W3D animation clips (`map_files` rows `art/w3d/<clip>.w3d`, checked by
`end_map::W3dAnimationFileChecker` to hold nothing but animation chunks, because the W3D loader trusts its input; design
7.2). The creature needs a model (meshes and a hierarchy), textures, particle textures and sounds. The general feature:

- **New `map_files` paths**: `art/w3d/<name>.w3d` also for models (mesh, hierarchy, HLOD chunks), `art/textures/<name>`
  (`.dds`, `.tga`), `audio/<name>` (the formats the audio library plays). Mounted like the clips
  (`FileSystem::mountMapFiles` in `GameLogic::startNewGame`, unmounted in `GameLogic::reset`); a file whose path the game
  has already is not mounted, so a map only adds names, never replaces the game's.
- **Checkers for untrusted bytes**, one class per kind, run when the map is read (the editor, the converter and the game):
  W3D model chunks walked with every size and count bounded against the file before the loader sees it; textures by
  header (dimensions, mip counts, sizes that fit the bytes, a size limit); sounds by header and length limit. A file that
  fails is a format error of the map (design 10.1), refused on every client alike.
- **The INI layer refers to them by name**: the creature's `Model =`, particle systems' textures, `AudioEvent` blocks in the
  map's INI whose `Sounds` are the map's files (the vehicles' crunch, 4.2), the "unit swallowed" line (an
  `AudioEvent` of `Type = ui voice player`, 4.5), and the `RadarEvent` kind with its colours and sound (4.5).
- **Size**: a map file with art is bigger; the map transfer (design 7.7) sends one file already; phase 3 measures the
  transfer of a map with the creature and sets a limit if needed.
- **The editor** keeps the files through open and save (as it keeps clips, `MapSideFiles`), shows them in a "Map files"
  list, and imports a converted model or a sound into the map.
- **Format version**: carried art is a new END map format number (7).

The model: **the CC-BY "Modular Driller" by Rainbow_Slakot**, the owner's recommended choice (section 12, item 1). It is
made of rigid parts, so every animation (the hump's crawl, the rise, the jaws opening, the dive) is bone motion of rigid
meshes, no skin deformation, which W3D does best and which converts cleanly with OpenSAGE.BlenderPlugin. It is not
Dune's design. Its licence wants credit: the map's `readme.txt` (a `map_files` row) and END's credits name the author and
the licence. A creature of our own design stays possible later without changing anything of the engine.

## 9. Editor

### 9.1 Function help and texts

- Every new entry has its category, name, phrase, hint and, for engine terms, a "?" text in `engine_help_texts.h` (design
  12.6): where each event is raised in the engine (`setTriggerAreaFlagsForChangeInPosition`, `fireCurrentWeapon`,
  `dealDamageInternal`), the 5-areas limit, which effects are not weapons, what an airborne target is (a landed helicopter
  is not), that `object.attack` is a forced attack like `NAMED_ATTACK_NAMED`, that `object.damage` credits its source,
  that `radar.create_event_for` shows on one player's radar only and what an INI radar kind and its fallback are, what
  a preventable event's default is and how `event.prevent_default()` combines (5.6), that `sound.play_for` is heard by
  one player when its sound's `Type` says `player`, what a position is, the `SWALLOWED` death type (no
  remains, the unit's own voice, the riders die with it).
- `valueTypeHelp` for `position`, `damage_type`, `model_condition`.

### 9.2 Triggers tab (both clients)

- The two loops as block lines with a child list, like `if`; `loop.object()` offered only inside them.
- `wait {0} seconds` as a line; `fixed` values in the argument dialog ("Value" takes a decimal number).
- Argument pickers: waypoints (the map's list), object names (the map objects that have a name), damage types and model
  conditions (the engine's names), all with their "?".
- Variables list: types `object`, `position` and `fixed`.
- The checker's new errors at their lines (`loop.object()` outside a loop, a loop inside a loop, a wait inside a loop, a
  non-constant event parameter, `event.*` in a trigger without events, a decimal literal that does not fit).
- The warning of 5.6 when several enabled triggers listen to one preventable event: shown in the checker's messages with
  links to every trigger involved; saving and Play go on.
- The new runtime error kind in the test play's error list (design 10.4).

### 9.3 Players (sides), object properties, map files

- The editor has no sides editing yet (only the new map writer writes sides). Needed, and general: add a side, its
  faction, its enemies and allies lists, its team. The built-in "Neutral" and "Neutral Hostile" players are listed first,
  fixed (2.1); the map's Neutral Hostile flag follows from use, the author never sets it. The checker counts the sides
  against `MAX_PLAYER_COUNT` (2.1) and warns about an object in a second team of a `FactionCivilian` side (2.2).
- A placed object's name and its Indestructible property, if the editor does not have them yet.
- The "Map files" list of section 8.

### 9.4 Agent server

`GET /triggers/functions` lists the new entries with their help; `triggers.*` commands work with the new paths (`body`);
new endpoints for sides and map files mirror the commands.

## 10. Tests

Per the owner's rules (`end-plans/agent-code-rules.md`, 20.12):

- **Library** (`Editor/core/tests`, Catch2, the three CI platforms): one `TEST_CASE` per function of the class under
  test, the first string the class, the tag the function, a `SECTION` per branch, `GENERATE` for variants:
  - `TEST_CASE("Parser", "[parse]")`: both loops, `wait`, decimal literals, object, position and fixed variables; refused forms
    per format;
  - `TEST_CASE("Printer", "[print]")`: canonical text of the new forms, byte-exact round trips;
  - `TEST_CASE("Checker", "[check]")`: every new error (5.3, 5.5, 6.1, 9.2);
    a `SECTION` for the shared preventable event warning: two enabled listeners give one warning with both trigger
    indices and no error; one listener, or a second one disabled or with its event commented out, gives none; the
    editor core's test (`editor_triggers_tests.cpp`) checks the stored warning, its links, and that save and Play are
    not refused;
  - `TEST_CASE("Compiler", "[compile]")`: the new instructions; the bytecode hash equal on the three platforms (design 9.4);
  - `TEST_CASE("VirtualMachine", "[raiseEvent]")`, `"[runPass]"`, `"[resumeSuspendedRuns]"`: loop order by ID and the
    snapshot rule, `trigger.run` and its depth limit, a wait inside a run started by `trigger.run`, waits resumed in
    order, `too_many_waits`, responses of a gone object, `fixed` by the design's 9.2 table, `distance` exact;
  - `TEST_CASE("ProcessMapper", "[restore]")` and the records codec: `suspended_run` round trips, a run
    whose path is gone refused, an older save without them loads with the new game's values (design 9.13);
  - the death type names list with `SWALLOWED` (the library copy against the engine's at load, as today).
- **Mocks**: `EngineFunctionsMock` by the 20.12 rule: one struct per method (`LinkCall`, `CallCall`,
  `ReadPredefinedVariableCall`, `WritePredefinedVariableCall`, `ObjectsInAreaCall`, `ObjectsNearCall`) with the arguments
  by value and a defaulted `operator==`, `using Call = std::variant<...>`, a public `std::vector<Call> calls`, return
  values in public fields; every test asserts the whole call list. Moving the existing `MockEngine` of
  `end_triggers_machine_tests.cpp` to it is its own small PR.
- **Engine** (die modules, bodies and the trigger glue use the engine's singletons, so they are tested in the game):
  headless `-testMap` games on a test map generated at run time (like `HormuzTest`, design 13.1) with a desert area, the
  creature on placeholder art and scripted units, `TEST_MAP` lines checked by a `run-sandworm-map-tests-macos.sh`:
  - a Ranger, a Humvee with riders, a landed helicopter swallowed: `did_die` with `SWALLOWED` and the creature as killer
    for each (riders included), no new object of any kind in the frames after (no wreck, body, pilot, debris, crate), the
    owner's units lost + 1 per victim, nobody's kills + 1;
  - every die module class in a table: remains modules skip `SWALLOWED`, bookkeeping modules run (an upgrade-die unit's
    producer, a spawner's spawns), a module with `+SWALLOWED` runs;
  - existing deaths unchanged: the same unit killed with `NORMAL` leaves its wreck as before;
  - a flying helicopter over the desert is never attacked; a Humvee that drives across escapes (with the playtest's
    speeds);
  - a shot fired from the sand and a bomb landing in it draw the creature to the spot once;
  - the target rules (6.6): of two units it takes the nearer, a tie the lower ID; a unit entering does not take it off
    its target, near or far; after a swallow, a death, an exit or a take-off it stops, waits the pause, then takes the
    next; with nothing on the sand it stays still and the next entrant is taken at once;
  - `object.will_announce_loss` is raised for the same deaths on every client (two headless clients of one replay
    print the same `TEST_MAP` lines), with the dying object, its owner and the death type; a swallowed unit's owner gets
    the map's line and not `UNITLOST`, a normal death `UNITLOST` as before, a map without the trigger `UNITLOST` for
    both (the sounds and EVA messages the client was asked to play, in `TEST_MAP` lines);
  - `prevent_default`: any of two listening triggers prevents, a later one reads it, a run failing before the line does
    not prevent, a prevent after a wait is a checker error (library tests, `TEST_CASE("VirtualMachine", "[raiseEvent]")`);
  - the radar: an INI kind shows with its colours on the owner's radar only, the fallback kind on a map without it, and a
    save with an INI kind's event loads;
  - a swallowed vehicle plays the crunch, a swallowed infantry unit its own voice and no crunch (the sounds the client
    was asked to play, in `TEST_MAP` lines);
  - a building next to its path loses health only while it moves;
  - the creature takes no damage from anything, a nuke and a script kill included;
  - it turns back at the edge and drops a target that leaves the desert;
  - objects placed in the desert at load raise no area event; map.init sees them in its loop;
  - save in the middle of a chase and during the thinking pause, load, the same trigger state and CRCs go on;
  - the map's carried model, textures and sounds load; damaged files of each kind are refused at load with the message;
  - a replay of the test map recorded headless and added to `Tests/replays/` (7).
- **Every playtest bug gets a test** that fails before the fix and passes after.
- **Existing suites unchanged**: Cross-platform Replay Tests, `run-end-trigger-tests-macos.sh`,
  `run-hormuz-map-tests-macos.sh`, the save migration tests.

## 11. Phases

| Phase | Content | Done when |
|---|---|---|
| 0. Spikes | Answers, no product code: the `FactionCivilian` side in a skirmish and a LAN game (2); the pathfinder and the hump (3.2); every die module class sorted into remains and bookkeeping (4.2); which special powers land through weapons (6.1); a map's `AudioEvent` of `Type = ui voice player` heard by its player only, and a `RadarEvent` kind in a map's INI (4.5); which INI blocks a map may define (3.6); IDs never reused (5.1); model conditions in Drawable's xfer (7) | done 21/12/2026: the answers are next to each spike (2, 3.2, 3.6, 4.2, 4.5, 5.1, 6.1, 7); the problems and their planned general fixes are listed in phase 1 |
| 1. Playable prototype on placeholder art | the `SWALLOWED` death type with its rule, riders and voice (4); the language (object, position and fixed variables, decimal literals, both loops, `wait`, `trigger.run`, `time.seconds`); `object.will_announce_loss` with `event.prevent_default()` (5.6), `sound.play_for`, radar event kinds in INI with their fallback (4.5); stock sounds as placeholders for the crunch and the "unit swallowed" line until phase 3; the functions of phase 1 (6); the creature as map INI over stock EA models and particles (a mound or rock model for the hump, a stock model for the surfaced body); the built-in Neutral Hostile player with its map flag, the skirmish computer player's `acquireEnemy` skipping it and the editor's two fixed players (2.1); the triggers of 6.6; a first map with a desert area and a home waypoint; library and headless tests; the new replay; the general fixes phase 0 found: the KindOf the pathfinder skips (3.2), the map layer of the stores a map's INI writes into today (3.6), die modules obeying their `DeathTypes` in `Object::onDie` with `appliesToDeath`, and the units' `SWALLOWED` modules in the sandworm map's INI with their content test (4.2), the link check of `sound.play_for`'s sound and the radar kinds as 4.5's answer has them, the six impact events, EMP Pulse and Leaflet Drop included (6.1) | the owner plays it: everything on the sand draws it at once, shots and bombs too, it keeps its target, pauses and takes the nearest next, it swallows with no remains, the infantry's own voice or a vehicle's crunch, "unit swallowed" and the mark for the owner, buildings get grazed, a Humvee escapes, infantry does not, flying aircraft are never touched, it never leaves the desert |
| 2. The sequence | `model_condition` and `object.set_model_condition`, `random`; the creature stays up after the bite, dives, prowls | the owner's playtest of the sequence |
| 3. The art, inside the map | models, textures and sounds carried by the `.endmap` with their checkers and the editor's map files (8); the crunch, the "unit swallowed" line and the radar kind's sound as the map's sounds; the "Modular Driller" converted with OpenSAGE.BlenderPlugin and animated (crawl, rise, jaws, dive), sand particles, its sounds; SeismicSimulation as an optional client layer for the hump | "looks beautiful" by the owner's eye, checked with game screenshots before it is reported |

The map itself (the symmetric layout, the size and shape of the desert, the bases) is drawn in the editor alongside
phase 1; its numbers come from playtests.

### 11.1 Phase 1 PRs

Phase 1 split into small pull requests, in the order to make them. Each is one reviewable feature with its own tests
(unit tests by the 20.12 rules, headless map tests where the engine's singletons are in the way, the CI's replays
unchanged unless the PR says why). "After" lists the PRs it needs merged first; "-" means none, so it can start at
once. A trigger function's PR carries everything for it: its function table entry and "?" help, the checker, the
compiler and VM where needed, its engine implementation in `EndTriggerFunctions`, and the editor's picker for a new
value type when there is one.

| # | PR | After |
|---|---|---|
| 1 | **The `SWALLOWED` death type**: `DEATH_SWALLOWED` appended (21), its INI name, the library's `deathTypeNames`; `ALL` and a die module's default death types leave it out (`DEATH_TYPE_FLAGS_ALL`), read through a new `DeathTypeFlagsParser` with its unit tests (4.2) | - |
| 2 | **Die modules obey their `DeathTypes`**: `appliesToDeath(DeathType)` on the die interface, the test in `Object::onDie`'s module loop, every class of 4.2's table as remains or bookkeeping, `JetSlowDeathBehavior`'s ground path decided by the CI's replays (4.2, rules 1-4) | 1 |
| 3 | **A swallowed container's riders are swallowed too**: `OpenContain::onDie` kills every rider `SWALLOWED`, `HelixContain`'s and `OverlordContain`'s carried object too (4.3) | 2 |
| 5 | **The built-in Neutral Hostile player**: the map flag `endNeutralHostile`, its side and team added in `GameLogic::startNewGame`, ENEMIES both ways in `PlayerList::newGame`, outside victory and the score screen; tests: replays unchanged, one map with and without the flag (CRCs, player lists), a save and load, a LAN game (2.1) | - |
| 6 | **The skirmish computer player leaves Neutral Hostile alone**: `AISkirmishPlayer::acquireEnemy` skips it as its main enemy (2.1) | 5 |
| 7 | **`SidesList::addSide` logs a side it drops** past `MAX_PLAYER_COUNT` in a release build (2.1) | - |
| 8 | **Editor: the two built-in players**: "Neutral" and "Neutral Hostile" first and fixed in the players list (both clients), objects placed in either, the flag set on save from use, the side count check (2.1, 9.3) | 5 |
| 9 | **KindOf `IGNORED_BY_PATHFINDER`**: `Pathfinder::updatePos`, `updateGoal`, `removePos`, `removeGoal` skip such an object; a headless path test with and without it (3.2) | - |
| 10 | **The map INI layer, generalised**: one mechanism any store plugs into, recording what a map's INI changes and restoring it in `GameLogic::reset`; a map's INI changes the game's existing objects as the game's INI can (`Object X` + `AddModule` / `ReplaceModule`), and `Armor`; unit tests and a `-testMapThen` test: a map adds a die module to the Ranger, its game uses it, the next game has the original Ranger (3.6) | - |
| 4 | **The units' `SWALLOWED` modules, carried by the sandworm map**: in the map's own INI through the layer of 10, a `DestroyDie` and an `FXListDie` for `NONE +SWALLOWED` on every infantry and vehicle the map can have, the sound-only FX lists (each infantry voice set, the vehicles' crunch on a stock placeholder sound), the content test that fails for a unit without them, and the headless swallow tests of 10 (Ranger, Humvee with riders, landed helicopter, Overlord, landed jet: no remains; a normal death unchanged). Moved after 10 (owner, 23/12): no static data file of the game | 3, 10 |
| 11 | **The map INI layer for `ObjectCreationList`, `FXList` and `DamageFX`** (3.6) | 10 |
| 12 | **The map INI layer for `Upgrade`, `ParticleSystem` and `AudioEvent`** (3.6) | 10 |
| 13 | **`EngineFunctionsMock`** by the 20.12 rule, replacing `MockEngine` of `end_triggers_machine_tests.cpp` (10) | - |
| 14 | **Object variables**: `variable object`, `no_object()`, `object_named(name)` with its `NameKind`; trigger text format 2, `virtualMachineVersion` 5, save records by type name (5.1, 6.2) | 13 |
| 15 | **Positions**: the `position` type and variables, `waypoint(name)`, `object.position`, `distance` (exact integer square root) (5.1, 6.2) | 14 |
| 16 | **Decimal numbers**: the `fixed` type, decimal literals, its arithmetic and comparisons by design 9.2, `fixed(integer)`, `fixed` variables (5.5) | 14 |
| 17 | **Object state calls**: `object.is_alive`, `object.is_moving`, `object.is_airborne`, and `time.seconds()` (5.4, 6.2) | 14 |
| 18 | **Orders**: `object.attack`, `object.stop`, `object.move_to` (6.3) | 15 |
| 19 | **Damage by triggers**: the `damage_type` type and `damage_type(name)`, `object.damage` crediting its source (6.2, 6.3) | 14 |
| 20 | **`trigger.run(trigger)`** and triggers with an empty `events { }` block, nested runs under the 8-run limit (6.3) | 13 |
| 21 | **Loops over objects**: `for each object in <area>`, `for each object near <object> within <integer>`, `loop.object()`, `EngineFunctions::objectsInArea` and `objectsNear`, the checker's loop errors (5.3) | 14 |
| 22 | **`wait(seconds)`**: suspended runs, their resume in the END pass, the `suspended_run` save record, the logic CRC only when there are any, `too_many_waits` (5.5, 7) | 16, 20 |
| 23 | **Area events**: `object.did_enter_area`, `object.did_exit_area`, `event.area()`, not raised during the map load (6.1) | 14 |
| 24 | **`object.did_fire_weapon(area)`** and `event.target()` (6.1) | 14 |
| 25 | **`weapon.did_impact(area)`**, `event.position()`, `event.attacker()` and `event.attacking_player()` for it, whatever the damage (6.1) | 15 |
| 26 | **The particle cannon and nuclear impact events**: `particle_cannon.did_pulse`, `nuclear_missile.did_blast`, `neutron_blast.did_blast` (6.1) | 25 |
| 27 | **The impact events without damage**: `emp.did_pulse`, `leaflets.did_drop` (6.1) | 25 |
| 28 | **Checker warnings**: a severity on the checker's diagnostics, stored by the editor core with it, shown by both clients; only errors refuse Play (5.6) | - |
| 29 | **Preventable will-events and `object.will_announce_loss`**: `event.prevent_default()`, `event.is_default_prevented()`, the raise's outcome, `event.player()`, the event raised in `Object::onDie` on every client, the warning for several listeners (4.5, 5.6) | 14, 28 |
| 30 | **`sound.play_for(player, audio_event)`**: the `audio_event` type, its link check (`Type` must name `player`) (4.5) | 13 |
| 31 | **Radar event kinds in INI**: the `RadarEvent` block and its store (`Color1`, `Color2`, `SecondsToLive`, `Sound`), a map's kinds in the map INI layer, `Radar::createEvent` with an INI kind's colours, its sound in `W3DRadar::drawEvents`, the editor's INI block names (4.5) | 10 |
| 32 | **`radar_event_type(name, fallback)` and `radar.create_event_for`**: an engine or INI kind by name, the fallback, the mark on one player's radar (4.5) | 31 |
| 33 | **The END map format version follows what a map uses**: a function table entry's first map format, the Neutral Hostile flag and `SWALLOWED` in the map's INI raise it (7) | 1, 5, 14 |
| 34 | **Editor: the new statements and values**: the loops and `wait` as lines (both clients), `fixed` values, `object`, `position` and `fixed` variables, the agent server's `body` paths (9.2, 9.4) | 16, 21, 22 |
| 35 | **Editor: the new pickers and object properties**: waypoints, object names, damage types; a placed object's name and Indestructible (9.2, 9.3) | 15, 19 |
| 36 | **The creature on placeholder art**: its map INI over stock models and particles, stock sounds for the crunch and the "unit swallowed" line, a generated headless test map with the desert area and the home waypoint, the triggers of 6.6, `run-sandworm-map-tests-macos.sh` with the engine tests of 10 | 4, 5, 9, 12, 17, 18, 19, 22, 23, 24, 26, 27, 29, 30, 32 |
| 37 | **The creature's replay** recorded headless and added to `Tests/replays` (7) | 36 |
| 38 | **The first playable map**: drawn in the editor, symmetric, bases in the corners, the desert, for the owner's playtest | 8, 35, 36 |

Not in phase 1: the two general fixes of 2.2 (enemies naming slot players, a kept side's second team), tentative and
after the Neutral Hostile player.

## 12. The owner's answers (21/12/2026)

| # | Question | Answer | Where |
|---|---|---|---|
| 1 | Look and name | pick what is simpler to make and looks better: the mechanical "Modular Driller" (rigid parts, no skin deformation, CC-BY) is the choice; the name is chosen with it, not Dune's | 8 |
| 2 | Can players fight it | no: invincible all the time, like Divine Shield; the attackable-when-surfaced branch dropped; never selectable, visible where seen (my call) | 3.2 |
| 3 | How many | one: players must watch where it is to cross | 3.1 |
| 4 | Buildings | not eaten; its hump grazes them while it moves (damage by playtest) | 6.6 |
| 5 | A transport's riders | swallowed with it and counted lost | 4.3 |
| 6 | Alerts and voice | the owner's "unit lost" and a radar mark; each unit's own normal death voice, no shared scream | 4.2, 4.5 |
| 7 | Death counters | a swallowed unit is a real death (events, counters, score) with no wreck, body, pilot or debris: the `SWALLOWED` death type | 4 |
| 8 | What draws it | ground vehicles moving or standing on the sand, weapon fire on the sand, every bomb or fire strike landing in it (once); infantry at once too (14) | 6.1, 6.6 |
| 9 | Where the art lives | inside the map file, on the main path | 8, 11 |
| 10 | `wait` in milliseconds | seconds instead (16) | 5.5 |
| 11 | Never leaves the desert | yes, it turns back at the edge | 3.5 |
| 12 | Landed helicopters | prey, like for a Scorpion; only flying aircraft are immune | 3.3 |
| 13 | Visibility | the hump to everyone who sees the spot, never on the radar | 3.2 |

Second answers (21/12/2026):

| # | Question | Answer | Where |
|---|---|---|---|
| 14 | What draws it | everything on the sand at once, infantry included; nothing has to linger | 6.6 |
| 15 | Target rule | keep the target while it is valid, no switch to anyone entering, near or far; when it is gone, stop about a second as if thinking (by playtest), then pick; the pick written out: the nearest (by playtest) | 6.6 |
| 16 | `wait` | seconds, Warcraft III style: `wait(1.5)`; so the design's `fixed` numbers come now | 5.5 |
| 17 | Swallow sound | infantry keep their own death voice; vehicles get a swallow or crunch sound | 4.2 |
| 18 | Announcer | "unit swallowed" instead of "unit lost" for the owner; the sound carried by the map; done by content (21) | 4.5, 8 |

Third answers (21/12/2026):

| # | Question | Answer | Where |
|---|---|---|---|
| 19 | How "unit swallowed" is made | by content, not an engine rule on `SWALLOWED`: a general will-event before the engine's announcement, whose triggers may prevent the default; the map plays its own line and prevents "unit lost"; deterministic although only the owner hears it | 4.5, 5.6 |
| 20 | Noise point | one candidate at that moment, forgotten if not taken right away: confirmed | 6.6 |
| 21 | The owner's radar mark | a kind of its own, preferably by content: radar event kinds defined in INI, with a fallback to an engine kind for maps that do not define it | 4.5 |

Nothing is left to confirm from these answers.

By playtest, not questions: its speed, its weapon's range and surfacing time, the thinking pause, how close to a noise point
counts as reached, the target pick, the graze's reach and damage, the size and shape of the desert.
