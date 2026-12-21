# The sandworm map: engine features through content (plan)

Status: plan, 21/12/2026. No engine code yet. The map idea is the owner's of 20.12/2026; it sits in Later, after
Hormuz. Owner decisions are marked **(owner)**; everything else is a proposal to confirm. Engine line numbers are from
dev `62c45f71c`. The trigger system this builds on is `END-TRIGGERS-DESIGN.md` (called "the design" below; section
numbers like 9.10 are its sections).

## 1. Goal and the rule it follows

**(owner, 21/12)** The worm is a neutral-hostile unit whose behaviour comes from the map's triggers. It is not a one-off
engine module for one map: the engine gets general trigger functions and capabilities that any map can reuse, and the
worm itself is content (a model, animations, sounds, the map's INI and its triggers). This replaces the earlier
research's proposal of a dedicated `WormAIUpdate` module.

**(owner, 20.12)** The map:
- a symmetric tournament map, bases in the corners, a desert in the centre (1/3 to 1/2 of the map) that armies must
  cross, like the strait on Hormuz;
- a creature lives under the sand. It notices units that linger, crawls to them as a visible hump moving through the
  sand, surfaces (a transition animation), opens its mouth and swallows a ground unit with a death scream;
- it never touches aircraft. Fast vehicles (Humvee, Technical) outrun it; infantry and the Nuke Cannon do not. Players
  lure it on one flank and cross on the other;
- it must look beautiful; its design and its name must not be Dune's (no names, shapes or mechanics taken from it).

What is content and what is engine:

| Part | Content (data of the map or of END) | Engine (general, reusable) |
|---|---|---|
| The creature's object | an `Object` in INI: KindOf, body, locomotor, weapon, draw states, radar priority | nothing new |
| Its player | a side of the map (section 2.1) | nothing new; editor support for sides (8.3) |
| Under the sand, never air | KindOf flags and weapon flags (2.2, 2.3) | nothing new |
| Hump, surfacing, bite | `W3DModelDraw` condition states, `PreAttackDelay`, particle systems, FXList | nothing new |
| Noticing who lingers | the map's triggers | area events, object variables, keyed variables, a loop over the objects of an area, game time (4, 5) |
| Hunting, giving up, staying in the desert | the map's triggers | `object.attack`, `object.move_to_waypoint`, waypoints, `object_named` (5) |
| Swallowing | the map's triggers and an FXList | `object.will_fire_weapon`, `object.destroy` with a kill credit, `fx.play_at` (3, 5) |
| Resting, staged effects | the map's triggers | `wait`, model conditions, random (phase 2) |

## 2. The creature in the engine

### 2.1 Its player: a non-playable side of the map

Checked in the engine:
- In a multiplayer or skirmish game `SidesList::prepareForMP_or_Skirmish` (`Core/GameEngine/Source/Common/RTS/SidesList.cpp:470`)
  removes every side of the map **except the ones of `FactionCivilian`** (484-496). So a map's own extra player survives
  into a tournament game only as a `FactionCivilian` side.
- A side's `playerEnemies` (a list of player names) is applied by `PlayerList` at game start
  (`GeneralsMD/Code/GameEngine/Source/Common/RTS/PlayerList.cpp:191-199`); a name with no player is only logged ("unknown
  enemy"). The slot players are named `player0` .. `player7` (`GameLogic.cpp:1518`).
- `Player::isPlayableSide` is false for such a side, so it has no slot, no score screen line and no lobby entry, and
  `Object::scoreTheKill` counts no kill of its objects (`Object.cpp:2735-2741`).

Proposal: **a new side of the map, not the existing civilians**: for example `PlyrDesert` (name to choose with the
creature's name), faction `FactionCivilian`, `playerEnemies = player0 player1 player2 player3 player4 player5 player6
player7`, with one team holding the creature. Not `PlyrCivilian` itself: making the civilians the enemy of every player
would turn the map's civilian cars and buildings hostile too. Not the neutral player: it is everyone's NEUTRAL by
construction (`PlayerList.cpp:213-215`) and owns uncaptured tech buildings (design 13.3, item 5).

The relationship matters less than it looks: `object.attack` (5) uses a forced attack like EA's `NAMED_ATTACK_NAMED`
(`ScriptActions::doNamedAttack`, `aiForceAttackObject`, `ScriptActions.cpp:1029`), which needs no ENEMIES relationship.
The enemies list is still right: it is what the engine's other code asks (the kill bookkeeping in `scoreTheKill`, any
auto-acquire).

**Spike (phase 0):** the side with its team and pre-placed creature survives a 4-player skirmish and a LAN game; what
the engine's `AIPlayer` of a `FactionCivilian` computer player does with its units on its own (nothing is expected).

### 2.2 Under the sand: not selectable, not attackable, not in the way

All content, no engine change:
- **Not attackable**: KindOf `UNATTACKABLE`: `WeaponSet::getAbleToAttackSpecificObject` refuses such a victim for
  every attacker and every command (`WeaponSet.cpp:487-489`), the AI never picks it.
- **Not selectable**: KindOf `NO_SELECT` (`Object::isSelectable`, `Object.cpp:2846-2858`; compiled in because END builds
  have `RETAIL_COMPATIBLE_CRC` 0, `BaseDefines.h:22`).
- **Not hurt by splash** (a nuke over the desert): a body that takes no damage (an armor of 0 % for every damage type,
  or an indestructible body), until the owner decides whether it can be hurt (open question 2).
- **Not on the radar**: `RadarPriority = NOT_ON_RADAR`.
- **Not in the way**: no collisions with the units it passes under (KindOf `NO_COLLIDE`). **Spike (phase 0):** whether
  the pathfinder still reserves cells for it (`TheAI->pathfinder()->updatePos`, `Object.cpp:2452`), so units would walk
  around an invisible creature; if so, the fix is general (a KindOf the pathfinder skips), not worm code.

If the owner wants it **attackable while surfaced** (open question 2), the creature's status must change with its state.
The engine's tool for "temporarily not a target, not selectable" is `OBJECT_STATUS_MASKED` (`ObjectStatusTypes.h:65`;
refused as a victim at `WeaponSet.cpp:482`; the hijacker inside a vehicle and hidden mines use it,
`ConvertToHijackedVehicleCrateCollide.cpp:225`, `MinefieldBehavior.cpp:317`). Then the creature is not KindOf
`UNATTACKABLE`, and the triggers set and clear `MASKED` and `UNSELECTABLE` with `object.set_status` (phase 3, only then).

### 2.3 It never attacks aircraft: two locks

1. **The weapon** (content): `AntiGround = Yes`, `AntiAirborneVehicle = No`, `AntiAirborneInfantry = No`,
   `AntiParachute = No`, no anti-missile flags. The engine refuses an attack its weapon cannot make, so it cannot bite a
   flying aircraft or a paratrooper whatever the triggers do.
2. **The triggers** never pick an object of KindOf `AIRCRAFT` (also a helicopter that has landed in the desert, which
   lock 1 alone would allow; open question 12).

### 2.4 The hump, the surfacing, the bite: the weapon's own timing

The engine already sequences an attack with states the draw module shows:
- moving under the sand: condition state `MOVING`: the hump model (a crawling mound) with its particle systems (sand
  sprays) on bones;
- still: `DefaultConditionState`: nothing above the sand, or a faint ripple;
- surfacing and opening the mouth: the weapon's `PreAttackDelay` (with `PreAttackType = PER_SHOT`), during which the
  object has `PREATTACK_A`: the transition animation;
- the bite: `FIRING_A` (and the weapon's `FireFX`);
- the dive back: `BETWEEN_FIRING_SHOTS_A` / `RELOADING_A` while the weapon reloads, or a model condition the triggers
  set (phase 2).

So "crawls, surfaces, opens its mouth, bites" is one forced attack of the creature's weapon, and the timings are the
weapon's INI values (by playtest). EA's terrain deformation `SeismicSimulation` (`TerrainVisual.h`, used by
`BunkerBusterBehavior`, disabled in the stock game) is an optional client-only layer for the hump in phase 3; the logic
never reads it.

**Spike (phase 0):** a weapon whose damage the AI estimates as zero is never used: `WeaponSet` requires
`estimateWeaponDamage(...) != 0` before it agrees to an attack (`WeaponSet.cpp:731`, `:883`). The bite weapon therefore
deals some real damage of a type ground units take; the swallow (3) happens before that damage lands, and the damaged
object is effectively dead by then, so the damage does nothing (`ActiveBody::attemptDamage` returns for an effectively
dead object, `ActiveBody.cpp:311`). The spike confirms the order on a real attack.

### 2.5 Movement and staying in the desert

- Speed and turning are its `Locomotor` (content, by playtest). That is what makes a Humvee or a Technical outrun it and
  infantry or a Nuke Cannon not.
- It lives under the sand: its triggers only send it to targets inside the desert area and to waypoints inside it, give
  up a target that leaves the desert, and send it home when it leaves the area itself (6). A desert of a convex shape
  keeps its paths inside; a concave one may let a path cut a corner (the "leaves the area" rule then brings it back).

### 2.6 Its INI (sketch, every number by playtest)

In the map's INI layer (`map.ini` inside the `.endmap`), placeholder art in phase 1:

```
Object DesertCreature                    ; name to choose (open question 1)
  Draw = W3DModelDraw ModuleTag_Draw
    DefaultConditionState                ; under the sand, still
    ConditionState = MOVING              ; the hump
    ConditionState = PREATTACK_A         ; surfacing, the mouth opens
    ConditionState = FIRING_A            ; the bite
  End
  KindOf = UNATTACKABLE NO_SELECT NO_COLLIDE
  RadarPriority = NOT_ON_RADAR
  Body = ...                             ; takes no damage (2.2)
  WeaponSet  Weapon = PRIMARY DesertCreatureBite
  Behavior = AIUpdateInterface ...       ; AutoAcquireEnemiesWhenIdle = No: only the triggers choose
  Locomotor = SET_NORMAL DesertCreatureLocomotor
End
Weapon DesertCreatureBite                ; AntiGround only (2.3); PreAttackDelay, range: by playtest
FXList FX_DesertCreatureSwallow          ; the scream and a sand burst at the victim (3.4)
```

**Spike (phase 0):** which of these blocks the map's INI layer accepts as new definitions (`Object` and `Weapon` are used
by the shipyard map already; `Locomotor`, `FXList`, `ParticleSystem`, `AudioEvent` to check), and whether a map's sound
can be played at all before map-carried audio exists (phase 4).

## 3. The swallow

### 3.1 Why not a death type

A death type is the engine's way to pick how an object dies, and Zero Hour has spare ones (`EXTRA_2` .. `EXTRA_8`,
`death_type_names.h`). But the die modules of every unit choose by death type, and almost all of them take "every type
except a few". Checked in Zero Hour's INI:
- the Humvee: `SlowDeathBehavior` with `DeathTypes = ALL -CRUSHED -SPLATTED` (its wreck), `EjectPilotDie` with
  `ALL -CRUSHED -SPLATTED`; only `CRUSHED` / `SPLATTED` reach the `DestroyDie` that leaves nothing;
- the Ranger: `SlowDeathBehavior` `ALL -CRUSHED -SPLATTED -EXPLODED -BURNED -POISONED ...` (its fall animation and body),
  and a squashed body for `CRUSHED` / `SPLATTED`.

So a "swallowed" death type would leave a wreck, a body and an ejected pilot, unless the map rewrote the die modules of
every ground unit of every faction (and `ExtendModule` extends only draw modules, `ThingTemplate::parseExtendModule`,
`ThingTemplate.cpp:974-1006`). That is neither content nor general. A swallowed unit is not a unit that died where it
stood: it leaves the world.

### 3.2 `object.destroy(object, credit)`: leave the world, with the kill credited

A general action in the engine's words: the object is taken out of the world by `GameLogic::destroyObject` (what EA's
`NAMED_DELETE` does, `ScriptActions::doNamedDelete`, `ScriptActions.cpp:2271`), and when a credit object is given, the
kill is counted first as the engine counts a kill (`Object::scoreTheKill`, the call `ActiveBody` makes before a death).
In order:
1. nothing when the object does not resolve, is effectively dead or is DESTROYED (the rule for actions on objects,
   design 9.10);
2. when `credit` resolves: `credit->scoreTheKill(object)`: the victim's player counts a unit lost
   (`ScoreKeeper::addObjectLost`, called before the relationship test, `Object.cpp:2749-2751`); no playable side counts
   a kill, because the creature's player is not one;
3. `object->setEffectivelyDead(true)`: from now on it takes no damage (the bite's own damage, 2.4, does nothing) and the
   AI drops it as a target;
4. `TheGameLogic->destroyObject(object)`: `object.will_destroy` and `object.did_destroy` are raised (design 9.10), the
   destroy modules run, a container's riders are destroyed with it (`OpenContain::onDelete`, `OpenContain.cpp:911-919`;
   whether they are credited too is open question 5), and it is deleted at the end of the frame.

No die module runs: no wreck, no body, no pilot, no debris, no death OCL. `object.did_die` is **not** raised (`Object::onDie`
never runs): a map that counts deaths with `did_die` (Hormuz's tension) does not see swallowed units; one that wants them
listens to `object.did_destroy` with its own condition. That is the engine's truth (removal is not death), and the "?"
help says it.

### 3.3 The moment: `object.will_fire_weapon(objectType)`

The swallow must happen at the bite, after the surfacing. The engine's moment is `Object::fireCurrentWeapon(Object*
target)` (`Object.cpp:1408`): once the weapon is `READY_TO_FIRE`, it fires; the event is raised there, before
`Weapon::fireWeapon`, so the triggers act before the shot's damage. Its responses are `event.object()` (the shooter) and
`event.target()` (the victim). The bite trigger: when the creature will fire, swallow the target.

The event is filtered by the shooter's object type in the engine, before the virtual machine runs, because shots are
frequent: only shots of objects of that type (or of a type equivalent to it, `ThingTemplate::isEquivalentTo`, as the live
deposit table matches reskins) raise it. A shot at the ground (`fireCurrentWeapon(const Coord3D*)`) raises it with no
target.

### 3.4 The scream: an FXList, played by `fx.play_at`

`fx.play_at(object, fx_list("FX_DesertCreatureSwallow"))` plays an FXList at the object's position: a sound nugget (the
scream), particle systems (sand burst), a camera shake if wanted. FXLists are client output only (sounds, particles,
light, shake: `FXList::doFXPos`); the logic never reads them, as for the radar event (design 13.2), so every client plays
it in the same frame and nothing of it is in the logic CRC. The swallow trigger plays it before `object.destroy`, while
the victim still stands there. Whether the victim's own death voice is used instead of one scream is open question 6.

### 3.5 Kill credit and score

| Who | What the engine records |
|---|---|
| The victim's player | one unit lost (`addObjectLost`), as for any death by an enemy |
| The creature's player | the kill in its own score keeper; it is not a playable side, so nobody sees it |
| Every playable side | no kill: nobody "killed" a unit the desert ate |
| Experience | none (no damage dealt the kill) |

Recommended; to confirm (open question 6), together with whether the victim's owner gets an alert (EVA "unit lost", a
radar mark: `radar.create_event` exists, but it marks every player's radar).

## 4. The trigger language: what it needs

The design's version 1 has no loops, no waits, variables of integer, boolean and player only, no arrays (design 1, 6.4).
Noticing "who lingers" needs to remember something per object and to look at every object in the desert; that is the
smallest general set:

### 4.1 Object variables and `no_object()`

`variable object CreatureTarget = no_object()`. A value is an `ObjectID` (as `event.object()` already is, design 9.6); an
object that died or left resolves to "no object" and every function treats it so. IDs are not reused within a game
(`GameLogic` counts them up; to confirm in the spike), so a stale ID never names another object. Equality (`==`, `!=`)
on objects already type-checks (`check_pass.cpp:741-747`). Saved as the ID (the game's save keeps IDs).

### 4.2 Keyed variables: `variable integer EnteredDesertAt[object] = 0`

A user variable with a key, WC3's "unit custom value" or hashtable, here typed: one integer per object, the initial
value for every object never written. The syntax the design reserved for user arrays (6.2, 6.5), with a key type instead
of a size. Version 1 refuses it; the new format version accepts keys of type `object` only (others later, when a map
needs them).
- Storage in the process: per keyed variable an ordered map from `ObjectID` to value (sorted by ID: no hash order, design
  9.3); an entry equal to the initial value is not stored.
- An entry is removed when its object is destroyed (`raiseObjectDidDestroy` tells the process always, not only when a
  trigger listens), so the map never grows with dead objects.
- Read with no stored entry: the initial value. A key that does not resolve: the initial value; a write to it does
  nothing.

### 4.3 `for each object in <area> { ... }` and `loop.object()`

WC3's "Pick every unit in region and do actions". The design kept room for it (6.4: a body of actions like
`IfThenElse`, jumps the VM has, a hidden per-run register):
- `for each object in area("Desert") {` .. `}`: the body runs once per object whose position is inside the area by the
  rule of `area.contains` (the position cut to integers, `PolygonTrigger::pointInTrigger`), that is not effectively dead
  and not DESTROYED, in **object ID order**. The list is taken when the loop starts; an object made during the loop is not
  visited, one destroyed during it is skipped when its turn comes.
- `loop.object()` is the object of the current turn; the checker allows it only inside a `for each` body (as it allows
  `event.object()` only under an event that gives it, design 5.4).
- First version: no `for each` inside another one, no `wait` inside a body (both checker errors, "not in format version
  N"), so a loop never has to be saved.
- The instruction budget (design 9.5) counts every turn; a desert full of objects stays far below it.
- The VM asks the engine for the list through a new `EngineFunctions` method (`objectsInArea(area)`), mocked in tests.

### 4.4 Game time: `time.seconds()`

The game time in whole seconds (the logic frame / `LOGICFRAMES_PER_SECOND`, truncated), computed by the library from
the frame it already counts for `time.every`. Enough for "has been in the desert for N seconds" and "rests until".

### 4.5 `wait(milliseconds)` (phase 2)

The first version of the creature needs no wait: "rests until" is a variable compared with `time.seconds()`. But the
sequence reads much better with waits ("swallow; wait; dive; wait; hunt again"), and phase 2's staged effects (the
creature stays up a moment after the bite, a dive state, a scream that follows the bite) want them. The design kept the
room (6.4: the interpreter never recurses on the C++ stack, a run's state is a plain struct).
- `wait(n)` is an action statement (`wait` is already a reserved word, design 6.5). `n` is an integer expression of
  milliseconds, evaluated at the wait; frames = n * 30 / 1000 rounded up, at least 1; `n <= 0` is the runtime error
  `out_of_range`. Milliseconds rather than seconds because animations are shorter than a second; the language has no
  fractions yet. (A tentative choice, open question 10.)
- The run is suspended at the statement boundary. At a statement boundary no register holds anything (a statement
  starts at register 0, design 9.9), so a suspended run is only: the trigger, the place after the wait (instruction and
  line path), the frame to resume at and the event responses of the run (`event.object()` and the others, as IDs and
  enumerators). Nothing else.
- Resumed in the END trigger pass (design 9.1) of its frame, after map.init and the periodic triggers, in the order the
  runs were suspended. A run suspended inside an engine event resumes in the pass, no longer inside the engine code
  that raised it (as in WC3). An event response whose object is gone answers "no object".
- A trigger may have several suspended runs (each event starts its own). Turning a trigger off (`trigger.enable`) stops
  new runs, not suspended ones. A fixed technical limit on suspended runs per map (like the instruction budget, a value
  for the implementation, not a balance number); a run that would exceed it fails with a new runtime error kind
  `too_many_waits`.
- Not allowed in a `for each` body (4.3) in this version.

## 5. The new functions

In the design's text syntax. Kind: event, call (returns a value), action, statement. "Phase" is when it is needed (10).
Every entry is appended at the end of the function table (the `FunctionId` is the index, design 11.1); every engine term
gets its "?" help (design 12.6).

### 5.1 Events

| Signature | Responses | Raised in (engine data read) | Phase |
|---|---|---|---|
| `object.did_enter_area(area)` | `event.object()`, `event.area()` | `Object::setTriggerAreaFlagsForChangeInPosition` (`Object.cpp:2432`), when it sets an area's `entered` flag in the object's `m_triggerInfo` (the engine's own per-object area tracking, which EA's "team entered area" conditions read) | 1 |
| `object.did_exit_area(area)` | `event.object()`, `event.area()` | the same function, when it sets `exited` | 1 |
| `object.will_fire_weapon(objectType)` | `event.object()` (shooter), `event.target()` (victim, or no object for a shot at the ground) | `Object::fireCurrentWeapon` (`Object.cpp:1408`, `:1433`), inside the `READY_TO_FIRE` branch, before `Weapon::fireWeapon` | 1 |

Rules for all three:
- The parameter is a constant (like `time.every`'s seconds): `area("Desert")`, `object_type("DesertCreature")`; the engine
  raises the event only for that area or that type (and its equivalents), and only when a trigger of the map listens to
  it, as for `object.did_take_damage` (design 13.4).
- The engine tracks at most 5 areas an object is inside at once (`MAX_TRIGGER_AREA_INFOS`, `Object.h:1008`; a sixth gives
  EA's "Too many nested trigger areas" warning); the "?" help says it. Projectiles and inert objects enter no area
  (`Object.cpp:2434-2438`).
- **Not raised during the map load**: the map's objects are created after `link()` (`GameLogic.cpp:1645` vs `:1854`), and
  placing them sets their area flags. The area events are raised only once the first pass (map.init) has run; a map
  initializes what is already in its desert with a `for each` loop at map.init (6). Not raised while a save game loads
  (as every object event, design 9.10).
- Nesting: an action inside these triggers may raise other events (`object.destroy` raises `will_destroy` /
  `did_destroy`); the limit of 8 runs and `event_depth` apply (design 9.1).

### 5.2 Calls (values)

| Signature | Returns | Engine data | Phase |
|---|---|---|---|
| `event.area()` | area | the area of the event (response) | 1 |
| `event.target()` | object | the victim of the shot (response) | 1 |
| `loop.object()` | object | the current turn of `for each` (4.3) | 1 |
| `no_object()` | object | constant: the ID that names no object | 1 |
| `object_named(name)` | object | the map object with that name (WorldBuilder's object name, the map object's `objectName`; at run time through the engine's named objects, `ScriptEngine::getUnitNamed`, because the objects do not exist yet at link); no object when there is none or it is gone. `name` is a constant checked against the map's named objects (a new `NameKind`) | 1 |
| `object.is_alive(object)` | boolean | resolves, not effectively dead, not DESTROYED | 1 |
| `time.seconds()` | integer | the logic frame / 30 (the library, 4.4) | 1 |
| `waypoint(name)` | waypoint (new type) | constant: a waypoint of the map, linked once per load by walking `TerrainLogic`'s waypoints by name (no name key made, design 9.9) | 1 |
| `fx_list(name)` | fx_list (new type) | constant: an FXList of the game's or the map's INI, linked once per load, found without making a name key | 1 |
| `model_condition(name)` | model_condition (new type) | constant: a `ModelConditionFlags` name (`USER_1`, ...), a library copy of the engine's names checked at load like `kind_of` (design 9.10) | 2 |
| `random(low, high)` | integer | `GameLogicRandomValue(low, high)` (the logic generator only, design 9.3); `low > high` is `out_of_range` | 2 |

### 5.3 Actions

| Signature | Engine data written | Phase |
|---|---|---|
| `object.attack(object, target)` | the object's AI: `leaveGroup`, `chooseLocomotorSet(LOCOMOTORSET_NORMAL)`, `aiForceAttackObject(target, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT)`, as `NAMED_ATTACK_NAMED` (`ScriptActions.cpp:1011-1031`). Nothing when either does not resolve, is dead, or the object has no AI | 1 |
| `object.move_to_waypoint(object, waypoint)` | the object's AI: a move to the waypoint's location, as `MOVE_NAMED_UNIT_TO` (`ScriptActions::doNamedMoveToWaypoint`, `:408`) | 1 |
| `object.destroy(object, credit)` | the score keepers (`scoreTheKill`), the object's effectively-dead state, `GameLogic::destroyObject` (3.2); `credit` may be `no_object()`: then no score | 1 |
| `fx.play_at(object, fx_list)` | nothing of the logic: `FXList::doFXPos` at the object's position, client output (3.4) | 1 |
| `object.set_model_condition(object, model_condition, on)` | the drawable's model condition flags, as END's `NAMED_SET_MODEL_CONDITION` (`ScriptActions.cpp:3894-3935`); look only, outside the logic CRC | 2 |
| `object.set_status(object, object_status, on)` | `Object::setStatus` / `clearStatus` for a short list the checker allows (`MASKED`, `UNSELECTABLE`, `NO_COLLISIONS`); the other statuses are the engine's own bookkeeping and are refused | 3, only if open question 2 wants it |

### 5.4 Statements and declarations

| Form | Meaning | Phase |
|---|---|---|
| `variable object X = no_object()` | an object variable (4.1) | 1 |
| `variable integer X[object] = 0` | a keyed variable (4.2); `X[o]` reads and `set X[o] = e` writes | 1 |
| `for each object in <area> { <actions> }` | the loop (4.3) | 1 |
| `wait(<milliseconds>)` | suspend the run (4.5) | 2 |

Grammar additions to the design's 6.2:

```
variable   = "variable" type NAME [ "[" type "]" ] "=" expr
action     = call | "set" varref "=" expr | if | foreach | wait
foreach    = "for" "each" "object" "in" expr "{" { action | comment } "}"
wait       = "wait" "(" expr ")"
```

The editor's line paths gain `actions/<n>/body/<m>` for a loop's body (like `then` / `else`, design 12.5).

### 5.5 Library and VM changes behind them

- New instructions (one header each, design 9.9): iterate the objects of an area (start, next, end, with the hidden list
  in the run), load the turn's object, load and store a keyed variable, suspend (phase 2).
- `EngineFunctions` gains `objectsInArea`; `ValueType` gains `waypoint`, `fxList`, `modelCondition`; `Responses` gains
  `area`, `target`; `RuntimeErrorKind` gains `too_many_waits` (phase 2).
- `virtualMachineVersion` 5 for phase 1, 6 for phase 2 (the rules change, so the program's hash changes; saves are
  restored by name, design 9.12).

## 6. The creature's triggers (a sketch in the text form)

What the map's set could look like with phase 1's functions. `<by playtest>` marks every number; it is not valid syntax
on purpose.

```
etg 2

category "Desert creature"

variable object Creature = no_object()
variable object CreatureTarget = no_object()
variable integer ChaseStartedAt = 0
variable integer RestsUntil = 0
variable integer EnteredDesertAt[object] = 0
variable object Longest = no_object()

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
    // The target got away, or the creature itself crossed the edge: home, under the sand.
    if event.object() == CreatureTarget or event.object() == Creature {
      set CreatureTarget = no_object()
      object.move_to_waypoint(Creature, waypoint("Creature home"))
    }
  }
}

trigger "Notices who lingers" category "Desert creature" {
  events {
    time.every(1)
  }
  conditions {
    object.is_alive(Creature)
    not object.is_alive(CreatureTarget)
    time.seconds() >= RestsUntil
  }
  actions {
    set Longest = no_object()
    for each object in area("Desert") {
      if (object.is_kind_of(loop.object(), kind_of("INFANTRY")) or object.is_kind_of(loop.object(), kind_of("VEHICLE"))) and not object.is_kind_of(loop.object(), kind_of("AIRCRAFT")) and player.is_playable_side(object.controlling_player(loop.object())) and EnteredDesertAt[loop.object()] > 0 and time.seconds() - EnteredDesertAt[loop.object()] >= <by playtest> {
        if Longest == no_object() or EnteredDesertAt[loop.object()] < EnteredDesertAt[Longest] {
          set Longest = loop.object()
        }
      }
    }
    if Longest != no_object() {
      set CreatureTarget = Longest
      set ChaseStartedAt = time.seconds()
      object.attack(Creature, CreatureTarget)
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
    object.move_to_waypoint(Creature, waypoint("Creature home"))
  }
}

trigger "Swallows" category "Desert creature" {
  events {
    object.will_fire_weapon(object_type("DesertCreature"))
  }
  conditions {
    object.is_alive(event.target())
  }
  actions {
    fx.play_at(event.target(), fx_list("FX_DesertCreatureSwallow"))
    object.destroy(event.target(), event.object())
    set CreatureTarget = no_object()
    set RestsUntil = time.seconds() + <by playtest>
  }
}
```

Phase 2 turns "Swallows" into a sequence with `wait` and model conditions (stay up, dive, rest, prowl between home
waypoints with `random`), and lets the creature wander instead of waiting at home. Several creatures (open question 3)
are the same set per creature, or a keyed variable by creature once the language has loops over objects of a type.

## 7. Determinism, replays, save games, versions

Following the design's rules (9, 7.8, 9.12, 9.13):

- **Where things run.** The area events and `will_fire_weapon` run when the engine raises them, inside logic code every
  client runs in the same order on the same state (object movement and weapon firing in the object updates under
  `GameLogic::update`), like `object.did_die` (design 9.1). Resumed waits run in the END pass at a fixed place.
- **Order.** `for each` walks object IDs ascending; keyed variables are ordered by ID; suspended runs resume in
  suspension order. No hash maps, no pointer order (design 9.3).
- **Randomness.** `random` uses `GameLogicRandomValue` only, so it moves the logic random sequence only on maps that call
  it.
- **No client state in logic.** `fx.play_at` and `object.set_model_condition` change only what is drawn and heard; no
  logic reads FXLists or model condition flags (the END model-condition script action's own rule). `object_named`,
  `waypoint` and `fx_list` read map and INI data every client has (the map's digest is checked, design 7.3).
- **Logic CRC** (`MARKER:EndTriggers`, only for maps with END triggers, design 9.8): object variables are variables
  (already in it by place); keyed variable entries (by variable, then ID) and suspended runs (trigger, place, frame,
  responses) are added **only when there are any**, so the CRC of every existing replay, Hormuz's included, stays the
  same. The engine state the actions change (AI commands, statuses, score, destroyed objects) is in the engine's CRC
  already.
- **Replays.** `Tests/replays` must play unchanged (Cross-platform Replay Tests, no re-base). A new headless replay on a
  generated sandworm test map (like `macos_1p_hormuz_end_triggers.rep`, design 13.1) is added, so the replay CI checks the
  creature on Windows, macOS and Linux.
- **Save games** (`CHUNK_EndTriggers` version 4, records of named fields, design 9.13): an object variable is a
  `variable` record of type `object` (the type by its text name); new record kinds `keyed_value` (variable, key ID,
  value) and `suspended_run` (trigger name, the wait's line path, resume frame, responses by name). New kinds and fields
  need no new chunk version (design 9.13); an older build refuses a save that has them with its "holds END trigger data
  this version of END does not know" sentence. A suspended run restored into another program (another compiler) maps
  by trigger name and line path; a path the program no longer has refuses the save with the "does not fit" sentence. The
  engine side (the creature's AI state, its target, its statuses and model conditions) is kept by the engine's own xfer
  (AI and Drawable; to confirm for model conditions in the spike).
- **Format versions.** The trigger text format goes to 2 with phase 1 (object and keyed variables, `for each`) and 3 with
  phase 2 (`wait`); a higher version than a build knows is a format error (design 6.2). The END map format version is
  "the oldest END that can play the map" (`end_map::FormatVersionRule`, design 7.2): a map whose triggers need the new
  format or a new function gets the next END map format number, so older builds show it as "needs a newer END" instead
  of failing at the load's checker. For that a function table entry gets the first map format that has it, and the rule
  takes the largest over what the map uses.
- **Multiplayer.** The creature's side and objects are map data, the same on every client; the lobby already refuses
  another build (design 7.2), so every client has the same function table.

## 8. Editor

### 8.1 Function help and texts

- Every new entry has its category, name, phrase, hint, and for engine terms a "?" text in `engine_help_texts.h` (design
  12.6): where the moment is in the engine (`setTriggerAreaFlagsForChangeInPosition`, `fireCurrentWeapon`), the
  5-areas limit, that `object.destroy` runs no die module and raises no `did_die` (and what to listen to instead), that
  `object.attack` is a forced attack like `NAMED_ATTACK_NAMED`, what an FXList and a model condition are, that waypoints
  and object names come from the map.
- `valueTypeHelp` for `waypoint`, `fx_list`, `model_condition`.

### 8.2 Triggers tab (both clients)

- `for each object in {area}` as a block line with a child list, like `if` (indent, drag into and out of it, collapse);
  `loop.object()` offered in argument pickers only inside it.
- `wait {0} ms` as a line (phase 2).
- Argument pickers: waypoints (the map's list), object names (the map objects that have a name), FXLists (the game's and
  the map's INI), model conditions (the engine's names), all with their "?".
- Variables list: type `object`; keyed variables with their key type.
- The checker's new errors at their lines (`loop.object()` outside a loop, a loop inside a loop, a wait inside a loop, a
  non-constant event parameter, a key of another type).
- The new runtime error kind in the test play's error list (design 10.4).

### 8.3 Players (sides) and object names

- The editor has no sides editing yet (only the new map writer writes sides). Needed, and general: add a non-playable
  side (faction `FactionCivilian`), its enemies and allies lists, its team; with "?" saying why a map's own player must be
  of that faction to exist in a tournament game (2.1).
- Giving a placed object its name (`objectName`), if the editor does not have it yet.

### 8.4 Agent server

`GET /triggers/functions` lists the new entries with their help; `triggers.*` commands work with the new paths
(`body`); nothing else changes.

## 9. Tests

Per the owner's rules (`end-plans/agent-code-rules.md`, 20.12):

- **Library** (`Editor/core/tests`, Catch2, the three CI platforms): one `TEST_CASE` per function of the class under
  test, the first string the class, the tag the function, a `SECTION` per branch, `GENERATE` for variants:
  - `TEST_CASE("Parser", "[parse]")`: for each, wait, keyed variable, object variable; refused forms per format version;
  - `TEST_CASE("Printer", "[print]")`: canonical text of the new forms; byte-exact round trips;
  - `TEST_CASE("Checker", "[check]")`: every new error (4.3, 4.5, 5.1, 8.2);
  - `TEST_CASE("Compiler", "[compile]")`: the new instructions; the bytecode hash equal on the three platforms (design 9.4);
  - `TEST_CASE("VirtualMachine", "[raiseEvent]")`, `"[runPass]"`, `"[resumeSuspendedRuns]"`, `"[forgetObject]"`: loop
    order by ID and the snapshot rule, keyed reads of missing entries, entries dropped on destroy, waits resumed in order,
    `too_many_waits`, event responses of a gone object;
  - `TEST_CASE("ProcessMapper", "[restore]")` and the records codec: `keyed_value` and `suspended_run` round trips, a
    run whose path is gone refused, an older save without them loads with the new game's values (design 9.13).
- **Mocks**: the new tests use `EngineFunctionsMock` built by the 20.12 rule: one struct per method (`LinkCall`,
  `CallCall`, `ReadPredefinedVariableCall`, `WritePredefinedVariableCall`, `ObjectsInAreaCall`) with the arguments by
  value and a defaulted `operator==`, `using Call = std::variant<...>`, a public `std::vector<Call> calls`, return values
  in public fields; every test asserts the whole call list. Moving the existing `MockEngine` of
  `end_triggers_machine_tests.cpp` to it is its own small PR, not part of these.
- **Engine glue** (`EndTriggerFunctions` uses the engine's singletons, so it is tested in the game): headless
  `-testMap` games on a test map generated at run time (like `HormuzTest`, design 13.1) with a desert area, the creature on
  placeholder art and scripted units, `TEST_MAP` lines checked by a `run-sandworm-map-tests-macos.sh`:
  - an infantry unit that stays is swallowed: `will_destroy` / `did_destroy` without `did_die`, no new object of a wreck
    or body type, its player's units lost + 1, nobody's kills + 1;
  - a fast vehicle that drives across is not caught (with the playtest's speeds);
  - an aircraft over the desert and one landed in it are never targeted;
  - a target that leaves the desert ends the chase; the creature that crosses the edge goes home;
  - objects placed in the desert at the load raise no area event; map.init sees them in the loop;
  - a save in the middle of a chase (and, in phase 2, during a wait) loads and goes on with the same trigger state;
  - a replay of the test map recorded headless and added to `Tests/replays/` (7).
- **Every playtest bug gets a test** that fails before the fix and passes after.
- **Existing suites unchanged**: Cross-platform Replay Tests, `run-end-trigger-tests-macos.sh`,
  `run-hormuz-map-tests-macos.sh`, the save migration tests.

## 10. Phases

| Phase | Content | Done when |
|---|---|---|
| 0. Spikes | Answers, no product code: the `FactionCivilian` side in a skirmish and a LAN game (2.1); the pathfinder and an invisible creature (2.2); a forced attack with the bite weapon, the order "swallow, then damage" and no wreck (2.4, 3); which INI blocks a map may define (2.6); IDs never reused (4.1); model conditions in Drawable's xfer (7) | a short note per answer in this file; every answer that shows a problem gets its general fix planned here |
| 1. Playable prototype on placeholder art | the language (object and keyed variables, `for each`, `time.seconds`), the functions of phase 1 (5), the creature as map INI over stock EA models and particles (a mound or rock model for the hump, a stock model for the surfaced body), its side, the triggers of section 6, a first version of the map with a desert area and home waypoints; library and headless tests, the new replay | the owner plays it: the creature notices, chases, swallows; a Humvee escapes, infantry does not; aircraft are never touched |
| 2. The sequence | `wait`, `model_condition` and `object.set_model_condition`, `random`; the creature stays up, dives, rests, prowls | the owner's playtest of the sequence |
| 3. The art | the creature's own look and name (not Dune's, open question 1): model, hump, surfacing, bite and dive animations, sand particles, sounds; the candidate CC-BY model "Modular Driller" by Rainbow_Slakot (credit as its licence requires) or our own design, converted to W3D with OpenSAGE.BlenderPlugin; SeismicSimulation as an optional client layer for the hump; `object.set_status` only if open question 2 wants it | "looks beautiful" by the owner's eye, checked with game screenshots before it is reported |
| 4. Art inside the map (optional) | today a map carries only animation clips (`art/w3d/<clip>.w3d`, design 7.2). Models, textures and sounds inside the `.endmap` are a general map format feature with checkers for untrusted bytes (the W3D loader trusts its input); until then the creature's art ships in END's own data | the owner decides whether it is needed (open question 9) |

The map itself (the symmetric layout, the size of the desert, where the bases are) is drawn in the editor alongside
phase 1; its numbers come from playtests.

## 11. Open questions for the owner

1. **Name and look**: a machine (the "driller" model) or a creature of our own? The name (not Dune's).
2. **Can players fight it?** Untouchable always (the prototype), or attackable while surfaced; can it be hurt, driven
   off, killed; if killed, does it come back?
3. **How many**: one for the whole desert, one per flank, more?
4. **What it takes**: only units that linger (infantry and vehicles of the players), or also structures built in the
   desert? Can players build in the desert at all?
5. **A transport's passengers**: swallowed with it and counted as lost too (recommended), or not counted?
6. **Score and alerts**: a swallowed unit counts as lost for its owner and as nobody's kill (recommended, 3.5)? An alert
   for the owner (EVA "unit lost", a radar mark)? One scream for everyone, or the victim's own death voice?
7. **Death counters of other rules**: a swallowed unit is not a death in the engine (`did_die` is not raised). Fine for
   this map?
8. **What it notices**: only lingering, as said, or later also something else (shots, noise)?
9. **Where the art lives**: in END's own data (simpler, safe), or inside the map file (a bigger general feature, phase 4)?
10. **`wait` in milliseconds** (tentative, 4.5), or seconds?
11. **It never leaves the desert**: it stops at the edge and goes home (as planned), right?
12. **Landed aircraft**: "never touches aircraft" also for a helicopter standing in the desert (planned: never any
    aircraft)?
13. **Seen by whom**: the hump visible to every player who sees that spot (as planned), never on the radar?

Not questions but by playtest: its speed, its weapon's range and surfacing time, how long a unit must linger, how long it
chases, how long it rests, the size and shape of the desert.
