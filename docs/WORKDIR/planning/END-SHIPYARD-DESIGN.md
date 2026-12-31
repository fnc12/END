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
10. The first version (05/12/2026): what was built (10.8: the computer players, 10.9: the owner's playtest, 06/12/2026)
11. Our own button pictures: drawn from the models on the player's machine (07/12/2026)
12. The house colour flag on every ship (07/12/2026)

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
  or rubble), the crane `PMCrane` at (-90, 0, 0) (`PMCrane_D` damaged), no guard tower (**owner, 15/12/2026**: the `CBTower2`
  that stood at (-50, -110, 0), outside the footprint, was built over and taken for a separate building to garrison), the
  searchlight at (-70, 100, 0) (the beam and its animation at night, as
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
| `EndShipBattleship` | `AmericaVehicleBattleShipDemo` (with its damage models) on `BasicBoatLocomotor` | `BattleShipGunReal` on both turrets (the campaign battleship's own gun) | 180, TruckArmor (the Tomahawk's: the campaign ship is invulnerable, 10000) | **3000 (owner, 07/12/2026; 2000 on 06/12/2026: an artillery ship is expensive)**, 20 s (the Tomahawk's; placeholder) | a War Factory or Arms Dealer **and** a Strategy Center, Propaganda Center or Palace |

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
  80: not tried in combat yet; an artillery range (the Inferno Cannon's) is the obvious playtest change. (Since
  07/12/2026 the ships carry `EndBattleshipGun`, 10.11, with the owner's range of 525, 10.12.) Its campaign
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
  - gunboats (2) and a battleship (1) that hunt once built; (30/12/2026, the owner's playtest on Bay of Pigs: a
    battleship hunted once and then stood at its shipyard for 10 minutes) and again on every attack wave of the stock
    skirmish scripts, as the tanks do: a generic script of both teams hunts on the side's flag `_LAUNCH_ATTACK` (raised by
    "Attack Wave <n> Execute" every 210 s on Easy, 90 s then 60 s on Normal, 30 s on Hard; lowered the next frame by
    "Reset Attack Flag"). A hunt ends when nothing is left in the ship's reach, and the team, still alive, was never
    rebuilt;
  - an invasion: a transport and the side's basic infantry (4). Its steps are keyed on the team's state: it gathers in
    its own base (the transport leaves the water by the beach), all of it there it stops and the infantry boards, the
    team's idle script sends it to the enemy's command center across the water and up the far beach, in the enemy's
    inner perimeter it unloads and hunts.
  - (15/12/2026, the owner's playtest on Bay of Pigs: the transport stayed in his base after it unloaded) once landed,
    the team joins the side's landed team "END Ship Landed" (never built, not recruitable), which has EA's team option
    "Transports Return" (`teamTransportsReturn`, WorldBuilder's Team Behavior page; EA's engine read it and did nothing).
    The engine now acts on it for a skirmish computer (`AIPlayer::sendEmptyTransportsHome`): an empty transport of such
    a team goes into the player's own team and sails to the player's building that can make it nearest the centre of
    its base (a shipyard it holds), else to that centre; with neither it stays. The invasion team is gone with the
    merge, so the next invasion is built and takes the transport back from the player's own team
    (`Team::tryToRecruit`) instead of building another; with no shipyard left none is built and the transport waits at
    home. A choice for the playtest: home is a shipyard, not a spot on the shore.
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

### 10.9 The owner's playtest of "Strait of Hormuz (4)" (06/12/2026)

The owner's names: "gatling boat" is the gunboat, "tank ship" the tank boat, "arta" the battleship. What was wrong and
what changed (the shipyard's data is shared, `scripts/qa/maps/shipyard/`, so both maps have it):

1. **Ship pictures differed each time, the queue showed none; 2. only one ship of a kind could be queued; ships built
   too fast.** A ship is an `ObjectReskin` completed by an `Object` block of the same name; the second definition made
   a second template (an override of the first), and the build button, the production queue, the price and the build
   time read the first, the reskinned unit's (no picture, price 0, 1 s). The engine now completes a template a map's
   INI made itself in place (`ThingFactory::parseObjectDefinition`; a game template a map overrides still gets an
   override). A map's `CommandButton` now looks its picture up when it is read (`ControlBar::parseCommandButtonDefinition`;
   only the game's own were looked up, once, so a map's button kept the picture its window had last). Checked headless:
   two gunboats and two tank boats queued in a row are all built, each paid its own price.
3. **The rally point could not be set on the water.** The check asked for a soldier's path from the building; now, when
   there is none, each unit the building builds is tried with its own locomotors from the building's exit
   (`RallyPointPathCheck`), and a new ship goes on to it (`DefaultProductionExitUpdate`: a unit that moves on water had
   no locomotor chosen when it was made and skipped the rally point). Checked headless (`-testMapRallyPoint`, the message
   a click sends).
4. **A tooltip showed "\n".** Hormuz's builder copied the map.str text with its escapes into the map; it now reads them
   as the game does (`\n` a line break).
5. **The capture cursor was lost on the hangar's walls.** The mouse picks what its ray hits of a drawable's models; the
   hangar is picked only on its roof. Where the ray hits no model, a selectable structure whose geometry it passes
   through is picked, the nearest (`StructureGeometryPick`, client only). Not checked by a person yet.
6. **In the fog the shipyard was hidden where the derricks show.** The shipyard added its modules to the default
   object's (a map's INI can only add), so it kept `W3DDefaultDraw`, `InactiveBody` and `DestroyDie`; with the default
   draw the game makes no fog picture (ghost object, `PartitionData::attachToObject`). They are removed now
   (`RemoveModule`); the fog picture holds all its pieces (seen in the VM's log: the snapshot takes 8 models). Without
   `DestroyDie` a destroyed shipyard leaves its rubble.
7. **The tank boat had no sight.** Every ship has its analog's `VisionRange` and `ShroudClearingRange` (table).
8. **Ships sailed into each other.** The boats' locomotor is `HOVER`, and a hover unit "adjusts its destination as an
   aircraft" (`AIUpdateInterface::isAircraftThatAdjustsDestination`): it looked only at aircraft goals while its own
   goal was kept as a ground unit's, so a group of ships took one spot. The ships have their own locomotors
   (`EndShipLocomotor`, `EndShipAmphibiousLocomotor`: the boat's and the amphibious transport's with the Crusader's
   `TREADS`, acceleration and braking); their geometry is set (a tank's width, the boat's length), and the battleship is
   shown at a fifth of the campaign model's size (80 long, its geometry 40 x 5): the pathfinder keeps at most 5 x 5
   cells (50 x 50) free around a unit. Checked headless: ships at a rally point and sent to one point together end at
   least 40 apart.
9. **Ships vanished when killed.** They sink now: `SlowDeathBehavior` (a tank's death blast, then its fire; the hull goes
   under the water and is removed 8 s later); the cars' wreck pieces and instant `DestroyDie` are removed. Checked
   headless: 6 s after the kill the hull is under the water, 18 s after it is gone.
   15/12/2026 (the owner's playtest: no explosion, a transport killed on a beach sank through the ground): every death has
   a tank's death blast (`FX_GenericTankDeathExplosion`) and armour pieces (`OCL_QuadCannon_NormalExplosion`), the
   battleship also the train wreck's blast. The die modules choose by where the ship dies (`Surfaces`, END's field of
   every die module, `DieModule.h`): on the water a splash (`FX_TrainWreckSplash`) and the sinking as before; on land the
   hull stays on the ground burning (`FX_CrusaderCatchFire`) and a second blast throws it apart 6 s later. The tank boat
   fires from its model's `CANNON` bone (EA's tugboat names no bone: its shell started inside the hull) and shows the
   tugboat's damaged models. Checked by ShipyardDeath and ShipyardUSA in `run-shipyard-tests-macos.sh`.
10. **Silent ships.** Each has its analog's select, move and attack voices (the battleship keeps its own).
11. **No sound when infantry enters the transport.** The transport plays the Battle Bus's (and Chinook's) `HumveeEnter`
   and `HumveeExit`.
12. **Balance by analogy with tanks (the owner's rule).** Every number from the analog named; nothing else changed.

| Ship | Analog (owner) | Cost | Build time | Health | Armor | Sight / shroud clearing | Weapon range | Voices |
|---|---|---|---|---|---|---|---|---|
| Gunboat | Gattling Tank (class: Quad Cannon, Technical, Humvee) | 800 (Gattling Tank) | 10 s (Gattling Tank) | 300 (Gattling Tank) | AntiAirVehicle (Gattling Tank) | 150 / 360 (Gattling Tank) | 150 ground, 350 air (Gattling Tank's guns) | Gattling Tank's |
| Tank boat | Crusader (class: Battlemaster, Scorpion); the hardest of the three to kill | 900 (Crusader) | 10 s (Crusader) | 480 (Crusader) | TankArmor (Crusader) | 150 / 300 (Crusader) | 150 (Crusader's gun) | Crusader's |
| Battleship | Rocket Buggy (class: Tomahawk, Inferno Cannon); builds the longest, weak | 2000 (the owner's decision; 3000 since 07/12/2026, 10.11) | 20 s (Tomahawk, the longest of the class) | 900 (the owner's decision, 11/12/2026, after his first let's play; 120, the Rocket Buggy's, before) | TankArmor (the owner's decision, 11/12/2026; TruckArmor, the Rocket Buggy's, before) | 180 / 300 (Rocket Buggy) | **525: 1.5 x the Tomahawk's 350 (the owner's decision, 07/12/2026, 10.12)**; 20000 before | its own (campaign battleship) |
| Transport | Battle Bus (not in the owner's list: the same 8 slots) | 1000 (Battle Bus) | 15 s (Battle Bus) | 400 (Battle Bus) | BattleBusTruckArmor (Battle Bus) | 150 / 200 (Battle Bus) | none | Battle Bus's |

Placeholders (not derived from an analog): the ships' weapons (the gunboat's are the Gattling Tank's, the tank boat's
the Crusader's, the battleship's the campaign battleship's; its range is the owner's, 10.12), speeds and turn rates (the game's boat and amphibious
locomotors), the locomotors' acceleration and braking (the Crusader's, for the stops), the geometry, the battleship's
size, the sinking's timings, the pictures (borrowed from the analogs, the battleship's its own).

Checks (06/12/2026): `run-shipyard-tests-macos.sh` 31 of 31 (new: ShipyardShips, ShipyardSink, ShipyardSunk);
`run-hormuz-map-tests-macos.sh` with the stronger ships (HormuzAI 12000 frames: the computer's invasion now destroys
the idle local player's Command Center at about frame 12200; HormuzNoShipyard keeps the local player, test only); the
replay tests 13 of 13 on macOS. The logic CRCs of the shipyard and Hormuz runs: 10.9.1.

#### 10.9.1 Logic CRCs (06/12/2026, every run with `-noaudio`)

Equal on macOS arm64, Linux x86_64 (casablanca, the CI's Docker image) and Windows x86 (the CI's build of `c9002cd07`
in the Parallels VM), the same maps.

| Run | Frames | CRC |
|---|---|---|
| ShipyardUSA | 2400 | `A4110545` |
| ShipyardUSANoPower | 1200 | `0E8471AA` |
| ShipyardGLA | 1200 | `2BF62E9B` |
| ShipyardShips | 4200 | `9C07B1D8` |
| ShipyardSink | 240 | `C4E8B277` |
| ShipyardSunk | 600 | `13986760` |
| ShipyardAI | 9000 | `48CE9862` |
| HormuzLoad | 900 | `F88DE46D` |
| HormuzAI | 12000 | `EE03E5FF` |
| HormuzNoShipyard | 27000 | `87A74474` |
| HormuzFour | 3600 | `04EBB039` |

The replay tests (maps without END additions, the stock skirmish AI): 13 of 13 on macOS and on Linux; on Windows (the
VM) 8 passed, the other 5 with every CRC compare equal (no Python in the VM, traces on the shared folder).

### 10.10 The owner's second playtest of "Strait of Hormuz (4)" (07/12/2026)

1. **A ship ordered with a click was free and had no picture in the production queue** (the owner saw it with the
   transport; every ship had it). The fix of 10.9 (1) did not work: `ThingTemplate::copyFrom`, which an `ObjectReskin`
   uses, copied the whole original template, its override chain included (`Overridable`'s next override and "is an
   override" mark). The map's reskin was no longer marked as the map's own, so its `Object` block still made a second
   template. A click sends the button's template id (`MSG_QUEUE_UNIT_CREATE`), which names the first, empty one (price 0,
   1 s, no picture); the scripts of the earlier check queue the button's template itself, the complete second one, so
   that check passed. `copyFrom` now keeps the template's own place in its override chain, as it keeps its name, id and
   list link (`Overridable::restoreOverrideState`). The computer players had the same bug (their ships were free and
   took 1 s); paying the real price and time, their invasion is slower: ShipyardAI runs 13500 frames (9000 before), and
   the invasion now gathers and boards in the computer's inner perimeter, on land (`ai_additions.py`): built after its
   infantry, the transport met them while still afloat at the beach of the outer perimeter, they could not board, and
   it sailed alone (seen on Hormuz in a trace of the run).
2. **The shipyard had no select sound.** `VoiceSelect = WarFactoryUSASelect`, the USA War Factory's (a one-shot "ui
   player" sound; the docks' and crane's sounds of the game are ambient loops). Placeholder: the owner may prefer another.
3. **The battleship was tiny.** The game draws a model at its `Scale` twice over: `W3DAssetManager::Create_Render_Obj`
   makes the render object at that scale and `W3DModelDraw::doDrawModule` scales its transform by it again (EA's own
   code; the amphibious transport's 0.7 is drawn at 0.49 too). Scale 0.2 drew the 341 long campaign model 14 long; 0.5
   drew it shorter than the PT boat (seen on screen). It is now **0.75** (drawn about 192 long: twice the gunboat, 92,
   longer than the shipyard's hangar, 112), its geometry the hull as drawn (96 x 13 x 30).
   **The pathfinder** (a tentative decision, "a shaky decision we can revisit"): it keeps at most 5 x 5 cells (50 x 50)
   free around any unit (`Pathfinder::getRadiusAndCenter`, `MAX_RADIUS` 2), so other ships sailed into a hull this long
   (seen: a gunboat on the battleship's bow). Chosen: **an END template field `PathfindCellRadiusLimit`** (0, the
   default, is the engine's 2; the battleship has 6: 13 x 13 cells). Every game template keeps 0, so nothing of the
   retail game changes (the replay tests). Seen in the VM: no ship inside another at the rally point. Alternatives if it
   causes trouble: **A**, the engine's limit as it is, a big ship overlapping others at its ends (what every unit larger
   than 50 has, the PT boat already); **B**, a longer footprint than a square for long ships (the pathfinder knows only
   squares around a centre cell; a larger engine change); **C**, a smaller battleship.
   The other ships keep their models' sizes (the gunboat 92, the tank boat 54, the transport 35: the amphibious
   transport's own Scale 0.7, drawn at 0.49); by playtest.

**The checks** (`run-shipyard-tests-macos.sh`; each failed before its fix):

| Bug | Check |
|---|---|
| clicked ship free, no queue picture | ShipyardClick: five clicks (`-testMapBuild`, what a click sends) pay 4700, the queue holds the five with their prices, build times and pictures (`TEST_MAP list_production`) |
| no select sound | ShipyardUSA: the shipyard's `VoiceSelect` is an audio event the game knows (`TEST_MAP list_template`) |
| ship voices (10.9, 10) | ShipyardUSA: every ship's `VoiceSelect` is a known audio event |
| tiny battleship | ShipyardUSA: the drawn length (the model's length from the END Editor's model reader times Scale squared) of the battleship is at least 1.5 times the gunboat's and longer than the hangar; every ship between 30 and 300 |
| the battleship's pathing | ShipyardUSA: the battleship crosses the strait to RallyEast; ShipyardShips: five ships at a rally point at least 40 apart |

New test hooks (`TestMap.h`): `-testMapBuild <name,button,frame;...>` (a click on a build button: the producer selected,
then `MSG_QUEUE_UNIT_CREATE` with the button's template id; refused like the click by `BuildAssistant::canMakeUnit`; in a
windowed game the producer is selected on screen too), `-testMapLookAt <name,frame[,dx,dy,zoom];...>` (the camera on an
object, for screenshots), and the read-only lines `TEST_MAP list_production` and `TEST_MAP list_template` of
`-testMapListObjects`.

#### 10.10.1 Logic CRCs (07/12/2026, every run with `-noaudio`)

New, because the ships now cost their price and build time for the computer too, the battleship is bigger and the
invasion gathers in the inner perimeter (HormuzLoad, HormuzFour, ShipyardUSANoPower, ShipyardGLA, ShipyardSink and
ShipyardSunk are unchanged). Equal on macOS arm64 (this branch, release; also the CI's macOS job of `c1550ed2c`), Linux
x86_64 (casablanca, the CI's Docker image) and Windows x86 (the CI's build of `c1550ed2c` on the gaming PC: the
Parallels VM's licence has expired), the same map files (as `.endmap` on Windows; the same CRCs on macOS).

| Run | Frames | CRC |
|---|---|---|
| ShipyardUSA | 2400 | `46CACA7D` |
| ShipyardUSANoPower | 1200 | `0E8471AA` |
| ShipyardGLA | 1200 | `2BF62E9B` |
| ShipyardShips | 4200 | `0BD99F5F` |
| ShipyardClick | 120 | `372F4A3C` |
| ShipyardSink | 240 | `C4E8B277` |
| ShipyardSunk | 600 | `13986760` |
| ShipyardAI | 13500 | `27A67CF3` |
| HormuzLoad | 900 | `F88DE46D` |
| HormuzAI | 12000 | `2F76CD63` |
| HormuzNoShipyard | 27000 | `429E1D5D` |
| HormuzFour | 3600 | `04EBB039` |

`run-shipyard-tests-macos.sh` 43 of 43, `run-hormuz-map-tests-macos.sh` 18 of 18, the replay tests 13 of 13 on macOS
(no CRC of a test replay changed).

**Back-filled checks for 10.9** (each would have failed before its fix): every ship's sight and shroud clearing range
above 0 (the tank boat had none); the transport's enter and exit sounds are known audio events; every build button of
every shipyard has its picture, one per ship; the Hormuz map's strings hold no literal `\n`. Already covered before:
the rally point on the water, two of a ship queued, the sinking, no two ships inside each other (ShipyardShips,
ShipyardSink, ShipyardSunk), the superweapon with no shipyard left (HormuzNoShipyard). **Not covered yet**: the hangar's
picking by geometry and the shipyard's fog picture (client only, no headless hook), the control group key selecting the
transport, the computer not lining up at the shore.

**Screenshots in the gui-sandbox VM**: `-testMapLookAt` puts the camera on the shipyard. The view that seemed stuck in
the map's corner (10.9) was another problem: in about half of the windowed runs in the VM the 3D view is not redrawn
after its first frame (the same picture of the start position in every such run, the control bar alive); a new run
draws normally. Not seen outside the VM; open.

### 10.11 The owner's third playtest of "Strait of Hormuz (4)" (07/12/2026)

The owner played red (USA, north-east) against one Medium computer on his Windows PC with the build of `c1550ed2c`; his
replay (23:10, a win) plays back on macOS with every one of its 417 CRC compares equal, traced headless.

1. **The transport was no dot on the minimap.** An object shows on the radar only with a radar priority
   (`Radar::addObject`, `Object::getRadarPriority`); the civilian amphibious transport and the PT boat have none (the
   tugboat's is `LOCAL_UNIT_ONLY`). The transport, the gunboat and the tank boat now have `RadarPriority = UNIT`, as the
   battleship (the campaign ship's own).
2. **The battleship fired once per order.** It did keep its order, but its gun (the campaign's `BattleShipGunReal`) fired
   its clip of 3 at once and then reloaded for 25 s (seen in the replay: 6 shells, then 25 s of nothing, while the owner
   clicked again and again). The ships now carry **`EndBattleshipGun`** (map.ini): the same gun with the same damage
   per minute, one shot every 8.5 s and no clip (3 shots per 25.5 s as before; the owner finds the ship too strong and
   wants it dearer, not weaker). Placeholder cadence. The battleship's turrets are linked: both fire together.
   (11/12/2026, the owner's decision after his first let's play: each shot is a volley of three missiles, one from each
   barrel of the turret, 250 ms apart, the shot's damage split over them, still one volley every 8.5 s: a clip of 3 with
   8 s of reload. The missile is a copy of the Tomahawk's at the game's size, with 8 s of fuel; diary of 11/12/2026.)
   (14/12/2026, the owner's decision: "6 missiles is too many, 3": a volley of the whole ship is three missiles, two
   from the forward turret (`EndBattleshipGun`, a clip of 2) and one from the after turret (`EndBattleshipAfterGun`, a
   clip of 1), 133.333 each, the volley's 400 unchanged, still one every 8.5 s; both turrets keep firing.)
3. **Battleship cost 3000** (the owner's decision; 2000 before).
4. **The transport showed nothing in the owner's colour.** Its roof's two dark-blue stripes are the model's house colour
   part (`AVAMPHIB`'s `HOUSECOLOR01`); EA's civilian transport does not allow its colour to change
   (`OkToChangeModelColor`), and a unit built by a factory gets its owner's colour by that change, so the stripes kept
   their unpainted blue. The transport's two Draw modules are restated with `OkToChangeModelColor = Yes` (`ReplaceModule`,
   the same models). The tank boat's tugboat model has no house colour part at all (open: another model, or a part of
   colour drawn over it, if the owner wants it coloured).
5. **The computer took no shipyard.** The computer was the **USA Superweapon General**. Its build list leaves the
   Barracks to its scripts, and they never built one: not in the owner's 23 minutes, not in 23 headless minutes on this
   map at any start, not on EA's Tournament Desert. Without a Barracks it has no infantry, and the stock tech capture team
   needs one (`SKIRMISH_TECH_BUILDING_WITHIN_DISTANCE` and "has a SupW_AmericaBarracks"); nor could it build a
   transport. A plain USA computer, which builds its Barracks, took nothing in 11 minutes either (on Tournament Desert
   neither), while China's and the China Tank General's took their shore's derricks and shipyards. Not the difficulty:
   the stock capture of the USA generals is that slow. **Fix (map side, `ai_additions.py`)**: every side's "[END
   additions] ships" group now builds the side's Barracks when it has none and no shipyard, asks for the capture upgrade,
   and has its own small team (2 of its basic infantry, built while it owns no shipyard) that hunts shipyards only with
   the faction's capture button (its own attack priority set: the shipyard alone, so the derricks stay the stock team's).
   Checked: the Superweapon General computer (south-west, Medium) builds its Barracks at once, takes both south
   shipyards at about 2 and 4 minutes, builds gunboats, a transport and a battleship and lands on the other shore; a plain
   USA computer the same. Every number of that team is a placeholder.
   **Other things seen in the replay** (the game felt easy and fast): the computer had nothing to cross the water with
   but its 11 Comanches and 9 Chinooks (its Tomahawks, Humvees and Avengers stayed on its shore); it ended with $15000
   unspent; the owner's 3 battleships were his best killers (36 of the computer's units and buildings, then the gunboats
   21), shelling its base from the water with nothing able to answer at sea; he took one shipyard and all of Kharg, and
   won with a landing of Rangers and Burton at 23:00.
6. **The hill towns** (the owner's design): END-TERRAIN-EDITOR-DESIGN.md, "Hormuz as built by an AI", the towns. What makes
   a town safe from the battleship: **height**. The battleship's gun keeps EA's pitch limits (`MinTargetPitch` 45,
   `MaxTargetPitch` 80, checked by the engine only for a target 10 or more above or below the ship,
   `Weapon::isWithinTargetPitch`): a ship floats at 26, so nothing at 36 or higher can be its target. The engine checked
   that only for an object; a force attack on the ground had no pitch check, so a player could still shell a hill by
   Ctrl clicking its ground. **Engine change (END field, tentative)**: a weapon with **`PitchLimitsGroundTargets = Yes`**
   keeps its pitch limits for ground targets too: the cursor shows no attack (`WeaponSet::getAbleToUseWeaponAgainstTarget`)
   and the weapon does not fire there whatever order reached the unit (`Object::fireCurrentWeapon`, and the linked
   turrets' fire in `AIAttackFireWeaponState::update`). No retail weapon has the field, so nothing of the retail game
   changes (the replay tests). ~~The battleship's range stays the campaign gun's 20000 (the whole map)~~ (tentative, replaced
   by the owner's decision of 07/12/2026: **the battleship's range is 1.5 times the stock Tomahawk's, 525**, 10.12). The
   height protection stays as it is: the towns are about 800 from the water, out of that range too, and their height
   keeps them safe whatever the range. The other ships' guns reach about 150 to 300. The other alternative if the pitch
   check causes trouble: **B**, no ground pitch check, the towns safe only from attacks on objects (a Ctrl click could
   still shell them).

**The checks** (each failed before its fix):

| Bug | Check |
|---|---|
| transport not on the minimap | ShipyardUSA: every ship's `radar=yes` (`TEST_MAP list_object`: shown on the radar by the rule of `Radar::addObject`) |
| fired once per order | ShipyardBattleship: one click (`-testMapAttack`) on player1's shipyard; it keeps firing until it is rubble, at least 6 shots, never more than 10 s between two (`-testMapShots`) |
| cost | ShipyardClick and ShipyardShips: the money left and the queue's prices with 3000 |
| no owner colour on the transport | ShipyardUSA: every ship whose model has house colour parts (the END Editor's model reader) takes its owner's colour on every Draw module (`TEST_MAP list_template house_color=`) |
| no shipyard for the computer | HormuzSupW: the Superweapon General computer at the south-west start (`-testMapAIFaction`, `-testMapAIStart`), 9000 frames: its Barracks and a south shipyard |
| the towns | HormuzLoad: 11 buildings per town on the plateau, the squares flat high ground, reached on foot from the shore (a flood fill); HormuzTown: a battleship shells the shore's tunnel, while an attack on the town's tunnel and a force attack on its square are refused and it fires no shot at the town |

#### 10.11.1 Logic CRCs (07/12/2026, every run with `-noaudio`)

New where the ships' data changed (the radar priority, the battleship's gun and price, the transport's draw modules,
the computer's additions) and for the new map with the towns; ShipyardUSANoPower, ShipyardGLA, ShipyardClick and
ShipyardSunk are unchanged. Equal on macOS arm64 (this branch, release) and Linux x86_64 (casablanca, the CI's Docker
image) and Windows x86 (the CI's build of `5ab0236ee` on the gaming PC), the same map files; the CI's three replay jobs
of `5ab0236ee` green (every test replay equal on the three platforms).

| Run | Frames | CRC |
|---|---|---|
| ShipyardUSA | 2400 | `EA1E95D3` |
| ShipyardUSANoPower | 1200 | `0E8471AA` |
| ShipyardGLA | 1200 | `2BF62E9B` |
| ShipyardShips | 4200 | `0D1023FC` |
| ShipyardClick | 120 | `372F4A3C` |
| ShipyardBattleship | 1860 | `70E8FDC1` |
| ShipyardSink | 240 | `DC6F4C8C` |
| ShipyardSunk | 600 | `13986760` |
| ShipyardAI | 13500 | `15338DD5` |
| HormuzLoad | 900 | `52E29CB3` |
| HormuzAI | 12000 | `5B2CABB3` |
| HormuzNoShipyard | 27000 | `DBFADFE6` |
| HormuzTown | 1500 | `9EB3FE3F` |
| HormuzSupW | 9000 | `AEE96982` |
| HormuzFour | 3600 | `3F8D6CD5` |

`run-shipyard-tests-macos.sh` 49 of 49, `run-hormuz-map-tests-macos.sh` 27 of 27, the replay tests 13 of 13 on macOS (no
CRC of a test replay changed). Before the fixes (the old map.ini and additions with the new test hooks): 7 shipyard
checks failed (radar, colour, the prices, the steady fire); without `PitchLimitsGroundTargets` HormuzTown's battleship
shells the town's square by a Ctrl click and destroys its tunnel; with the old additions the Superweapon General
computer has no Barracks and no shipyard after 42000 frames.

**Seen in the gui-sandbox VM** (windowed, red player, `-testMapLookAt`): the transport's roof stripes in red, the ships
as red dots on the minimap, the battleship shelling a tunnel on the shore, both towns on their plateaus. The stripes are
the only house colour part of the transport's model; the tank boat (tugboat) still shows no colour.

New test hooks (`TestMap.h`): `-testMapAIFaction`, `-testMapAIStart` (the computers' factions and starts, to replay a
playtest's setup), `-testMapAttack` (a click on a target, `,force` the Ctrl click), `-testMapAttackGround` (the Ctrl
click on the ground), `-testMapShots` (every shot of a template's objects), and in `TEST_MAP list_object` `radar=`,
`health=`, `max_health=`, in `list_template` `house_color=` and `weapons=`.

### 10.12 The battleship's range: 1.5 times the Tomahawk's (owner, 07/12/2026)

**The owner's decision**: the battleship's gun (`EndBattleshipGun`, map.ini) kept the campaign gun's `AttackRange = 20000`,
the whole map. Its range is now **1.5 times the stock Tomahawk launcher's: 525**. The stock values (the game's own
`Data\INI\Weapon.ini` in `INIZH.big`, read, not copied):

| Weapon | AttackRange | MinimumAttackRange |
|---|---|---|
| Tomahawk launcher, `TomahawkMissileWeapon` | 350 | 100 |
| Nuke Cannon, `NukeCannonGun` (and its neutron shells, `NukeCannonNeutronWeapon`) | 350 | 150 |
| Inferno Cannon, `InfernoCannonGun` (for comparison) | 300 | |
| **The battleship, `EndBattleshipGun`** | **525** (20000 before) | 50 (unchanged) |

- **How far that is on the map**: like every weapon's, the range is counted from the edge of the ship's bounding circle
  (`Weapon::isWithinAttackRange`, `FROM_BOUNDINGSPHERE_2D`, the engine's rule; the target's circle too when it is an
  object). The battleship's circle is 96.9 (its geometry, 96 x 13), so a point on the ground is in reach up to 621.9 from
  the ship's centre, a building up to that plus its own radius. The Tomahawk's own circle is 18.
- **Nothing else acts map-wide.** The 20000 was the only map-wide number: the campaign's bombardment power was removed in
  the first version (10.2). The sight is the Rocket Buggy's (owner, 10.9): `VisionRange` 180, `ShroudClearingRange` 300.
  Choosing targets by itself (`AIUpdateInterface::getNextMoodTarget`) looks only within the sight times AIData's
  modifiers: a human player's ship 180 x 2.2 = 396 (`GuardOuterModifierHuman`), and only at targets already in range and
  not fogged; a computer's 180 x 1.333 = 240 (`GuardOuterModifierAI`; alert 1.1 and aggressive 1.5 times that, at most
  360). Between 396 and 525 the ship fires on an order at what the player sees, as the Tomahawk (range 350, sight 180)
  does. The sight was not changed (no other balance number changes).
- **The hill towns** stay safe by height (10.11, `PitchLimitsGroundTargets`, unchanged); at about 800 from the water they
  are now out of range too.
- **The check** (run-shipyard-tests-macos.sh, ShipyardBattleshipRange): two battleships held in place (`NAMED_SET_HELD`),
  each force-attacking the shore's ground, one 10 inside its reach, one 10 beyond; a Tomahawk on the shore. The checks:
  the battleship's two weapons have 1.5 times the Tomahawk's range, both read from the game (`TEST_MAP list_template
  weapons=slot:name:range`); the two targets lie 5 to 15 inside and beyond the reach, measured as the engine does (the
  ship's `radius=` in `TEST_MAP list_object`); the cursor says "possible" inside and "possible after moving" beyond; the
  ship inside fires (3 shots in 20 s), the one beyond never does; both stayed put. With the old 20000, 4 of the 6 checks
  failed. Every other shipyard and Hormuz run's checks pass as before.

- **Seen with a finite range**: in HormuzTown the second battleship's refused orders on the town (the cursor shows no
  attack; the test sends them anyway) now make it sail towards the town until the water ends, still without a shot
  (before, with 20000, the town was "in range" and it stayed). The run's checks pass as before; its CRC changed.
- **Seen in the gui-sandbox VM** (windowed, ShipyardBattleshipRange's map, `-noaudio`): the held battleship on the
  strait at the shore's level. The VM's known fault (10.6: the 3D view drawn once) froze the picture, so no shell in
  flight was caught; the shots themselves are in the run's `TEST_MAP shot` lines (frames 65, 321, 577, ...).

#### 10.12.1 Logic CRCs (07/12/2026, every run with `-noaudio`)

Equal on macOS arm64 (this branch, release), Linux x86_64 (casablanca, the CI's Docker image) and Windows x86 (the CI's
build of `5ab0236ee` on the gaming PC; the branch changes only map data and read-only test output), the same map files.
Changed: HormuzTown (the ship now sails, above) and the new ShipyardBattleshipRange; every other run is unchanged from
10.11.1 (the battleship's targets there were already within 525).

| Run | Frames | CRC |
|---|---|---|
| ShipyardUSA | 2400 | `EA1E95D3` |
| ShipyardUSANoPower | 1200 | `0E8471AA` |
| ShipyardGLA | 1200 | `2BF62E9B` |
| ShipyardShips | 4200 | `0D1023FC` |
| ShipyardClick | 120 | `372F4A3C` |
| ShipyardBattleship | 1860 | `70E8FDC1` |
| **ShipyardBattleshipRange** (new) | 660 | `69D788C2` |
| ShipyardSink | 240 | `DC6F4C8C` |
| ShipyardSunk | 600 | `13986760` |
| ShipyardAI | 13500 | `15338DD5` |
| HormuzLoad | 900 | `52E29CB3` |
| HormuzAI | 12000 | `5B2CABB3` |
| HormuzNoShipyard | 27000 | `DBFADFE6` |
| **HormuzTown** | 1500 | `001251F7` (was `9EB3FE3F`) |
| HormuzSupW | 9000 | `AEE96982` |
| HormuzFour | 3600 | `3F8D6CD5` |

`run-shipyard-tests-macos.sh` 55 of 55, `run-hormuz-map-tests-macos.sh` 28 of 28.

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
- 10.9: the hangar's picking by geometry (5) was not tried by a person; the fog fix was checked in the VM's log.
- 10.10: the windowed game in the gui-sandbox VM sometimes draws its 3D view only once (the cause is not known).
- The docks and the marker are drawn only (ships pass through them); the Z offsets fit a shore 8 above the water.
- The tank boat's and the transport's look, the battleship's length, all numbers but the owner's: by playtest (the
  battleship's range is the owner's decision, 10.12).
- A capture by a unit was not part of the headless test (the shipyard is given by script); capture is the game's own
  `CAPTURABLE` path, the same team change.

## 11. Our own button pictures: drawn from the models on the player's machine (07/12/2026)

**The owner's decision (07/12/2026)**: the shipyard's and the ships' buttons and portraits were other units' (the Battle
Bus, the Gattling Tank, the Crusader, the battleship, the aircraft carrier). They are now drawn from the objects' own 3D
models by each player's game, from the game data that player owns: nothing derived from EA's art is in the repository
or shipped, only the code and, in the map's INI, how to draw each picture.

- **`ModelCameo <image>`** (an INI block of END, `GameClient/ModelCameoCollection.h`): defines a MappedImage like a
  `MappedImage` block, whose picture is drawn instead of cut out of an interface texture. Fields: `Model = <name> [X:
  Y: Z:] [Scale:]` (repeatable: the shipyard is seven models, each with its Draw module's offset), `HideSubObject`,
  `Size = X: Y:` (the game's buttons are 60 x 48, its portraits 120 x 96), `Yaw`, `Pitch` (degrees: from where the
  camera looks), `Zoom` (1: the whole model fits), `Pan = X: Y:`, `Background = Water | Ground | None`, `GroundHeight`,
  `HouseColor = R: G: B:`. `ButtonImage`, `SelectPortrait` and a command button's `ButtonImage` name the image as any
  other. A general feature: any map (or the mod) can draw any object's picture this way.
- **How it is drawn**: `end_model::CameoRenderer` (`Core/Libraries/Source/EndModel`, plain C++20 shared by the game
  and the editor; the editor's W3D reader, texture decoder and model loader moved there): the models in their bind
  pose (W3D meshes, their DDS/TGA textures, ZHC and HOUSECOLOR parts in the house colour, hidden meshes and glows left
  out), a perspective camera fitted around them, a sun from the viewer's upper left, a water (or ground) plane with
  the models' shadow and a sky, 4 x 4 supersampling and a soft vignette, in the stock cameos' manner (the model large,
  cut off at the edges, a scene behind it). In software: the same with or without a window, so a headless game and
  CI draw it too, on every platform.
- **Where it is kept**: `end_model::CameoCache`, in the user's cache folder (`Platform::GetUserCacheDirectory()` +
  `cameos/`: `~/Library/Caches/GeneralsX/cameos` on macOS, `%LOCALAPPDATA%\GeneralsX\Cache\cameos` on Windows,
  `~/.cache/GeneralsX/cameos` on Linux): `<key>.tga` and `<key>.sources` (the digest of the bytes of every game file
  the drawing read, the model pixel count, those files). The key covers the request and the renderer's version; an
  entry whose files changed (a patch, a mod) is drawn again. Drawn when the map's INI is read, the next time read
  from the cache.
- **On screen**: `W3DDisplay::drawImage` puts a ModelCameo picture on a texture of its own
  (`W3DModelCameoTextures`, a power of two on each side, released with the display).
- **Logic**: none. Defining the image keys only its name (`findImageByName`), as a `MappedImage` block does, on every
  machine and whether drawn, cached or headless; the drawing reads files through `TheFileSystem` only.
- **The pictures** (`scripts/qa/maps/shipyard/map.ini`, placeholders for the owner): each ship from the front left
  (yaw 35, pitch 25; the battleship 40, 20, closer and panned), with its house colour flag (12) in a steel blue, over
  water; the shipyard from its sea side (yaw 230, pitch 35) over the water 8 below its land, without the searchlight
  (its beam reads as a line).
- **The editor** (`Editor/README.md`, "Map objects"): `mapobj.cameo` writes an object's two blocks from its Draw
  modules and points its pictures and the map's build buttons at them; `GET /map/cameos/<image>` draws one as the game
  does and answers it as a base64 PNG; `end-editor-cli --render-cameo <ini> <image> <out.png>`.

**Seen** in the gui-sandbox VM (windowed, `-testMapBuild`, `-testMapLookAt`): the four build buttons and the shipyard's
portrait in the control bar, the production queue's pictures, all drawn ones; `end-editor-cli --render-cameo` draws the
same pictures (the same model pixel counts as the game's `TEST_MAP model_cameo` lines). The screenshots are EA art
(the game's models) and stay out of the repository.

**Checks** (`run-shipyard-tests-macos.sh`, from the game's `TEST_MAP model_cameo` lines and `list_template`'s
`button_image=` and `portrait=`): the shipyard's and every ship's button and portrait, and every build button of every
shipyard, are ModelCameo pictures, none of them another unit's; each is drawn at its size, a model on at least a quarter
of its pixels, without warnings, the ten all different; each is in the cache folder after the first game, and the next
game reads all ten from it, the same pixels. Core tests (`cameo_tests.cpp`): a made-up model drawn (size, the model's
pixels and colour, the house colour, two models, the same picture twice), a missing model (background only, a
warning), the cache (found, another request missed, a changed texture not used), TGA and PNG, the ModelCameo reader.

## 12. The house colour flag on every ship (07/12/2026)

**The owner's decision (07/12/2026)**: every ship must clearly show its owner's colour; only the transport's two small
roof stripes did, and the tank boat's tugboat has no house colour part at all.

- **`EndHouseFlag`**: END's own model, made from scratch: a steel mast, a band around it and a swallow-tailed pennant,
  the band and the pennant `HOUSECOLOR` meshes (the engine paints them in the owner's colour,
  `W3DAssetManager::Recolor_Mesh`). Its source is a Python generator, `assets/generalsx-big/Art/W3D/EndHouseFlag.w3d.py`
  with `scripts/tooling/w3d_writer.py` (untextured meshes, one colour each, an HLOD): `build_big.py` runs it when it
  packs `generalsx.big` and packs `Art\W3D\EndHouseFlag.w3d` (no binary in the repository; GPL like the rest). The
  band reads from any heading, the pennant from the side.
- **On each ship**: a further Draw module, `ModuleTag_EndHouseFlag`, with `OkToChangeModelColor = Yes`, an `Offset` on
  its stern deck (the transport on its roof) and **`ModelScale`**, a new END field of `W3DModelDraw` (client only, like
  `Offset`: the module's model drawn that much larger, `W3DModelDraw::adjustTransformMtx`): 1.3 for the gunboat, the
  tank boat and the transport, 3.0 for the battleship. The offsets are in the object's space (times its Scale: the
  transport's 0.7, the battleship's 0.75). The editor's map view draws the piece with its `ModelScale` too.
- **Logic**: none; the module has no bones the logic asks for, and the logic CRCs of every shipyard run are the same as
  before (10.12.1).

**Seen** in the gui-sandbox VM (the green player): the battleship, the gunboat and the transport at RallyEast, each
flag green, the gunboats' and tank boats' flags at the rally point; readable at the game's default camera distance.

**Check** (`run-shipyard-tests-macos.sh`): every ship has the flag's Draw module with the flag's model, taking its
owner's colour (`list_template` `draw_models=` and `house_color=`), and the flag's model (read by the END Editor's model
reader from the app's `generalsx.big`) has house colour parts.

### 12.1 The editor, Windows, and the logic CRCs (07/12/2026)

- **The editor read the flag as the ship** (found with `mapobj.cameo` on the Hormuz map): a Draw module in `AddModule` of
  a map's block over a copied object replaced the copied model in the editor (the map view and the pictures showed a
  flag alone), while the engine adds it. It is a piece now (`ObjectFieldReader`; a `ReplaceModule`'d Draw module still
  replaces), checked by a core test.
- **Windows** (the CI's build of `9fa44fff2` in the Parallels VM): the pictures are drawn there too; the VM's game folder
  holds an older `generalsx.big` (the Mac's copy of the game data, shared into the VM), which wins over the new one next
  to the game, so there the flag is missing (a warning in the picture, no flag on the ships) until the game folder's
  `generalsx.big` is the new one. A player's install has to copy the new `generalsx.big` into the game folder with each
  build (END.app does it at launch; the owner's PC: pending). The pictures drawn without the flag on Linux x86_64 and
  Windows x86 are the same pixels (`pixels_crc`).
- **Logic CRCs**: every shipyard run is unchanged from 10.12.1, equal on macOS arm64 (this branch, release), Linux
  x86_64 (casablanca, the CI's Docker image, the branch's build) and Windows x86 (the CI's build of `9fa44fff2` in the
  Parallels VM, the maps as `.endmap`); the replay tests 13 of 13 on macOS, `run-hormuz-map-tests-macos.sh` 28 of 28.

| Run | Frames | CRC (macOS, Linux, Windows) |
|---|---|---|
| ShipyardUSA | 2400 | `EA1E95D3` |
| ShipyardUSANoPower | 1200 | `0E8471AA` |
| ShipyardGLA | 1200 | `2BF62E9B` |
| ShipyardShips | 4200 | `0D1023FC` |
| ShipyardClick | 120 | `372F4A3C` |
| ShipyardBattleship | 1860 | `70E8FDC1` |
| ShipyardBattleshipRange | 660 | `69D788C2` |
| ShipyardSink | 240 | `DC6F4C8C` |
| ShipyardSunk | 600 | `13986760` |
| ShipyardAI | 13500 | `15338DD5` |

