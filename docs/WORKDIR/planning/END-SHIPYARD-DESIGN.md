# END: the tech shipyard and ships (design)

Status: design, 05/12/2026; **first version built 05/12/2026** (section 10: what was built, the placeholders, the
checks). Owner decisions are marked **(owner)**; everything else is a proposal or an open question for the owner. No
numbers here are decisions: stats, prices, build times and names come from playtests. Engine paths are from master
`435b6ca95`; INI facts are from Zero Hour's `INIZH.big` (`Data/INI/...`) and maps from `MapsZH.big`, read in place,
nothing copied into the repository.

First consumer: the "Strait of Hormuz" map (`END-TERRAIN-EDITOR-DESIGN.md`, the Hormuz row of the
phase table; `END-TRIGGERS-DESIGN.md` 13; `END-MAP-IDEAS.md`).

Contents:
1. The owner's decisions (05/12/2026)
2. What the game already has (facts)
3. The shipyard: proposal
4. The four ships: proposal
5. Computer players (open)
6. The look: candidates from existing models
7. Reference: Mental Omega's tech buildings
8. Later: a model editor in the END Editor
9. Open questions for the owner
10. The first version (05/12/2026): what was built (10.8: the computer players, 06/12/2026)

---

## 1. The owner's decisions (05/12/2026)

- **(owner)** Hormuz is a strait with two sides; nobody can reach the other side on foot.
- **(owner)** A **tech shipyard**: a tech building like the Oil Derrick, not part of any faction.
  It can be captured, captured back and destroyed.
- **(owner)** It is not a copy of the War Factory: a shipyard is its own building with its own look.
- **(owner)** It stands on land. Ships appear at its spawn point on the water: like Cossacks (a port
  on land with a spawn point; in Cossacks a buoy marks it, here a buoy is optional) and like
  Red Alert 2, where ships appear right next to the shipyard. The unit just appears there.
- **(owner)** Power: for USA and China the shipyard does not work while they lack power; for GLA it
  always works.
- **(owner)** Four ship types. Stats, prices and names are open, by playtest:
  1. **Transport**: the amphibious transport the game already has. Needs a Barracks.
  2. **Anti-air / gun boat**: the analog of Red Alert 2's Aegis cruiser (the owner's wording: "Red
     Scorpion / Aegis"). For example the PT boat with a machine gun that fires at both air and
     ground, like the first infantryman of the Infantry General or a Gatling cannon. Needs a War
     Factory.
  3. **Tank analog**: like Red Alert 2's Allied destroyer, it just fires forward. Needs a War
     Factory.
  4. **Artillery**: the analog of a dreadnought or an aircraft carrier; the battleship model exists.
     Needs the Strategy Center, the Palace or the Propaganda Center, like the units that only those
     buildings unlock.
- **(owner)** Losing the shipyard means you can't reach the enemy on foot. A GLA player without it
  has only, for example, the SCUD Storm left.
- **(owner)** Computer players must build boats: the map is a skirmish map first. How is open
  (section 5).
- **(owner)** Later and big: a model editor in the END Editor (section 8).
- **(owner)** Inspiration for the look: the Red Alert 2 mod Mental Omega. Its new tech buildings keep
  the style of the existing ones and develop the idea further (section 7).

### The owner's answers of 05/12/2026 (to section 9)

- **(owner)** Look: **A, the military naval yard** (two military dock piers into the water, the red gantry crane, the
  hangar behind, a guard tower, a searchlight), "for now, we'll see later".
- **(owner)** The ship spawn point has a marker in the **owner's player colour; grey when the shipyard is neutral**.
- **(owner)** GLA's "War Factory" is the Arms Dealer (and the other factions' War Factory), obviously.
- **(owner)** The artillery ship is the **battleship** (shorten it if needed).
- **(owner)** Losing or capturing the shipyard works like a factory: ships already built stay with whoever built them.
- **(owner)** **Two shipyards on each shore** (four in all).
- **(owner, correction)** A ship whose prerequisite is missing still has its button on the shipyard, but the button is
  **greyed out** (inactive), exactly like a hero's button without the tech building. The game's normal `Prerequisites`
  do that: no Barracks means the transport's button is disabled, not missing.

## 2. What the game already has (facts)

**No shipyard.** No object of any faction produces ships, and no player can build on water: the
placement check refuses a water cell like a cliff or an impassable one
(`GeneralsMD/Code/GameEngine/Source/Common/System/BuildAssistant.cpp:508`, `CELL_WATER`). This does
not stop a tech shipyard: the map places it, nobody builds it, and it stands on land anyway.

**Water units, all civilian, none buildable:**

| Object | Model | Moves on | Notes |
|---|---|---|---|
| `AmphibiousTransport` (`Object/CivilianUnit.ini`) | `AVAMPHIB` (hovercraft) | ground and water (`BasicAmphibiousLocomotor`) | `TransportContain`, 8 slots, no weapon |
| `CivilianVehiclePTBoat` (`CivilianUnit.ini`) | `AVPTBoat` | water (`BasicBoatLocomotor`) | weapon `PTBoatGun` |
| `CivilianVehicleFerry` (`CivilianUnit.ini`) | `CVFerry` | water | a transport |
| `BoatTugboat`, `BoatFishingTrowler`, `BoatAsianFishing` | `CVTUGBOAT`, `cvtrowler`, `cvjunk` | | props |

**Immobile big ships (campaign):** `AmericaVehicleBattleShip` and its variants (`Object/AmericaMiscUnit.ini`,
model `AVBattleSh`; also `avbattship` in `W3DZH.big`; `Locomotor = SET_NORMAL None`) and
`AmericaAircraftCarrier` (`Object/FactionBuilding.ini`, model `PSAirCarrier`, a structure).

**A moving battleship was done once:** EA's test map "Hovercraft" in `MapsZH.big` gives the battleship
a water locomotor in its `map.ini` (`BattleshipDemoLocomotor`, `SpeedBoatDemoLocomotor`, both
`Surfaces = WATER`). So ships need data, not engine code, to move.

**Harbour props:** `BoatDocks01` / `BoatDocks02` (`Object/CivilianBuilding.ini`, models `CBNBoatDoc`,
`CBNBoatDo2`: wooden piers), `DockCommercial` (`PMDock01`), `DockMilitaryStraight`, `...Clean`,
`...Corner`, `...Filler` and their damaged variants (`Object/CivilianProp.ini`, `CBMilitDck*`),
`DockPiece*`, `CargoLoadingCranes` (`PMCrane`), `Crane` (`CVCSTCRN`), `ShippingContainer01..03`,
`SupplyDock`. No buoy model exists (no W3D named buoy in the archives; `Amb_UrbanDocksBouy` is a
sound).

**Where a factory's unit appears:** `DefaultProductionExitUpdate` has `UnitCreatePoint` and
`NaturalRallyPoint`, offsets relative to the building that may lie outside its footprint
(`GeneralsMD/Code/GameEngine/Include/GameLogic/Module/DefaultProductionExitUpdate.h:59`);
`SpawnPointProductionExitUpdate` uses bones of the model (`SpawnPointBoneName`). So a building on
the shore can put its unit on the water a set distance in front of it.

**Power:** a building with `KindOf POWERED` is disabled (`DISABLED_UNDERPOWERED`) while its owner's
energy production is below consumption (`Player.cpp:3300`, `Energy::hasSufficientPower`,
`Energy.cpp:95`). A GLA player has neither, so 0 >= 0 and a POWERED building of theirs always works.
That is exactly the owner's power rule, with no new code (to be checked in a game: a captured
POWERED building under each side).

## 3. The shipyard: proposal

- A new object of the map (or of the mod), `KindOf` like the tech buildings (`CAPTURABLE
  TECH_BUILDING` as `TechOilDerrick`), plus `POWERED` for the power rule (section 2).
- Production: a `ProductionUpdate` with the four ships in its command set;
  `DefaultProductionExitUpdate` with `UnitCreatePoint` on the water in front of the building (the
  map maker turns the building so its front faces the sea). Optional: a visible marker there
  (section 6, the buoy).
- The requirements per ship are the units' `Prerequisites` (a line of `Object` names means any of
  them: the Barracks of the three sides for the transport, the War Factories and the Arms Dealer
  for the gun boat and the tank analog, Strategy Center / Palace / Propaganda Center for the
  artillery ship). Which buildings count for GLA (the Arms Dealer as its "War Factory") is open.
- Open: what happens to ships already built when the shipyard is lost (they stay, presumably);
  what if the spawn point is taken by another ship (to check in the engine's exit code).

## 4. The four ships: proposal

Built from what exists; stats by playtest.

| # | Role | Base | Needs (owner) |
|---|---|---|---|
| 1 | Transport | `AmphibiousTransport` as it is: goes on land, 8 slots | a Barracks |
| 2 | Anti-air / gun boat | `CivilianVehiclePTBoat` model, a new weapon that hits air and ground | a War Factory |
| 3 | Tank analog | a boat firing forward (model open: the PT boat with another weapon, or a new model, section 8) | a War Factory |
| 4 | Artillery | the battleship (`AVBattleSh`) with a water locomotor (as in "Hovercraft") and a long-range weapon; the carrier as an alternative | Strategy Center / Palace / Propaganda Center |

Open: the battleship model is about 400 units long (`GeometryMajorRadius = 200`): it needs a wide
strait and a spawn point far enough from the shore.

## 5. Computer players (open)

**(owner)** they must build boats. What the skirmish AI does today: it builds what its skirmish
scripts and `AIData.ini` name (build lists, teams), and it captures tech buildings through those
scripts. It knows nothing of a shipyard. Options, none chosen:
- Teams of ships in the map's own skirmish scripts (a map can carry its own), started when the
  player owns a shipyard.
- A rule in END triggers (`END-TRIGGERS-DESIGN.md`): "an AI player who owns the shipyard queues
  ships", plus an order to land the transport on the other shore.
- Later: AI playtesting in the editor (`END-TERRAIN-EDITOR-DESIGN.md` 7) to check that the AI crosses.

Also open: the AI must want to capture the shipyard first, and to take it back.

## 6. The look: candidates from existing models

Made in the END Editor through its agent server (`map.new`, `terrain.height`, `water.area`,
`map.place`) on a test map with a shore, rendered with `END Editor --map-snapshot` (the editor's own
3D view). The screenshots are EA art and stay out of the repository. Three candidates, to start
from; a final look may need its own model (section 8):

- **A. Naval yard (military).** Two `DockMilitaryStraight` piers into the water, the red
  `CargoLoadingCranes` gantry over them, the hangar `AmericanHangar03` behind as the boat shed, a
  `GuardTower` and a `SearchLight` on the quay. Reads as military and neutral, closest to the War
  Factory's weight without being one.
- **B. Commercial port.** The `DockCommercial` pier on legs, two `CargoLoadingCranes`, a stack of
  `ShippingContainer`s and `IndustrialBuilding01` as the harbour office. Reads as a civilian port
  taken over, like the Oil Derrick is a civilian building taken over.
- **C. Fishing harbour (ramshackle).** Three wooden `BoatDocks01/02` piers, the construction
  `Crane`, a small `MogadishuGarage`, crates and a junk. Cheap and small; suits a GLA-looking map.

**The spawn point marker.** No buoy model exists. Options: none (Red Alert 2: the ship just appears
next to the yard); the `MultiplayerBeacon` model as a stand-in (used in the screenshots, small); a new
buoy model later (section 8).

## 7. Reference: Mental Omega's tech buildings

Mental Omega's official list (https://mentalomega.com/index.php?page=tech_structures) has, among
others: Oil Derrick, Deposit Bank, Base Expansion Post, Power Plant, Nuclear Plant, Ore Refinery,
Satellite Hack Center, Secret Lab, Academy, Heavy Machinery, Aeronautics, Defense Bureau,
**Military Docks**, Airfield, Reinforcement Pad, Missile Bunker, Maintenance Facility, Machine Shop,
Hospital, Outpost, and defenses (HMG Tower, Turret, SAM Site, Cannon / Artillery / SAM Bunker,
Protector, Concrete Bunker and Fortress).

- The only naval one is the **Tech Military Docks**: built on land, naval units of its owner start
  as veterans. It produces nothing. The Machine Shop also repairs naval units.
- No tech shipyard, harbour or sea platform in that list, so a capturable shipyard is our own idea,
  not a copy.
- In Red Alert 2 itself the Naval Yard is built on water and produces the ships
  (https://cncnz.com/games/red-alert-2/allied-structures/). Not checked whether Mental Omega changes
  that.
- The look (the owner's point: the style of the existing tech buildings, the idea developed further):
  no written source was found (Mental Omega's ModDB gallery, https://www.moddb.com/mods/mental-omega,
  was not reachable for the check). We describe and borrow the approach, never the assets.

For our style the existing Zero Hour tech buildings are the reference: `TechOilDerrick`,
`TechHospital`, `TechArtilleryPlatform`, `TechReinforcementPad`, `TechRepairbay`, `TechOilRefinery`
(rendered next to the candidates).

## 8. Later: a model editor in the END Editor

**(owner)** Big, later. Create a new model as a purple clone of an existing one and edit it. Tools are taken from an existing
open-source modeling plugin or 3D engine, not invented. It must be super simple: the owner is not a
3D expert. Open: which project to take the tools from, and which W3D features the editor writes
(meshes, bones such as the spawn point, textures; animations are the crawl idea's need too,
`END-MAP-IDEAS.md`).

## 9. Open questions for the owner

Answered on 05/12/2026 (section 1, "The owner's answers"): 1 (look A; a marker in the owner's colour), 2 (the Arms
Dealer), 3 (the battleship), 4 (they stay), 6 (two on each shore). Open: 5 (computer players, section 5 and 10).

1. Which look (section 6), or a mix; and is the spawn point marked (a buoy) or not?
2. Which building counts as GLA's "War Factory" for ships 2 and 3 (the Arms Dealer)?
3. Ship 4: the battleship or the carrier (or both, later)?
4. Ships when the shipyard is lost or captured: they stay with their owner?
5. How the computer players learn to use it (section 5).
6. One shipyard per side of the strait, or one in the middle (on an island)?

## 10. The first version (05/12/2026): what was built

**Data, not code, wherever the game already has the mechanism.** The shipyard and the ships are map data:
`scripts/qa/maps/shipyard/map.ini` and `map.str`, which a map with shipyards carries (the test map below; the Hormuz map
takes the same two files). They name the game's models, weapons, locomotors and effects; nothing of the game is copied
into the repository. Three small engine pieces were needed (below); the editor follows the first.

### 10.1 The shipyard, `EndTechShipyard`

- **One object, one footprint, look A.** The hangar `CBHANGR03` (with its damaged, rubble and night models) is the
  object's first Draw module; the other models are further `W3DModelDraw` modules moved by **`Offset = X: Y: Z:`**, an END
  field of `W3DModelDraw` (below): the two docks `CBMilitDckStr` at (-120, ±50, -6) (`CBMilitDckStrDk` when really damaged
  or rubble), the crane `PMCrane` at (-90, 0, 0) (`PMCrane_D` damaged), the guard tower `CBTower2` at (-50, -110, 0) (its
  damaged, rubble and night models), the searchlight at (-70, 100, 0) (the beam and its animation at night, as
  `SearchLight`), the capture flag (**owner, 06/12/2026**: the usual flag of a tech building, on the shipyard
  itself, besides the marker on the water; and "where is the flagpole?"): the game's flag on a pole `ZBFlag` (`ZBFlag_E`
  when really damaged, none as rubble; a model of the game data that no object uses; the oil derrick's own flag
  `ZBODerrick_F` hangs on the derrick's tower and has no pole of its own) in the owner's colour, standing in the middle
  of the hangar's roof at (21, 0, 45) (**owner, 06/12/2026**: in the centre of the roof, as the hospital carries its
  flag on its roof: `ZBHospital`'s model has the pole on its roof and `ZBHospital_F` the flag at its top, 62 to 83 units
  up); neutral, it shows the flag's own colours like an unowned derrick's, and the spawn point's
  marker, the game's rally point flag (`RallyPointMarker`'s model `SCMRally`, waving)
  at (-260, 0, -8). The offsets are
  those of look A on the look test map (`ShipyardLooks.endmap`, the hangar as the origin); the sea is on the object's
  **-x side**: a map maker turns the shipyard so that side faces the water. The Z offsets need the shore 8 units above the
  water (land 30, water 22 on the test map), like the look map. The footprint is the hangar's (`AmericanHangar03`'s BOX,
  57 x 62 x 45): the docks, the crane and the marker are drawn only, ships pass under them.
- **The marker** **(owner: the owner's colour, grey when neutral)** has `OkToChangeModelColor`, so it shows the owner's
  colour (house colour) and changes on capture. The engine's neutral player is always white (`NEUTRAL_PLAYER_COLOR`
  0xFFFFFFFF, `Player.cpp`; in a skirmish it does not read the map's side list), so the marker's module sets
  **`NeutralHouseColor = R:180 G:180 B:180`**, an END field of `W3DModelDraw` (10.4): the colour it is drawn with while the
  neutral player holds the shipyard. The grey is a placeholder (lit by the map it looks mid grey). The multiplayer beacon
  (`SCMBeacon`, the stand-in of the look screenshots) has no mesh of its own in the game: the editor drew a marker for it.
- **A tech building**: `KindOf = STRUCTURE SELECTABLE IMMOBILE SCORE CAPTURABLE TECH_BUILDING POWERED AUTO_RALLYPOINT
  CONSERVATIVE_BUILDING`, the tech modules of `TechRepairbay` (`TechBuildingBehavior`, `KeepObjectDie` for the rubble,
  the large structure debris and death effect, `BaseRegenerateUpdate`, `TransitionDamageFX`). Captured, captured back and
  destroyed like the other tech buildings; ships already built keep their owner (they are the producer's player's units,
  `ProductionUpdate`: the owner's decision 5 needs nothing more).
- **Production**: `ProductionUpdate` and `DefaultProductionExitUpdate` with `UnitCreatePoint = X:-260` (the marker) and
  `NaturalRallyPoint = X:-330`; `Command_SetRallyPoint` in slot 13, the four build buttons in slots 1–4.
- **Power** **(owner)**: `POWERED` with `EnergyProduction = 0`. The engine disables a POWERED building while its owner's
  production is below consumption; GLA has neither, so 0 >= 0 and the shipyard always works for GLA; a USA or China
  player in brownout (a War Factory, -1, without a Power Plant) loses it. One engine fix was needed (10.4).

### 10.2 The ships

Copies of the game's water units (`ObjectReskin` copies the whole object; an `Object` block adds what a buildable unit
needs). **Every number below is a placeholder for the playtest**: the source unit's own value where it has one, else the
value of the land unit named, as the owner asked.

| Ship | Copy of | Weapon | Health, armor | Cost, build time | Needs |
|---|---|---|---|---|---|
| `EndShipTransport` | `AmphibiousTransport` (8 slots, ground and water) | none | 100, TruckArmor (its own) | 1000, 15 s (the Battle Bus's: an 8-slot land transport) | a Barracks |
| `EndShipGunboat` | `CivilianVehiclePTBoat` (the gunner's turret) | `GattlingTankGun` + `GattlingTankGunAir` (the Gattling Tank's) | 100, TruckArmor (its own) | 800, 10 s (the Gattling Tank's) | a War Factory or Arms Dealer |
| `EndShipTank` | `BoatTugboat` (`CVTUGBOAT`) on `BasicBoatLocomotor` | `CrusaderTankGun` (the Crusader's), no turret: it turns to fire forward | 100, TruckArmor (its own) | 900, 10 s (the Crusader's) | a War Factory or Arms Dealer |
| `EndShipBattleship` | `AmericaVehicleBattleShipDemo` (with its damage models) on `BasicBoatLocomotor` | `BattleShipGunReal` on both turrets (the campaign battleship's own gun) | 180, TruckArmor (the Tomahawk's: the campaign ship is invulnerable, 10000) | **2000 (owner, 06/12/2026: an artillery ship is expensive)**, 20 s (the Tomahawk's; placeholder) | a War Factory or Arms Dealer **and** a Strategy Center, Propaganda Center or Palace |

- **The gunboat's weapon, the candidates** (all existing; no single weapon of the game hits both air and ground, every
  unit that does pairs a ground weapon with an air one): the Gattling Tank's `GattlingTankGun` / `GattlingTankGunAir`
  (chosen as the placeholder: a vehicle, and the owner named the Gatling), the Quad Cannon's `QuadCannonGun` /
  `QuadCannonGunAir`, the Infantry General's Mini-Gunner `Infa_MiniGunnerGun` / `Infa_MiniGunnerGunAir`, the Humvee's
  `HumveeGun` / `HumveeMissileWeaponAir`.
- **The tank boat's look**: the tugboat model, to tell it from the gunboat (the PT boat without its gunner was the other
  candidate). Its own locomotor is a car's (`BasicCarLocomotor`), so it gets the boats' `BasicBoatLocomotor`;
  `TransportSlotCount = 0` (the tug could ride in the transport). `CommandSet = GenericCommandSet` (the tug's own one is a
  car bomb's).
- **The battleship**: the locomotor is a placeholder, the game's boat locomotor (EA's "Hovercraft" map gives it its own
  `BattleshipDemoLocomotor`, slower: not copied). `BattleShipGunReal` has `AttackRange = 20000` and `MinTargetPitch` 45 to
  80: not tried in combat yet; an artillery range (the Inferno Cannon's) is the obvious playtest change. Its campaign
  bombardment power (`ModuleTag_FireWeapon01`) is removed. **Not shortened**: about 400 units long; it crossed the test
  strait (760 wide) fine. Shorten it (Scale) if the Hormuz strait is narrower.
- **Prerequisites** mirror the Tomahawk, the Inferno Cannon and the Bomb Truck: two `Object` lines (both needed), the
  names on one line any of them. The lists name the generals' buildings too (`AirF_`, `Lazr_`, `SupW_`, `Infa_`, `Nuke_`,
  `Tank_`, `Chem_`, `Demo_`, `Slth_`), not the Boss or the challenge (`GC_`) ones. A missing prerequisite greys the button
  out, the game's own mechanism (the owner's correction).
- Names (map.str, placeholders): Tech Shipyard, Transport, Gunboat, Tank Boat, Battleship. Placeholder art: the buttons
  and portraits of the Battle Bus, the Gattling Tank, the Crusader, the battleship and the aircraft carrier.
- A reskin counts as the same kind as its original in the game (a double click selects both): a gunboat and a map's
  civilian PT boat, the tank boat and a tugboat. Harmless now; a model editor (section 8) would end it.

### 10.3 The editor

The map view draws an object's Draw modules with an `Offset` (`ObjectInfo::pieces`, `ModelPiece`; the map model of a
placed object is its models merged, each moved by its offset), so the shipyard shows as one building in the editor and in
`--map-snapshot`. Not yet: the Objects mode's single-object preview still shows the first model only.

### 10.4 The engine pieces

- **`W3DModelDraw` `Offset`** (client only, `W3DModelDraw::adjustTransformMtx`): where a Draw module's model is drawn, in
  the object's space. The geometry and the bone positions the logic reads do not move, so no logic changes.
- **A POWERED object without energy of its own takes its new owner's power state** when it joins a team
  (`Object::takePowerStateOfControllingPlayer`, from `setOrRestoreTeam`, not on a save's restore). The engine re-checks
  POWERED objects only when the owner's energy changes; the shipyard changes nobody's energy, so a shipyard captured
  during a brownout kept working, and one taken from a USA player in brownout stayed disabled under GLA, whose energy never
  changes. Every POWERED object of the retail game consumes energy, so nothing of it changes (the replay tests are the same).
  Checked: without the call, the test's W2 (given during a brownout) stayed enabled.
- **`W3DModelDraw` `NeutralHouseColor`** (client only, `W3DModelDraw::houseColorFor`): the house colour of a module's model
  while the neutral player owns the object, at the model's creation and when the owner changes (`replaceIndicatorColor`).
- **`-testMapListObjects <template;...>`** (read only, after the logic CRC): `TEST_MAP list_object` (id, name, owner,
  position, over water, disabled, underpowered, contained) and `TEST_MAP list_button` for each UNIT_BUILD button (the owner's
  prerequisites, `Player::canBuild`, and `BuildAssistant::canMakeUnit`).

### 10.5 The checks

`scripts/qa/maps/run-shipyard-tests-macos.sh`: `shipyard/build_test_map.py` makes the test map "ShipyardTest" with the
editor's agent commands only (2000 x 1200, land at 30, a strait from x 620 to 1380 lowered to 8 under the water area
"Strait" at 22, start positions west and east, two shipyards on each shore turned to the water, the waypoint RallyEast);
each run of `shipyard/runs.json` adds EA scripts (a shipyard given by `NAMED_TRANSFER_OWNERSHIP_PLAYER`, buildings spawned,
ships queued with `NAMED_USE_COMMANDBUTTON_ABILITY`, which the game refuses like a click when the shipyard is disabled or
the prerequisites or the money are missing) and plays it headless (seed 1, one AI). Since 06/12/2026 the map also has a
beach on each shore (a ramp from the sea bed up to the land between the two shipyards), the skirmish AI's base areas
(`InnerPerimeter1/2`, `OuterPerimeter1/2`) and a supply warehouse near each start (placeholders, map layout). 22 checks:

- **ShipyardUSA** (USA with power, 80 s): a gunboat and a transport from W1, a battleship from W2, all appear at the spawn
  point and sail with their team to RallyEast across the strait (x > 1100, over water); a tank boat built later waits at
  W2's natural rally point on the water; W1 captured by the AI at 60 s, the four ships still the builder's; W2's four
  buttons can be built (Barracks, War Factory, Strategy Center).
- **ShipyardUSANoPower** (40 s): the Power Plant killed after the gunboat was queued: W1 disabled and underpowered, W2 given
  during the brownout too, no ship built.
- **ShipyardGLA** (no power, an Arms Dealer, no Barracks, 40 s): W1 works, a gunboat on the water; the transport's button
  lacks its prerequisite (no Barracks: greyed out) and pressing it builds nothing; the battleship lacks the Palace.
- **ShipyardAI** (the computer's ship teams of 10.8, no run scripts, 300 s): the computer player (east) captures a
  shipyard on its shore and builds gunboats; its transport crosses the strait and drives up the west beach into player0's
  base and its infantry (4) gets out there (no land path joins the shores: infantry of the computer in the west came by
  sea); the west shipyards are not the computer's.

Results and the cross-platform logic CRCs: 10.7.

### 10.7 Results (05/12/2026)

- macOS (this branch, release): `run-shipyard-tests-macos.sh` 17 passed, 0 failed. The map made twice gives the same CRCs.
- **The logic CRC after the last frame, equal on the platforms run**: ShipyardUSA (2400 frames) `EBC2FAC2`,
  ShipyardUSANoPower (1200) `767A48FC`, ShipyardGLA (1200) `D0F2FBC1` on macOS arm64, on Linux x86_64 (casablanca, the
  CI's Docker image, the same maps; every `list_object` and `list_button` line equal too) and on Windows x86 (the CI's
  build of `affd558f2` in the Parallels VM, the maps as `.endmap`; the same game data on every run).
- **Windows first differed, and why** (fixed in `affd558f2`): with ships the Windows CRCs were not the others' (ShipyardUSA
  `4E2189B9`, ShipyardGLA `F3FA968B`; ShipyardUSANoPower, which builds no ship, was equal). Frame by frame the GLA run split
  between 719 and 720, when the gunboat turned: its transform was the same everywhere and its cached angle one bit off on
  Windows (`-2.09440088` against `-2.09440112`). The angle is `Matrix3D::Get_Z_Rotation`, `gm_atan2f`. A sweep of a million
  unit vectors around the circle through gamemath, built in the VM with MSVC x86 `/O2 /fp:precise` and on macOS: 11969
  `gm_atan2f` results differed by one bit, all with x and y negative; with `e_atan2f.c` and `s_atanf.c` compiled `/Od` none
  did. `cmake/gamemath.cmake` now compiles those two files without optimization on MSVC x86 only (towards the other
  platforms' results). A pre-existing engine issue that only showed because a boat turned through that quadrant; the
  retail units of the test replays never hit it. With the fix the Windows replays in the VM still agree (8 replays, every
  CRC compare equal; the trace and save-start runs failed there only for the VM's lack of Python and for writing their
  SQLite traces onto the shared folder, with 0 mismatches each).
- `-testMapListObjects` prints each object's own logic CRC and its exact position, angle and velocity for this kind of
  search (which object, which value).
- The macOS replay tests (`run-replay-tests-macos.sh`): 13 passed, 0 failed (no CRC of a test replay changed).
- Editor core tests: 234 test cases, 21855 assertions (new: "Draw modules with an Offset are pieces of the object's look").
- Seen: the map snapshot of the editor (`--map-snapshot` in the gui-sandbox VM: the four shipyards from above, one from
  the land and the sea side) and the game in the same VM (a shipyard of player 0 with its green flag, the gunboat, the tank
  boat and the battleship built at its spawn point; a neutral one with its grey flag). The screenshots are EA art and stay
  out of the repository.


### 10.7.1 Results (06/12/2026)

- With the beaches, AI areas and supply warehouses the map is a new map, so its CRCs are new (the same engine on the old
  map gives the old ones: ShipyardUSA `EBC2FAC2` with `-noaudio`). Every run with `-noaudio`.
- macOS (`run-shipyard-tests-macos.sh`): 22 passed, 0 failed. **Logic CRCs, equal on macOS arm64, Linux x86_64**
  (casablanca, the CI's Docker image) **and Windows x86** (the CI's build of `8130214ba` in the Parallels VM), the same
  maps, every `list_object` / `list_button` line equal too: ShipyardUSA (2400
  frames) `A1A01F38`, ShipyardUSANoPower (1200) `0E8471AA`, ShipyardGLA (1200) `D3947AD2`, ShipyardAI (9000) `8AD43F49`.
- The replay tests (the stock skirmish AI on maps without additions, e.g. `macos_6p_custom_map`: five computer players,
  220 CRC compares): macOS 13 passed, Linux 13 passed, no CRC of a test replay changed; Windows (VM) 8 passed, the
  other 5 with every CRC compare equal and failed only for the VM's lack of Python and for traces on the shared folder.

### 10.8 Computer players (06/12/2026)

How the computer gets ships, with option B of 10.6 (a tentative decision):

- **Additions on top of the stock scripts** (`Core/GameEngine/Include/GameLogic/SkirmishScriptAdditions.h`,
  `SidesList::prepareForMP_or_Skirmish`): a map's skirmish script groups named `[END additions] ...` and the teams of
  those sides do not replace the stock `SkirmishScripts.scb`; the stock scripts and teams load as before and ours are
  appended to each side's script list. A map without such a group loads exactly as before.
- **A captured shipyard is a factory for the computer** (`AIPlayer::findFactory`, `CapturedFactorySearch`): the computer
  looks for a team's factories only in its build list; now a captured tech building that can make the unit counts too
  (idle first). The stock scripts already capture tech buildings near the base (its tech capture teams, with the map's
  `InnerPerimeter` / `OuterPerimeter` areas), the shipyard among them.
- **The teams** (`scripts/qa/maps/shipyard/ai_additions.py`, for every playable skirmish side; written into a map by
  `add_map_scripts.py`, keys `teams` and `sideGroups`), built while the player owns a shipyard:
  - gunboats (2) and a battleship (1) that hunt once built;
  - an invasion: a transport and the side's basic infantry (4). Its steps are keyed on the team's state: it gathers in
    its own base (the transport leaves the water by the beach), all of it there it stops and the infantry boards, the
    team's idle script sends it to the enemy's command center across the water and up the far beach, in the enemy's
    inner perimeter it unloads and hunts.
  - Every number (sizes, priority 50 and -20 on a failure as the stock "USA Tech Capture Big OFF") is a placeholder for
    the playtest.
- Learned on the way (engine facts): a team with an empty production condition is never built; `TEAM_ATTACK_AREA`
  ends at once without victims (it does not move a transport); a script run as a team's idle script cannot test the team
  in its conditions; the outer perimeter takes in the beach and some water, too early to unload there.
- (06/12/2026) The shipyard is on the stock tech capture team's list: each side's group gives EndTechShipyard its
  faction's "Tech Building Priority" at the stock list's 5000 (on a map with derricks the team took only derricks), and
  a capture hunt skips buildings its unit cannot reach (engine, tentative; END-TERRAIN-EDITOR-DESIGN.md, "Hormuz as
  built by an AI"). The shipyard test's checks still pass; ShipyardAI's CRC is now `6046BB2B` (macOS, Linux, Windows), the
  other three runs unchanged (equal on the three platforms).
- Open: the map's own AI areas and a beach are what the computer needs; Hormuz will need both. The invasion attacks
  whatever is nearest; a computer that retakes a lost shipyard, or defends against a landing, is not done.

### 10.6 Open

- **Computer players and the map's skirmish scripts (owner, 06/12/2026, a tentative decision, "a shaky decision we can
  always revisit").** A map whose skirmish sides have scripts of their own replaces the game's stock skirmish scripts
  (`SidesList::prepareForMP_or_Skirmish` loads `Data\Scripts\SkirmishScripts.scb` only when no skirmish side has a
  script), and the stock scripts are the computer's whole behaviour. Chosen: **B**, a small engine change: skirmish
  scripts marked as additions load on top of the stock ones; maps without the mark load exactly as before. To revisit
  if B causes trouble: **A**, the map's build tool merges the player's own `SkirmishScripts.scb` with ours into the map
  (no engine change; every such map then carries the stock scripts); **C**, ship building and crossing as END trigger
  functions (the largest).

- Other gamemath functions were not swept on MSVC x86; the same kind of one-bit difference could exist in them.

- **Computer players** (section 5): the first version is in 10.8.
- The editor draws the marker in the map's owner colour (white for the neutral player): it does not read
  `NeutralHouseColor` yet.
- The docks and the marker are drawn only (ships pass through them); the Z offsets fit a shore 8 above the water.
- The tank boat's and the transport's look, the battleship's length and range, all numbers: by playtest.
- A capture by a unit was not part of the headless test (the shipyard is given by script); capture is the game's own
  `CAPTURABLE` path, the same team change.
