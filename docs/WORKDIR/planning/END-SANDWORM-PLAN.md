# The sandworm map: engine features through content (plan)

Status: plan, 21/12/2026, revised the same day with the owner's answers to its open questions (section 12). No engine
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
- it is drawn to ground vehicles moving or standing on the sand, to units that linger there, to weapon fire on the sand,
  and once to every bomb or fire strike that lands in the sand, as if a unit had appeared there for a moment;
- it crawls to them as a visible hump moving through the sand, surfaces (a transition animation), opens its mouth and
  swallows a ground unit, which dies with its own normal death voice and leaves nothing behind;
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
| What draws it | the map's triggers | area events, a fire event, a damage-landed event, positions, object and keyed variables, loops, game time (5, 6) |
| Hunting, turning back | the map's triggers | `object.attack`, `object.move_to`, `object.position` (6) |
| Swallowing | the creature's weapon (`DeathType = SWALLOWED`) | a new death type that leaves no remains (4) |
| Grazing buildings | the map's triggers | a loop around an object, `object.is_moving`, `object.damage` (6) |
| The owner's alert | the map's triggers | `radar.create_event_for` (4.5) |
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
- the bite: `FIRING_A`, the weapon's `FireFX` and `FireSound` (the bite's crunch, the creature's own sound);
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
  death line; a unit whose normal death has no voice is silent apart from the creature's own bite sound (3.4). Client
  output only, like every FXList.

Everything else of a death stays as it is: `object.did_die` with `event.death_type() == death_type("SWALLOWED")` and
`event.killer()` (the creature), the kill scored (the victim's player loses a unit), EVA "unit lost" and the space bar
place for its owner, the team's death notice.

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

### 4.5 The owner's alert: "unit lost" plus a radar mark

- "Unit lost" comes from `onDie` already (4.1).
- **A radar mark only on its owner's radar**: a new action `radar.create_event_for(player, object, radar_event_type)`.
  The existing `radar.create_event` (design 13.2) marks every player's radar; the new one creates the event only on the
  client whose local player is that player. Radar events are client display (`Radar::crc` is empty, no logic reads
  them, they are saved by `Radar::xfer`), so a mark one client shows and the others do not changes nothing of the game.
  The map's trigger on `object.did_die` with a `SWALLOWED` death and the creature as killer makes it (6.6); the event type
  is the map's choice (`UNDER_ATTACK` reads as an alarm; by eye).

## 5. The trigger language: what it needs

The design's version 1 has no loops, no waits, variables of integer, boolean and player only, no arrays (design 1, 6.4).
Remembering things per object, looking at every object in the desert and around the creature, and remembering a point
need the following general parts.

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

### 5.2 Keyed variables: `variable integer EnteredDesertAt[object] = 0`

A user variable with a key, WC3's "unit custom value" or hashtable, typed: one integer per object, the initial value for
every object never written. The syntax the design reserved for user arrays (6.2, 6.5), with a key type instead of a
size; keys of type `object` only for now.
- Storage in the process: per keyed variable an ordered map from `ObjectID` to value (sorted by ID: no hash order, design
  9.3); an entry equal to the initial value is not stored.
- An entry is removed when its object is destroyed (`raiseObjectDidDestroy` tells the process always, not only when a
  trigger listens).
- Read with no entry, or with a key that does not resolve: the initial value; a write to a key that does not resolve does
  nothing.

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

### 5.5 `wait(milliseconds)` (phase 2)

Unchanged by the owner's answers (the coordinator explains it to him). The first version needs no wait ("rests until" is
a variable compared with `time.seconds()`); phase 2's staged effects want one, and the design kept the room (6.4).
- `wait(n)` is an action statement (`wait` is already a reserved word, design 6.5). `n` is an integer expression of
  milliseconds, evaluated at the wait; frames = n * 30 / 1000 rounded up, at least 1; `n <= 0` is the runtime error
  `out_of_range`. Milliseconds because animations are shorter than a second and the language has no fractions yet
  (tentative).
- The run is suspended at a statement boundary, where no register holds anything (a statement starts at register 0,
  design 9.9): a suspended run is the trigger, the place after the wait (instruction and line path), the frame to resume
  at and the run's event responses. Nothing else.
- Resumed in the END trigger pass (design 9.1) of its frame, after map.init and the periodic triggers, in suspension
  order; a run suspended inside an engine event resumes in the pass. A response whose object is gone answers "no object".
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
| `no_object()` | object | constant: the ID that names no object | 1 |
| `object_named(name)` | object | the map object with that name (WorldBuilder's object name, the map object's `objectName`; at run time through the engine's named objects, `ScriptEngine::getUnitNamed`, because objects do not exist yet at link); no object when there is none or it is gone. `name` is a constant checked against the map's named objects (a new `NameKind`) | 1 |
| `object.is_alive(object)` | boolean | resolves, not effectively dead, not DESTROYED | 1 |
| `object.is_moving(object)` | boolean | `AIUpdateInterface::isMoving()` (`AIUpdate.h:485`); false without an AI | 1 |
| `object.is_airborne(object)` | boolean | `Object::isAirborneTarget()` (`Object.h:222`): what anti-air weapons test; false for a landed helicopter | 1 |
| `object.position(object)` | position | the object's position cut to whole world units (the rule of `area.contains`) | 1 |
| `waypoint(name)` | position | constant: a waypoint of the map, linked once per load by walking `TerrainLogic`'s waypoints by name (no name key made, design 9.9) | 1 |
| `damage_type(name)` | damage_type (new type) | constant: a `DamageType` name (`CRUSH`, ...), a library copy of the engine's names checked at load like `kind_of` (design 9.10) | 1 |
| `time.seconds()` | integer | the logic frame / 30 (the library, 5.4) | 1 |
| `model_condition(name)` | model_condition (new type) | constant: a `ModelConditionFlags` name (`USER_1`, ...), checked like `kind_of` | 2 |
| `random(low, high)` | integer | `GameLogicRandomValue(low, high)` (the logic generator only, design 9.3); `low > high` is `out_of_range` | 2 |

### 6.3 Actions

| Signature | Engine data written | Phase |
|---|---|---|
| `object.attack(object, target)` | the object's AI: `leaveGroup`, `chooseLocomotorSet(LOCOMOTORSET_NORMAL)`, `aiForceAttackObject(target, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT)`, as `NAMED_ATTACK_NAMED` (`ScriptActions.cpp:1011-1031`). Nothing when either does not resolve, is dead, or the object has no AI | 1 |
| `object.move_to(object, position)` | the object's AI: a move to the point, as `MOVE_NAMED_UNIT_TO` does for a waypoint (`ScriptActions::doNamedMoveToWaypoint`, `:408`) | 1 |
| `object.damage(object, amount, damage_type, source)` | `Object::attemptDamage` with that amount and damage type, `DEATH_NORMAL`, the source as the damage's source (so a death by it is the source's kill); `amount` 1 .. a range in the table; nothing for an object that does not resolve or is dead | 1 |
| `radar.create_event_for(player, object, radar_event_type)` | `Radar::createEvent` at the object's position on the client whose local player is that player only; client display (4.5) | 1 |
| `object.set_model_condition(object, model_condition, on)` | the drawable's model condition flags, as END's `NAMED_SET_MODEL_CONDITION` (`ScriptActions.cpp:3894-3935`); look only, outside the logic CRC | 2 |

### 6.4 Statements and declarations

| Form | Meaning | Phase |
|---|---|---|
| `variable object X = no_object()`, `variable position P = waypoint("...")` | object and position variables (5.1) | 1 |
| `variable integer X[object] = 0` | a keyed variable (5.2); `X[o]` reads, `set X[o] = e` writes | 1 |
| `for each object in <area> { }`, `for each object near <object> within <integer> { }` | the loops (5.3) | 1 |
| `wait(<milliseconds>)` | suspend the run (5.5) | 2 |

Grammar additions to the design's 6.2:

```
variable   = "variable" type NAME [ "[" type "]" ] "=" expr
action     = call | "set" varref "=" expr | if | foreach | wait
foreach    = "for" "each" "object" ( "in" expr | "near" expr "within" expr ) "{" { action | comment } "}"
wait       = "wait" "(" expr ")"
```

`near` and `within` become reserved words. The editor's line paths gain `actions/<n>/body/<m>` (like `then` / `else`,
design 12.5).

### 6.5 Library, VM and engine changes behind them

- New instructions (one header each, design 9.9): iterate a loop's objects (start, next, end, the hidden list in the run),
  load the turn's object, load and store a keyed variable, suspend (phase 2).
- `EngineFunctions` gains `objectsInArea` and `objectsNear`; `ValueType` gains `position`, `damageType`, `modelCondition`;
  `Responses` gains `area`, `target`, `position`; `RuntimeErrorKind` gains `too_many_waits` (phase 2).
- `virtualMachineVersion` 5 for phase 1, 6 for phase 2 (the program's hash changes; saves are restored by name, design
  9.12).
- Engine, not trigger functions: the `SWALLOWED` death type and its rule (4.2, 4.3), the sounds-only FXList mode (4.2),
  map-carried art (8).

### 6.6 The creature's triggers (a sketch in the text form)

What the map's set could look like with phase 1's functions. `<by playtest>` marks every number; it is not valid syntax
on purpose. Vehicles draw it at once, moving or standing; other ground units after they linger (section 12, item 8).

```
etg 2

category "Desert creature"

variable object Creature = no_object()
variable object CreatureTarget = no_object()
variable integer ChaseStartedAt = 0
variable integer RestsUntil = 0
variable integer EnteredDesertAt[object] = 0
variable object Chosen = no_object()
variable position LastInside = waypoint("Creature home")
variable position Noise = waypoint("Creature home")
variable boolean HeardNoise = false

trigger "Wakes" category "Desert creature" {
  events {
    map.init()
  }
  actions {
    set Creature = object_named("Desert creature")
    // What stands in the desert at the start entered it now.
    for each object in area("Desert") {
      set EnteredDesertAt[loop.object()] = time.seconds()
    }
  }
}

trigger "Enters the desert" category "Desert creature" {
  events {
    object.did_enter_area(area("Desert"))
  }
  actions {
    set EnteredDesertAt[event.object()] = time.seconds()
  }
}

trigger "Leaves the desert" category "Desert creature" {
  events {
    object.did_exit_area(area("Desert"))
  }
  actions {
    set EnteredDesertAt[event.object()] = 0
    // The target got away, or the creature itself reached the edge: it turns back.
    if event.object() == CreatureTarget or event.object() == Creature {
      set CreatureTarget = no_object()
      object.move_to(Creature, LastInside)
    }
  }
}

trigger "Remembers where it was" category "Desert creature" {
  events {
    time.every(1)
  }
  conditions {
    area.contains(area("Desert"), Creature)
  }
  actions {
    set LastInside = object.position(Creature)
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
    set HeardNoise = true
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
    set HeardNoise = true
  }
}

trigger "Chooses" category "Desert creature" {
  events {
    time.every(1)
  }
  conditions {
    not object.is_alive(CreatureTarget)
    time.seconds() >= RestsUntil
  }
  actions {
    set Chosen = no_object()
    for each object in area("Desert") {
      if player.is_playable_side(object.controlling_player(loop.object())) and not object.is_airborne(loop.object()) and (object.is_kind_of(loop.object(), kind_of("VEHICLE")) or (object.is_kind_of(loop.object(), kind_of("INFANTRY")) and time.seconds() - EnteredDesertAt[loop.object()] >= <by playtest>)) {
        if Chosen == no_object() or EnteredDesertAt[loop.object()] < EnteredDesertAt[Chosen] {
          set Chosen = loop.object()
        }
      }
    }
    if Chosen != no_object() {
      set CreatureTarget = Chosen
      set ChaseStartedAt = time.seconds()
      set HeardNoise = false
      object.attack(Creature, CreatureTarget)
    } else {
      if HeardNoise {
        set HeardNoise = false
        object.move_to(Creature, Noise)
      }
    }
  }
}

trigger "Gives up" category "Desert creature" {
  events {
    time.every(1)
  }
  conditions {
    object.is_alive(CreatureTarget)
    time.seconds() - ChaseStartedAt >= <by playtest>
  }
  actions {
    set CreatureTarget = no_object()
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
    radar.create_event_for(object.controlling_player(event.object()), event.object(), radar_event_type("UNDER_ATTACK"))
    if event.object() == CreatureTarget {
      set CreatureTarget = no_object()
      set RestsUntil = time.seconds() + <by playtest>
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

The graze is an area damage along its path, once a second while it moves (the owner's second option). Its numbers (the
reach, the damage) are by playtest; the damage type is the map's choice (`CRUSH` is a guess to try). Buildings it grazes
to death die normally (their collapse, their hole), credited to the creature. The alternative of a second weapon fired
only while moving would need a new INI field (a "fire only while moving" for `FireWeaponUpdate`) and a damage that hurts
only structures, which a weapon's `RadiusDamageAffects` cannot say (it filters by relationship, not KindOf); the triggers
say both plainly.

Phase 2 turns the bite into a sequence with `wait` and model conditions (stays up a moment, dives, rests) and lets it
prowl between points with `random` when nothing draws it.

## 7. Determinism, replays, save games, versions

Following the design's rules (9, 7.8, 9.12, 9.13):

- **Where things run.** The four events run when the engine raises them, inside logic code every client runs in the same
  order on the same state (movement, weapon fire, damage under `GameLogic::update`), like `object.did_die` (design 9.1).
  Resumed waits run in the END pass at a fixed place.
- **Order.** Loops walk object IDs ascending; keyed variables are ordered by ID; suspended runs resume in suspension
  order. No hash maps, no pointer order (design 9.3). The near-loop's distance test is the partition manager's, the same
  float code weapons use (identical on every platform: what the replay CI checks).
- **Randomness.** `random` uses `GameLogicRandomValue` only. The `SWALLOWED` death voice takes the first module, not a
  random pick, so it draws nothing from the logic generator.
- **No client state in logic.** The death voice, `radar.create_event_for` and `object.set_model_condition` change only
  what one client draws or plays; no logic reads them. A per-player radar mark is like the local player's EVA line:
  client output. `object_named`, `waypoint`, `damage_type` read map and INI data every client has.
- **The new death type.** No existing data names `SWALLOWED` and `ALL` excludes it, so every existing game, map and mod
  dies exactly as before: no CRC change anywhere until a weapon uses it.
- **Logic CRC** (`MARKER:EndTriggers`, only for maps with END triggers, design 9.8): object and position variables are
  variables (already in it by place); keyed variable entries (by variable, then ID) and suspended runs are added only
  when there are any, so the CRC of every existing replay, Hormuz's included, stays the same. What the actions change
  (AI orders, damage, deaths, score) is in the engine's CRC already.
- **Replays.** `Tests/replays` must play unchanged (Cross-platform Replay Tests, no re-base). A new headless replay on a
  generated sandworm test map (like `macos_1p_hormuz_end_triggers.rep`, design 13.1) is added, so the replay CI checks the
  creature on Windows, macOS and Linux.
- **Save games** (`CHUNK_EndTriggers` version 4, records of named fields, design 9.13): object and position variables are
  `variable` records with their types' text names; new record kinds `keyed_value` (variable, key ID, value) and
  `suspended_run` (trigger name, the wait's line path, resume frame, responses by name). New kinds and fields need no new
  chunk version; an older build refuses such a save with its "holds END trigger data this version of END does not know"
  sentence. A suspended run restored into another program maps by trigger name and line path; a path that no longer
  exists refuses the save with the "does not fit" sentence. The engine side (the creature's AI state and target, its
  indestructible body, model conditions, a pending death) is kept by the engine's own xfer (to confirm for model
  conditions in the spike). A `SWALLOWED` death in flight is not a state: it happens within one frame.
- **Format versions.** The trigger text format goes to 2 with phase 1 (object, position and keyed variables, loops) and 3
  with phase 2 (`wait`). The END map format version is "the oldest END that can play the map"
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
  map's INI whose `Sounds` are the map's files.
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
- `wait {0} ms` as a line (phase 2).
- Argument pickers: waypoints (the map's list), object names (the map objects that have a name), damage types and model
  conditions (the engine's names), all with their "?".
- Variables list: types `object` and `position`; keyed variables with their key type.
- The checker's new errors at their lines (`loop.object()` outside a loop, a loop inside a loop, a wait inside a loop, a
  non-constant event parameter, a key of another type).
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
  - `TEST_CASE("Parser", "[parse]")`: both loops, wait, keyed, object and position variables; refused forms per format;
  - `TEST_CASE("Printer", "[print]")`: canonical text of the new forms, byte-exact round trips;
  - `TEST_CASE("Checker", "[check]")`: every new error (5.3, 5.5, 6.1, 9.2);
  - `TEST_CASE("Compiler", "[compile]")`: the new instructions; the bytecode hash equal on the three platforms (design 9.4);
  - `TEST_CASE("VirtualMachine", "[raiseEvent]")`, `"[runPass]"`, `"[resumeSuspendedRuns]"`, `"[forgetObject]"`: loop
    order by ID and the snapshot rule, keyed reads of missing entries, entries dropped on destroy, waits resumed in
    order, `too_many_waits`, responses of a gone object;
  - `TEST_CASE("ProcessMapper", "[restore]")` and the records codec: `keyed_value` and `suspended_run` round trips, a run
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
  - a building next to its path loses health only while it moves;
  - the creature takes no damage from anything, a nuke and a script kill included;
  - it turns back at the edge and drops a target that leaves the desert;
  - objects placed in the desert at load raise no area event; map.init sees them in its loop;
  - save in the middle of a chase (and, in phase 2, during a wait), load, the same trigger state and CRCs go on;
  - the map's carried model, textures and sounds load; damaged files of each kind are refused at load with the message;
  - a replay of the test map recorded headless and added to `Tests/replays/` (7).
- **Every playtest bug gets a test** that fails before the fix and passes after.
- **Existing suites unchanged**: Cross-platform Replay Tests, `run-end-trigger-tests-macos.sh`,
  `run-hormuz-map-tests-macos.sh`, the save migration tests.

## 11. Phases

| Phase | Content | Done when |
|---|---|---|
| 0. Spikes | Answers, no product code: the `FactionCivilian` side in a skirmish and a LAN game (2); the pathfinder and the hump (3.2); every die module class sorted into remains and bookkeeping (4.2); which special powers land through weapons (6.1); which INI blocks a map may define (3.6); IDs never reused (5.1); model conditions in Drawable's xfer (7) | a short note per answer in this file; every answer that shows a problem gets its general fix planned here |
| 1. Playable prototype on placeholder art | the `SWALLOWED` death type with its rule, riders and voice (4); the language (object, position and keyed variables, both loops, `time.seconds`); the functions of phase 1 (6); the creature as map INI over stock EA models and particles (a mound or rock model for the hump, a stock model for the surfaced body); its side; the triggers of 6.6; a first map with a desert area and a home waypoint; library and headless tests; the new replay | the owner plays it: vehicles and lingerers draw it, shots and bombs on the sand draw it, it swallows with no remains and the victim's own voice, "unit lost" and the mark for the owner, buildings get grazed, a Humvee escapes, infantry does not, flying aircraft are never touched, it never leaves the desert |
| 2. The sequence | `wait`, `model_condition` and `object.set_model_condition`, `random`; the creature stays up after the bite, dives, rests, prowls | the owner's playtest of the sequence |
| 3. The art, inside the map | models, textures and sounds carried by the `.endmap` with their checkers and the editor's map files (8); the "Modular Driller" converted with OpenSAGE.BlenderPlugin and animated (crawl, rise, jaws, dive), sand particles, its sounds; SeismicSimulation as an optional client layer for the hump | "looks beautiful" by the owner's eye, checked with game screenshots before it is reported |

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
| 8 | What draws it | ground vehicles moving or standing on the sand, units that linger, weapon fire on the sand, every bomb or fire strike landing in it (once) | 6.1, 6.6 |
| 9 | Where the art lives | inside the map file, on the main path | 8, 11 |
| 10 | `wait` in milliseconds | kept as is for now (the coordinator explains it to the owner) | 5.5 |
| 11 | Never leaves the desert | yes, it turns back at the edge | 3.5 |
| 12 | Landed helicopters | prey, like for a Scorpion; only flying aircraft are immune | 3.3 |
| 13 | Visibility | the hump to everyone who sees the spot, never on the radar | 3.2 |

Left to confirm (small, my reading of the answers):
- Item 8: I read "all ground vehicles moving or lingering" as vehicles drawing it at once, moving or still, and infantry
  after it lingers, as the first idea said. If infantry should draw it at once too, it is one condition in 6.6.
- Item 6: the radar mark's type (`UNDER_ATTACK` in the sketch) and whether a vehicle's swallow is silent apart from the
  creature's bite (a vehicle's normal death starts with no voice) are checked by ear and eye in the playtest.

By playtest, not questions: its speed, its weapon's range and surfacing time, how long a unit must linger, how long it
chases, how long it rests, the graze's reach and damage, the size and shape of the desert.
