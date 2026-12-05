# END: the tech shipyard and ships (design)

Status: design, 05/12/2026. Nothing is built. Owner decisions are marked **(owner)**; everything else
is a proposal or an open question for the owner. No numbers here are decisions: stats, prices, build
times and names come from playtests. Engine paths are from master `435b6ca95`; INI facts are from
Zero Hour's `INIZH.big` (`Data/INI/...`) and maps from `MapsZH.big`, read in place, nothing copied
into the repository.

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

1. Which look (section 6), or a mix; and is the spawn point marked (a buoy) or not?
2. Which building counts as GLA's "War Factory" for ships 2 and 3 (the Arms Dealer)?
3. Ship 4: the battleship or the carrier (or both, later)?
4. Ships when the shipyard is lost or captured: they stay with their owner?
5. How the computer players learn to use it (section 5).
6. One shipyard per side of the strait, or one in the middle (on an island)?
