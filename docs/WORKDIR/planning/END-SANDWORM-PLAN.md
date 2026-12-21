# The sandworm map: engine features through content (plan)

Status: plan, 21/12/2026, revised the same day twice with the owner's answers (section 12). No engine
code yet. The map idea is the owner's of 20.12/2026; it sits in Later, after Hormuz. Owner decisions are marked
**(owner)**; everything else is a proposal to confirm. Engine line numbers are from dev `62c45f71c`. The trigger system
this builds on is `END-TRIGGERS-DESIGN.md` (called "the design" below; section numbers like 9.10 are its sections).

## 1. Goal and the rule it follows

**(owner, 21/12)** The worm is a neutral-hostile unit whose behaviour comes from the map's triggers. It is not a one-off
engine module for one map: the engine gets general trigger functions and capabilities that any map can reuse, and the
worm itself is content (a model, animations, sounds, the map's INI and its triggers). This replaces the earlier
research's proposal of a dedicated `WormAIUpdate` module.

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
| What draws it | the map's triggers | area events, a fire event, a damage-landed event, positions, object variables, loops, game time (5, 6) |
| Hunting, thinking, turning back | the map's triggers | `object.attack`, `object.stop`, `object.move_to`, `object.position`, `distance`, `wait`, `trigger.run` (5, 6) |
| Swallowing | the creature's weapon (`DeathType = SWALLOWED`) | a new death type that leaves no remains (4) |
| The swallow's sound | infantry: their own death FX; vehicles: a crunch sound of the map | the sounds-only death FX, `sound.play_at` (4.2) |
| Grazing buildings | the map's triggers | a loop around an object, `object.is_moving`, `object.damage` (6) |
| The owner's alert | an `EvaEvent` and its sound in the map; the map's triggers | the EVA line `UNITSWALLOWED` chosen by the death type, `radar.create_event_for` (4.5) |
| Art and sound | files inside the `.endmap` | models, textures and sounds carried by a map (8, phase 3) |

## 2. Its player, and why there is no built-in "neutral hostile"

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

So the Generals way to get Warcraft III's Neutral Hostile is a side of the map:
- named for the creature (for example `PlyrDesert`), faction `FactionCivilian`, so it survives into a tournament game and
  is not a playable side;
- `playerEnemies = player0 player1 player2 player3 player4 player5 player6 player7`: the slot players are named so
  (`GameLogic.cpp:1518`), and a name with no player in this game is only logged (`PlayerList.cpp:196-198`), so one list
  fits every number of players;
- one team holding the creature.

Not `PlyrCivilian` itself (its cars and buildings would turn hostile too), not the neutral player (above). It costs one
side in the map file and nothing in the engine. The editor gets a "Neutral hostile" preset that makes such a side in one
click (9.3), so map authors get Warcraft III's convenience without a new engine player.

The relationship matters for the engine's bookkeeping (`Object::scoreTheKill` asks it) and for any auto-acquire; the
attack itself (`object.attack`, a forced attack like EA's `NAMED_ATTACK_NAMED`, `ScriptActions.cpp:1029`) does not need it.

**Spike (phase 0):** the side with its team and pre-placed creature survives a 4-player skirmish and a LAN game; what the
engine's computer player of a `FactionCivilian` side does with its units on its own (nothing is expected).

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

### 4.2 The choice: a new death type, `SWALLOWED`, that remains modules ignore

Two ways were offered: a death type every unit's die modules ignore except a dedicated one, or a flag on the kill that
suppresses the die modules' spawns. Both come down to the same question, which module may run, and the clean answer is
the death type with one rule in one place:

- **`DEATH_SWALLOWED`**, appended after `DEATH_POISONED_GAMMA` (every existing number stays, so saves and data keep their
  meaning; `DEATH_NUM_TYPES` stays far below the 32 bits of `DeathTypeFlags`, `Damage.h:239`). INI name `SWALLOWED`; the
  library's `death_type_names.h` gets it too (the game compares the names at load, design 9.10).
- **`ALL` does not include it.** `ALL` in a `DeathTypes` line keeps meaning "every way to die that existed", so no
  module of the game's or a mod's INI matches it by accident; a module matches it only when its line names it
  (`DeathTypes = NONE +SWALLOWED`): the "dedicated one" a map or a mod may add (a special effect for a swallowed unit).
- **Die modules are of two kinds**, and the kind is a property of the module class (what its code does), not INI data:
  - *remains modules* put something into the world or change how the body leaves: `SlowDeathBehavior` and its
    subclasses (wrecks, bodies, sinking, their FX and OCLs), `InstantDeathBehavior`, `CreateObjectDie`, `EjectPilotDie`,
    `CreateCrateDie`, `FXListDie`, `CrushDie`, `DestroyDie`, `FireWeaponWhenDeadBehavior`, `KeepObjectDie`,
    `RebuildHoleExposeDie`, `StructureCollapseUpdate`, `StructureToppleUpdate`, and `UndeadBody`'s second life. For
    `SWALLOWED` they run only when their `DeathTypes` names it;
  - *bookkeeping modules* update other engine state and run for `SWALLOWED` wherever they would run for `NORMAL`:
    `UpgradeDie`, `SpecialPowerCompletionDie`, `DamDie`, `SpawnBehavior` (its spawns), `ProductionUpdate`, the
    containers (`OpenContain` and its subclasses, 4.3), flight decks and parking places, tech building and bridge
    behaviours.
  The interface gets one question (for example `DieModuleInterface::leavesRemains()`), answered by each class, and
  `DieMuxData::isDieApplicable` applies the rule above. **Phase 0** walks every class that implements a die interface
  (the list above is the first pass from the code) and settles each one; a class nobody can place is a remains module.
- **The engine finishes the death.** After the die modules, an object that died `SWALLOWED` and is not destroyed yet is
  destroyed at once (`GameLogic::destroyObject`), the job `DestroyDie` or a slow death does for other deaths. Its
  `will_destroy` and `did_destroy` follow (design 9.10).
- **The death voice.** For a `SWALLOWED` death the engine plays only the **sounds** of the death FX the unit's normal death
  would play first: the first remains module, in module order, that applies to `DEATH_NORMAL`, its `INITIAL` FX list,
  only its sound nuggets (a sounds-only mode of `FXList::doFXPos`, a small general capability). No particles, no
  explosion, no logic random (the first module is taken, not the slow death's probability pick). The Ranger says its own
  death line. Client output only, like every FXList.
- **Vehicles: a crunch.** **(owner)** Vehicles usually have no death voice (a vehicle's normal death starts with debris
  and ends with an explosion, which a swallow must not play), so a swallowed vehicle gets a swallow or crunch sound
  instead: the map's "Swallowed" trigger plays it for victims of KindOf `VEHICLE` with a new action
  `sound.play_at(object, audio_event("CreatureCrunch"))` (6.3, 6.6). It is an `AudioEvent` of the map's INI whose file the
  map carries (8). Client output only. Infantry get only their own voice. (A map or mod that wants it in data can give
  units a module with `DeathTypes = NONE +SWALLOWED` instead; the trigger does every vehicle at once.)

Everything else of a death stays as it is: `object.did_die` with `event.death_type() == death_type("SWALLOWED")` and
`event.killer()` (the creature), the kill scored (the victim's player loses a unit), the EVA line for its owner
("unit swallowed" instead of "unit lost", 4.5) and the space bar place, the team's death notice.

### 4.3 A transport's riders die with it

**(owner)** Passengers of a swallowed transport count as lost. Today a container's riders depend on its
`DamagePercentToUnits` (the Humvee: 100 %) and die with `DEATH_NORMAL` or `DEATH_BURNED`
(`OpenContain::processDamageToContainedInternal`, `OpenContain.cpp:1515-1530`), so they would leave bodies. For a
`SWALLOWED` container death `OpenContain::onDie` kills **every** rider with a `SWALLOWED` death from the same killer
(whatever its `DamagePercentToUnits`): each is a death of its own, counted lost, with its own voice and no remains.

### 4.4 Kill credit and score

| Who | What the engine records |
|---|---|
| The victim's player (and each rider's) | one unit lost each (`addObjectLost`), as for any death by an enemy |
| The killer | the creature (`event.killer()`); its player counts the kill in its own score keeper, but it is not a playable side, so nobody sees it |
| Every playable side | no kill: nobody "killed" a unit the desert ate |
| `event.kill_scored()` | true: the engine's score did count it (design 9.10's rule) |

### 4.5 The owner's alert: "unit swallowed" plus a radar mark

- **"Unit swallowed" instead of "unit lost"** **(owner)**. The switch is the death type, at the one place the engine picks
  the line: `Object::onDie` plays `EVA_UnitLost` for a lost infantry or vehicle of the watching player
  (`Object.cpp:4476-4483`); for a `SWALLOWED` death it plays a new `EVA_UnitSwallowed` instead, and the space bar place
  stays. The EVA lines are an engine list kept in step with their names and handlers (`Eva.h:38`, `EVA_UnitLost` at
  `:82`; `TheEvaMessageNames` and `Eva::s_shouldPlayFuncs` in `Eva.cpp`): the new line is appended before `EVA_COUNT`
  with the name `UNITSWALLOWED` and the generic handler, so every existing number stays. What it says is data: an
  `EvaEvent UNITSWALLOWED` block with its `SideSounds` per faction in the map's INI, its sound files carried by the map
  (8). A game or map with no sound for it plays `UNITLOST` as before, so no other map changes. EVA is client output
  (`GameClient`), outside the logic CRC. **Spike (phase 0):** that a map's INI may define an `EvaEvent` (the block is in
  the INI table, `INI.cpp:115`) and that a map's sound plays through it.
- **A radar mark only on its owner's radar**: a new action `radar.create_event_for(player, object, radar_event_type)`.
  The existing `radar.create_event` (design 13.2) marks every player's radar; the new one creates the event only on the
  client whose local player is that player. Radar events are client display (`Radar::crc` is empty, no logic reads
  them, they are saved by `Radar::xfer`), so a mark one client shows and the others do not changes nothing of the game.
  The map's trigger on `object.did_die` with a `SWALLOWED` death and the creature as killer makes it (6.6); the event type
  is the map's choice (`UNDER_ATTACK` reads as an alarm; by eye).

## 5. The trigger language: what it needs

The design's version 1 has no loops, no waits, variables of integer, boolean and player only, no arrays (design 1, 6.4).
Looking at every object in the desert and around the creature, choosing the nearest, pausing to "think", and
remembering a point need the following general parts.

### 5.1 Object and position variables

- `variable object Creature = no_object()`. A value is an `ObjectID` (as `event.object()` already is, design 9.6); an
  object that died or left resolves to "no object" and every function treats it so. IDs are not reused within a game
  (`GameLogic` counts them up; to confirm in the spike). Equality on objects already type-checks
  (`check_pass.cpp:741-747`).
- A new value type **`position`**: a point on the map in whole world units, x and y each a signed 16-bit number packed in
  the VM's one cell (the playable area of the largest maps fits; a border point too). The language does no arithmetic on
  it; `==` compares. Made by `waypoint("Name")` (constant), `object.position(object)` and `event.position()` (6.2).
  `variable position LastInside = waypoint("Creature home")`.
- Saved as their cell (an ID, a packed point) in `variable` records with the type's text name (design 9.13).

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
  `int64` then an arithmetic shift, the same trap and wrap rules). This map needs it. Decimal literals (`1.5`, `0.25`) are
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

## 6. The new functions

In the design's text syntax. "Phase" is when it is needed (11). Every entry is appended at the end of the function table
(the `FunctionId` is the index, design 11.1); every engine term gets its "?" help (design 12.6).

### 6.1 Events

| Signature | Responses | Raised in (engine data read) | Phase |
|---|---|---|---|
| `object.did_enter_area(area)` | `event.object()`, `event.area()` | `Object::setTriggerAreaFlagsForChangeInPosition` (`Object.cpp:2432`), when it sets an area's `entered` flag in the object's `m_triggerInfo` (the engine's own per-object area tracking, which EA's "team entered area" conditions read) | 1 |
| `object.did_exit_area(area)` | `event.object()`, `event.area()` | the same function, when it sets `exited` | 1 |
| `object.did_fire_weapon(area)` | `event.object()` (shooter), `event.target()` (victim, or no object for a shot at the ground) | `Object::fireCurrentWeapon` (`Object.cpp:1408`, `:1433`), after `Weapon::fireWeapon`, when the shooter's position is inside the area | 1 |
| `weapon.did_deal_damage(area)` | `event.position()`, `event.attacker()`, `event.attacking_player()` | `WeaponTemplate::dealDamageInternal` (`Weapon.cpp:1311`), the one place every weapon's damage lands (instant shots, projectiles, bombs, the weapons of special powers), when that position is inside the area; the attacker and its player as `object.did_take_damage` gives them (design 13.4) | 1 |

Rules for all four:
- The parameter is a constant (like `time.every`'s seconds); the engine raises the event only for that area, and only
  when a trigger of the map listens to it, as for `object.did_take_damage`. The two weapon events are frequent, so the
  area test runs in the engine before the virtual machine.
- The engine tracks at most 5 areas an object is inside at once (`MAX_TRIGGER_AREA_INFOS`, `Object.h:1008`); projectiles
  and inert objects enter no area (`Object.cpp:2434-2438`). The "?" help says both.
- An effect that is not a weapon (a pure FX, a fire field that burns by its own update) raises no `weapon.did_deal_damage`.
  The "?" help says it; phase 0 lists which special powers of Zero Hour land through weapons.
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
| `object.stop(object)` | the object's AI goes idle (`aiIdle(CMD_FROM_SCRIPT)`), as `NAMED_STOP` (`Scripts.h:405`) | 1 |
| `object.move_to(object, position)` | the object's AI: a move to the point, as `MOVE_NAMED_UNIT_TO` does for a waypoint (`ScriptActions::doNamedMoveToWaypoint`, `:408`) | 1 |
| `object.damage(object, amount, damage_type, source)` | `Object::attemptDamage` with that amount and damage type, `DEATH_NORMAL`, the source as the damage's source (so a death by it is the source's kill); `amount` 1 .. a range in the table; nothing for an object that does not resolve or is dead | 1 |
| `sound.play_at(object, audio_event)` | nothing of the logic: `TheAudio->addAudioEvent` of a copy of the event at the object's position, as the engine plays a death sound; client output | 1 |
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
- Engine, not trigger functions: the `SWALLOWED` death type and its rule (4.2, 4.3), the sounds-only FXList mode (4.2),
  map-carried art (8).

### 6.6 Choosing a target, and the creature's triggers

**(owner, 21/12)** The target rules, written out:

1. **Candidates**: every object inside the desert area that is of a playable side, of KindOf `INFANTRY` or `VEHICLE`,
   alive and not an airborne target (a landed helicopter is a candidate, a flying one is not). Nothing has to linger. Besides
   them, at most one **noise point**: the latest shot fired from the sand or blast landed in it (6.1), "as if a unit had
   appeared there for a moment": it is a candidate once, and is forgotten if it is not taken within `<by playtest>`
   seconds.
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
variable integer NoiseAt = 0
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
    if HasNoise and time.seconds() - NoiseAt > <by playtest> {
      set HasNoise = false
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
    set NoiseAt = time.seconds()
    trigger.run(trigger("Chooses"))
  }
}

trigger "Feels a blast" category "Desert creature" {
  // A bomb or a fire strike on the sand: once, as if a unit had appeared there.
  events {
    weapon.did_deal_damage(area("Desert"))
  }
  conditions {
    event.attacker() != Creature
  }
  actions {
    set Noise = event.position()
    set HasNoise = true
    set NoiseAt = time.seconds()
    trigger.run(trigger("Chooses"))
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
    if object.is_kind_of(event.object(), kind_of("VEHICLE")) {
      sound.play_at(event.object(), audio_event("CreatureCrunch"))
    }
    radar.create_event_for(object.controlling_player(event.object()), event.object(), radar_event_type("UNDER_ATTACK"))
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

- **Where things run.** The four events run when the engine raises them, inside logic code every client runs in the same
  order on the same state (movement, weapon fire, damage under `GameLogic::update`), like `object.did_die` (design 9.1).
  Resumed waits run in the END pass at a fixed place.
- **Order.** Loops walk object IDs ascending; suspended runs resume in suspension order; `trigger.run` runs at once,
  nested, in the order written. No hash maps, no pointer order (design 9.3). The near-loop's distance test is the partition manager's, the same
  float code weapons use (identical on every platform: what the replay CI checks).
- **Randomness.** `random` uses `GameLogicRandomValue` only. The `SWALLOWED` death voice takes the first module, not a
  random pick, so it draws nothing from the logic generator.
- **Arithmetic.** `fixed` follows the design's 9.2 table (Q16.16, trap and wrap); `distance` is an integer square root:
  no floats in the VM.
- **No client state in logic.** The death voice, the crunch (`sound.play_at`), the EVA line, `radar.create_event_for`
  and `object.set_model_condition` change only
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
- **Format versions.** The trigger text format goes to 2 with phase 1 (object, position and fixed variables, decimal
  literals, loops, `wait`, `trigger.run`). The END map format version is "the oldest END that can play the map"
  (`end_map::FormatVersionRule`, design 7.2): a map that needs a newer trigger format, a newer function, the `SWALLOWED`
  name in its INI or carried art (8) gets the next END map format number, so older builds show it as "needs a newer END"
  instead of failing at load. For that a function table entry gets the first map format that has it, and the rule takes
  the largest over what the map uses.
- **Multiplayer.** The creature's side, object and art are map data, the same on every client (the map's digest covers
  every table, design 7.3); the lobby already refuses another build (design 7.2).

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
  map's INI whose `Sounds` are the map's files (the vehicles' crunch, 4.2), and the `EvaEvent UNITSWALLOWED` line's
  sounds per faction (4.5).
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
  that `radar.create_event_for` shows on one player's radar only, what a position is, the `SWALLOWED` death type (no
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
- The new runtime error kind in the test play's error list (design 10.4).

### 9.3 Players (sides), object properties, map files

- The editor has no sides editing yet (only the new map writer writes sides). Needed, and general: add a side, its
  faction, its enemies and allies lists, its team; a **"Neutral hostile" preset** that makes a `FactionCivilian` side with
  every slot player as enemy (section 2), with a "?" that says why.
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
  - the owner is told `UNITSWALLOWED` for a swallowed unit and `UNITLOST` for a normal death (a `TEST_MAP` line of the EVA
    message the client was told to play), and `UNITLOST` when the map has no sound for the new line;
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
| 0. Spikes | Answers, no product code: the `FactionCivilian` side in a skirmish and a LAN game (2); the pathfinder and the hump (3.2); every die module class sorted into remains and bookkeeping (4.2); which special powers land through weapons (6.1); a map's `EvaEvent` (4.5); which INI blocks a map may define (3.6); IDs never reused (5.1); model conditions in Drawable's xfer (7) | a short note per answer in this file; every answer that shows a problem gets its general fix planned here |
| 1. Playable prototype on placeholder art | the `SWALLOWED` death type with its rule, riders and voice (4); the language (object, position and fixed variables, decimal literals, both loops, `wait`, `trigger.run`, `time.seconds`); the EVA line `UNITSWALLOWED` (4.5); stock sounds as placeholders for the crunch and the EVA line until phase 3; the functions of phase 1 (6); the creature as map INI over stock EA models and particles (a mound or rock model for the hump, a stock model for the surfaced body); its side; the triggers of 6.6; a first map with a desert area and a home waypoint; library and headless tests; the new replay | the owner plays it: everything on the sand draws it at once, shots and bombs too, it keeps its target, pauses and takes the nearest next, it swallows with no remains, the infantry's own voice or a vehicle's crunch, "unit swallowed" and the mark for the owner, buildings get grazed, a Humvee escapes, infantry does not, flying aircraft are never touched, it never leaves the desert |
| 2. The sequence | `model_condition` and `object.set_model_condition`, `random`; the creature stays up after the bite, dives, prowls | the owner's playtest of the sequence |
| 3. The art, inside the map | models, textures and sounds carried by the `.endmap` with their checkers and the editor's map files (8); the crunch and the `UNITSWALLOWED` lines as the map's sounds; the "Modular Driller" converted with OpenSAGE.BlenderPlugin and animated (crawl, rise, jaws, dive), sand particles, its sounds; SeismicSimulation as an optional client layer for the hump | "looks beautiful" by the owner's eye, checked with game screenshots before it is reported |

The map itself (the symmetric layout, the size and shape of the desert, the bases) is drawn in the editor alongside
phase 1; its numbers come from playtests.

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
| 18 | Announcer | "unit swallowed" instead of "unit lost" for the owner; the sound carried by the map | 4.5, 8 |

Left to confirm (small, my reading of the answers): a noise point (a shot or a blast) is one candidate like a unit, taken
once, kept until reached and forgotten if not taken soon; the radar mark's type (`UNDER_ATTACK` in the sketch) by eye.

By playtest, not questions: its speed, its weapon's range and surfacing time, the thinking pause, how long a noise point is
remembered and how close counts as reached, the target pick, the graze's reach and damage, the size and shape of the desert.
