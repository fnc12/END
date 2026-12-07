# END Editor: new maps and terrain editing (design)

Status: design, 02/12/2026. **T0 done (03/12/2026)**: the terrain model and its writer, `Editor/README.md`
"What works (step 14)"; see "T0 as built" at the end of 3.2. **T4 done (04/12/2026)**: water, `Editor/README.md`
"What works (step 15)"; see "T4 as built" at the end of 3.2. **T1 done (04/12/2026)**: a new map, `Editor/README.md`
"What works (step 16)"; see "T1 as built" at the end of 3.2. **T2 done (05/12/2026)**: the heights, `Editor/README.md`
"What works (step 17)"; see "T2 as built" at the end of 3.2. **T3 done (05/12/2026)**: the textures, `Editor/README.md`
"What works (step 18)"; see "T3 as built" at the end of 3.2. **T5 done (05/12/2026)**: passability and cliff textures,
`Editor/README.md` "What works (step 19)"; see "T5 as built" at the end of 3.2. T6–T7 are not started.

**Goal (owner).** The END Editor creates a new map and edits its terrain, so the owner and the
users can make the "Strait of Hormuz" map: a sea strait, coasts, islands (Kharg among them), oil
derricks and named areas. Every tool works with the mouse **and** as text through the agent server,
so a user can connect the editor to an AI of their own and describe the map
(`AGENTS.md`, "The editor follows the engine"). WC3's World Editor is the reference for the UX: the
terrain palette (raise, lower, plateau, smooth, ramp), texture painting with brush size and shape,
water level, cliffs, the new-map dialog. The engine's data model and names are the law. EA's
WorldBuilder (`GeneralsMD/Code/Tools/WorldBuilder`, unsupported) is reference only: it shows what
EA's own tool did with the same data.

Paths: `WHM` = `Core/GameEngineDevice/Source/W3DDevice/GameClient/WorldHeightMap.cpp`,
`WHM.h` = its header in `Core/GameEngineDevice/Include/W3DDevice/GameClient/`,
`MRWI.h` = `Core/GameEngine/Include/Common/MapReaderWriterInfo.h`,
`WB/` = `GeneralsMD/Code/Tools/WorldBuilder/src/`.

Contents:
1. What a map's terrain is (the engine's data)
2. What WorldBuilder offers, and what we mirror
3. Feature set and phases
4. The text/AI API: editing **and reading** the map
5. Performance
6. Showing AI edits in the editor (owner's wish, later phase)
7. Open / future: AI playtesting (owner's idea)
8. Open questions for the owner

---

## 1. What a map's terrain is

### 1.1 The container

A map is a DataChunk stream: the tag `CkMp`, a table of contents (name → id), then chunks with a
10-byte header (id, version, size). A file without the tag is refused (`GeneralsMD/Code/GameEngine/Source/Common/System/DataChunk.cpp:436-439`,
`WHM:516-519`). A chunk without a registered parser is skipped (`DataChunk.cpp:562-588`). Versions
are only checked with `>=`, so there is no "maximum version" check anywhere.

Every map the game loads, an EA `.map` or an `.endmap`, now goes through `TheEndMap`
(`GameLogic.cpp:1489` in `GeneralsMD/Code/GameEngine/Source/GameLogic/System/`): an EA map is
converted in memory, and the DataChunk readers get the `map_chunks` blob through
`CachedFileInputStream` (`Core/GameEngine/Source/Common/System/CachedFileInputStream.cpp:31-69`).
So a new map can be written as an `.endmap` (one SQLite file: `map_chunks`, `map_ini`, `map_strings`,
`map_files` with `preview.tga`, triggers; `Core/Libraries/Source/EndMap/src/schema.h:19-56`) and
every engine reader works on it unchanged. `END-TRIGGERS-DESIGN.md` 7 describes the format.

What WorldBuilder writes, and every shipped Zero Hour map has (counted over the 116 maps of
`MapsZH.big`): `HeightMapData` v4, `BlendTileData` v8, `WorldInfo` v1, `SidesList` v3,
`ObjectsList` v3, `PolygonTriggers` v4, `GlobalLighting` v3, `WaypointsList` v1
(`WB/WHeightMapEdit.cpp:570-799`, `WB/WorldBuilderDoc.cpp:280-313`).

### 1.2 Two parses

The game reads the same chunks twice: the logic parse (`W3DTerrainLogic.cpp:130` in
`GeneralsMD/Code/GameEngineDevice/Source/W3DDevice/GameLogic/`) registers `HeightMapData`,
`WorldInfo`, `ObjectsList`, `PolygonTriggers`, `SidesList` (`WHM:499-507`); the render parse
(`Core/GameEngineDevice/Source/W3DDevice/GameClient/W3DTerrainVisual.cpp:566`) registers
`HeightMapData`, `BlendTileData`, `GlobalLighting` (`WHM:509-514`). `WaypointsList` is read by
`TerrainLogic::loadMap` (`Core/GameEngine/Source/GameLogic/Map/TerrainLogic.cpp:1223`). The
`MapPreview` chunk is never read by the game (`Core/GameEngine/Source/GameClient/MapUtil.cpp:1342-1396`
is commented out); the preview is the `.tga` (or the `.endmap`'s `preview.tga` row).

There is **no required-chunk check**. What a missing chunk does (from the code, not tried): no
`BlendTileData` leaves `m_cliffInfoNdxes` null and the fix-up loop at `WHM:522-531` dereferences it;
no `GlobalLighting` keeps the previous map's lighting in `TheGlobalData`; no `WorldInfo` leaves the
dictionary empty (`WHM:429`). A new map therefore writes every chunk listed above.

### 1.3 HeightMapData (v4)

| Field | Meaning | Evidence |
|---|---|---|
| width, height | samples (vertices) per side, **border included** | `WHM:900-960` |
| borderSize | samples of border on each side (outside the playable area, drawn darker) | v3+, `WHM:919-923` |
| boundaries | list of playable rectangles (x, y cells from the border); the game uses boundary 0 (`m_activeBoundary=0`) | v4+, `WHM:929-940`; `W3DTerrainLogic.cpp:113-174` |
| dataSize + bytes | one byte per sample, `0..255` (`K_MIN_HEIGHT`, `K_MAX_HEIGHT`, `WHM.h:50-51`) | `WHM:958` |

- World units: `MAP_XY_FACTOR = 10` per cell, `MAP_HEIGHT_SCALE = MAP_XY_FACTOR/16 = 0.625` per
  height step (`Core/GameEngine/Include/Common/MapObject.h:57-58`). Heights span 0..159.375 world
  units; the playable area's corner is world (0, 0), sample (i, j) is at
  ((i − border)·10, (j − border)·10) (the editor's `MapRow` comment, `Editor/core/src/storage.h:210-213`).
- Size limits: each side ≤ `MAX_MAP_DIMENSION` 8192, width·height ≤ `MAX_MAP_AREA` 4096²
  (`MRWI.h:60-61`), border ≤ (side − 1)/2; `isValidTotalMapSize` (`WHM:857-873`). The editor's reader
  has the same checks (`Editor/core/src/map_file.cpp:16-34`).
- Shipped maps: border 10..200 (70 most often); sizes from 160×160 to 710×710 samples
  (MD_GLA05); multiplayer maps 270×340 (Tournament Desert) to 630×630 (Twilight Flame), most
  around 390..490 per side (read from `MapsZH.big` for this document).
- Not in the file: `m_seismicUpdateFlag`, `m_seismicZVelocities`, `m_cellFlipState` (computed,
  `WHM:949-955`, `WHM:1121-1128`, `WHM:2360`).

### 1.4 BlendTileData (v8): textures, blends, cliffs, passability

Per cell (`width·height` entries, all `Short`; `WHM:1107-1160`):

| Array | Meaning |
|---|---|
| `tileNdx` | the base texture: `tile << 2 \| (y & 1) << 1 \| (x & 1)`. A source tile (one 64×64 piece of a texture class image, upscaled to 256 by GeneralsX) covers 2×2 cells; the low bits pick the quarter. The tile of a class at a cell is `firstTile + (x/2) % w + w·((y/2) % w)` for a class of w×w tiles (`WB/WHeightMapEdit.cpp:978-1000`). |
| `blendTileNdx` | 0 or an index into the blend tile table: a second texture laid over the cell with an alpha ramp |
| `extraBlendTileNdx` | v6+: a third texture (3-way blends; used when GameData's `Use3WayTerrainBlends` is on, the default 1, `GlobalData.cpp:693`; `WHM:1133-1139`) |
| `cliffInfoNdx` | v5+: 0 or an index into the cliff UV table (stretched texture coordinates on steep cells) |
| cliff bits | v7+: **one bit per cell, "passable / impassable"**, rows of `(width+7)/8` bytes in v8 (`WHM:1143-1160`) |

Then the tables:
- `numBitmapTiles`, `numBlendedTiles`, `numCliffInfo`, the **texture classes** (firstTile, numTiles,
  width, a legacy int, the Terrain.ini name), the **edge classes** (custom blend edge textures),
  the **blend tiles** `TBlendTileInfo` (blendNdx, horiz, vert, rightDiagonal, leftDiagonal,
  inverted bits `INVERTED_MASK 1` / `FLIPPED_MASK 2`, longDiagonal, customBlendEdgeClass, each
  record ending with `FLAG_VAL 0x7ADA0000` or the parse throws; `TileData.h:34-46`, `WHM:1266-1270`),
  the **cliff infos** `TCliffInfo` (tileIndex, u0..u3, v0..v3, flip, mutant; `WHM.h:75-83`).
- Engine limits (`WHM.h:53-56`, `:85`): `NUM_SOURCE_TILES 1024`, `NUM_TEXTURE_CLASSES 256`,
  `NUM_BLEND_TILES 16192`, `NUM_CLIFF_INFO 32384`. The classes must also fit the terrain atlas:
  `updateTileTexturePositions` packs them on a grid of `TEXTURE_WIDTH/(TILE_PIXEL_EXTENT+TILE_OFFSET)`
  slots per side (`WHM:1634-1690`); in this fork that is 8192/(256+8) = 31 (`TileData.h:47-66`).
  Out-of-range per-cell indices are reset to 0 after reading (`WHM:520-533`).
- Texture classes come from Terrain.ini `TerrainType` entries: `Texture`, `BlendEdges`, `Class`,
  `RestrictConstruction` (`Core/GameEngine/Source/Common/TerrainTypes.cpp:42-52`).
  **`RestrictConstruction` is gameplay**: the build check refuses a footprint over such a tile
  (`GeneralsMD/Code/GameEngine/Source/Common/System/BuildAssistant.cpp:484-497`). So the texture
  palette shows it (with "?" help).

### 1.5 Passability is stored, and the engine's rule makes it from heights

- The game's cliff test is the **stored bit**: `W3DTerrainLogic::isCliffCell` →
  `BaseHeightMapRenderObjClass::isCliffCell` → `getCliffState` (`W3DTerrainLogic.cpp:340-344`,
  `Core/GameEngineDevice/Source/W3DDevice/GameClient/BaseHeightMap.cpp:1276-1299`). The pathfinder
  makes a cell `CELL_CLIFF` from it, `CELL_WATER` when a corner is under water, `CELL_OBSTACLE`
  only from objects (`Core/GameEngine/Source/GameLogic/AI/AIPathfind.cpp:808-842`), then grows
  cliffs by "pinched" cells (`AIPathfind.cpp:902-946`, `:700-770`). Physics, mines, building
  placement and the command cursor use the same test (`PhysicsUpdate.cpp:1815`,
  `GenerateMinefieldBehavior.cpp:198`, `PartitionManager.cpp:3813`, `CommandXlat.cpp:2331`).
- The rule that makes the bit from heights: a cell is a cliff when max − min of its four corners,
  in world units, is more than `PATHFIND_CLIFF_SLOPE_LIMIT_F = 9.8` (`WHM:61`, `WHM:2482-2500`):
  a height step of 16 or more inside one cell. Maps before v7 get every bit from this rule
  (`WHM:1158-1159`).
- v7 added "painting passable/impassable" (`MRWI.h:41-42`): WorldBuilder can set a bit by hand, and
  its `setHeight` recomputes the bits of the four cells around a changed sample, overwriting what
  was painted there (`WB/WHeightMapEdit.cpp:1651-1658`).
- The editor today reads the bits and throws them away (`Editor/core/src/map_file.cpp:83-87`);
  saving copies the chunk bytes, so they survive unchanged.

### 1.6 Water

- A water area is a **polygon trigger** with `isWaterArea` (v2+), a river has `isRiver` and
  `riverStart` (v3+), v4 adds the layer name (`Core/GameEngine/Source/GameLogic/Map/PolygonTrigger.cpp:135-238`).
  Points are integers (world units). Its height is the z of point 0
  (`TerrainLogic.cpp:2225-2248`); `getWaterHandle` takes the highest water polygon containing the
  point (`TerrainLogic.cpp:2142-2175`); `isUnderwater` is terrain height < water z
  (`TerrainLogic.cpp:2101-2136`). So **the coast is where the terrain rises above the water
  polygon's height**, not the polygon's outline: a polygon may cover the whole sea and the land
  inside it stays dry.
- Polygons with fewer than 2 points are dropped (`PolygonTrigger.cpp:194-201`).
- The look comes from Water.ini (`WaterSet`, `WaterTransparency`), which a map can override in its
  `map.ini` (`Core/GameEngine/Source/Common/INI/INIWater.cpp:89-104`; `W3DWater.cpp:1166-1173`). The
  editor already draws standing water with Water.ini's look (`Editor/core/src/map_scene.cpp:583-613`).
- Grid (wave) water needs a `WaveGuide1` waypoint and a matching GameData entry
  (`TerrainLogic.cpp:1098-1165`): not for the first phases.
- The areas work running in parallel (polygon triggers in the editor) owns polygon editing; water
  is the same object with the water flag and a height, so the water tools build on it (4.3).

### 1.7 Objects, start positions, players

- **Start positions** are waypoints named `Player_<n>_Start`, counted from 1 up to the first gap
  (`MapUtil.cpp:283-319`). `m_numPlayers` is that count and `m_isMultiplayer = numPlayers >= 2`
  (`MapUtil.cpp:677-678`): **a map with fewer than two is not in the skirmish or multiplayer
  lists** (`MapUtil.cpp:839`, `:1002-1008`). The start buildings go to `Player_<n>_Start`, an
  optional `Player_<n>_Rally` is their rally point (`GameLogic.cpp:616-628`). An
  `InitialCameraPosition` waypoint is read too (`MapUtil.cpp:283-319`).
- **Tech and supply positions** for the lobby preview are objects with `KINDOF_TECH_BUILDING` /
  `KINDOF_SUPPLY_SOURCE_ON_PREVIEW` (`MapUtil.cpp:150-157`): placing an oil derrick is enough.
- **SidesList.** `validateSides` adds the neutral player `""` and team `"team"` when missing and a
  default team `team<Name>` for each player (`Core/GameEngine/Source/GameLogic/Map/SidesList.cpp:776-868`),
  so the engine needs no more than the neutral side. But the **skirmish AI** needs a side whose
  faction matches the AI's side: `Player::init` otherwise turns the AI into a non-skirmish player
  ("won't really work", `GeneralsMD/Code/GameEngine/Source/Common/RTS/Player.cpp:797-824`), after
  `prepareForMP_or_Skirmish` moved the map's sides to the skirmish sides and loaded
  `SkirmishScripts.scb` (`SidesList.cpp:494-603`). Shipped multiplayer maps have exactly that set:
  Tournament Island's SidesList is the neutral player, `PlyrCivilian` (FactionCivilian) and one
  `Skirmish<Faction>` side per playable faction, the list WorldBuilder's "Add skirmish players"
  button makes (`WB/playerlistdlg.cpp:871-890`).
- **WorldInfo**: `weather` (→ `TheGlobalData->m_weather`, `WHM:750-759`), `mapName` (a string
  label such as `MAP:BoraBora`, looked up in the map's strings for the map list and save names;
  without it the file name is shown; `MapUtil.cpp:685-735`), `compression` (WorldBuilder only)
  (`GeneralsMD/Code/GameEngine/Include/Common/WellKnownKeys.h:894-903`).
- **GlobalLighting**: time of day, then per time of day terrain and object lights (v2/v3 add two
  more of each), then an optional shadow color (`WHM:769-841`). The game's own defaults are
  GameData.ini's `TerrainLighting*` / `TerrainObjectsLighting*` fields
  (`GeneralsMD/Code/GameEngine/Source/Common/GlobalData.cpp:257-330`).

### 1.8 Map list, preview, transfer

- The user Maps folder is scanned for `*.map` **and** `*.endmap`, each in a folder of its own name
  (`MapUtil.cpp:532-592`). The cache reuses an entry when the file size is unchanged
  (`MapUtil.cpp:616-650`); `-testMap` drops a user map's entry first (`TestMap.cpp:116-161`).
- Preview: 128×128 `<name>.tga` next to an EA map, the `preview.tga` row of an `.endmap`
  (`MapUtil.cpp:1246-1338`). The editor already renders it like WorldBuilder
  (`Editor/core/src/map_preview.h`).
- Transfer: an `.endmap` is one file, limit **16 MB** (`Core/GameEngine/Source/GameNetwork/ConnectionManager.cpp:118-128`),
  checked by the hardened reader and against the announced content digest
  (`ConnectionManager.cpp:143-240`). The mask is `0x81`, no side files (`GameInfo.cpp:534-536`).

### 1.9 The minimum valid new multiplayer map

From the loaders above (to be confirmed by the phase 1 test, which starts it headless):

| Part | Content |
|---|---|
| `HeightMapData` v4 | (W + 2B) × (H + 2B) samples, one boundary W × H, every sample the base height |
| `BlendTileData` v8 | one texture class, every cell its tile by `getTileNdxForClass`; blend, extra and cliff indices 0; cliff bits from the heights (all clear on a flat map); counts: bitmap tiles = the class's tiles, blend tiles 1, cliff infos 1 (slot 0 is "none") |
| `WorldInfo` v1 | `mapName` = a label of the map's strings, `weather` 0 |
| `SidesList` v3 | neutral + team; `PlyrCivilian`; one `Skirmish<Faction>` per playable faction (PlayerTemplate.ini), each with its `team<Name>`; no scripts (the engine loads `SkirmishScripts.scb`) |
| `ObjectsList` v3 | `Player_1_Start` .. `Player_N_Start` waypoints (N ≥ 2), each with a `waypointID` |
| `PolygonTriggers` v4 | empty, or the water areas |
| `GlobalLighting` v3 | the game's defaults (1.7) |
| `WaypointsList` v1 | empty |
| strings | the `mapName` label → the map's name |
| `preview.tga` | 128×128, made by the editor |

Saved as `Maps/<name>/<name>.endmap` in the user Maps folder (the editor never writes into the game
folders).

---

## 2. What WorldBuilder offers, and what we mirror

WorldBuilder's tools (`WB/../include/WorldBuilder.h:102-126`) all work the same way: on mouse
down a copy of the height map, while dragging the copy is changed and the view refreshed, on mouse
up one undoable swaps it in (`WB/CUndoable.cpp:101-130`). Brushes share a round or square
falloff: full strength inside width/2, then linear to 0 over `feather` cells
(`WB/Tool.cpp:71-139`).

| WorldBuilder tool | What it does | Ours |
|---|---|---|
| BrushTool | pulls heights toward a target height (plateau); width, feather, height, round/square (`WB/BrushTool.cpp:168-195`, `WB/brushoptions.cpp:177-207`) | **Plateau** |
| MoundTool / DigTool | raise / lower by `blend · amount` every 60 ms while held (`WB/MoundTool.cpp:162-186`) | **Raise / Lower** |
| FeatherTool | smooths toward the average over a radius, with a rate (`WB/FeatherTool.cpp:165-227`) | **Smooth** |
| RampTool | linear ramp between two points with a width (`WB/RampTool.cpp:139-172`) | **Ramp** |
| MeshMoldTool | presses a `.w3d` mold into the terrain (`WB/MeshMoldTool.cpp:226-262`) | later, if asked |
| TileTool / BigTileTool | paints a cell's / a square's texture (`WB/TileTool.cpp:149-205`) | **Paint** (round or square brush) |
| FloodFillTool | fills a texture region; Shift replaces map-wide; also the cliff-texture mode (`WB/FloodFillTool.cpp:105-111`) | **Fill**, **Cliff texture** |
| AutoEdgeOutTool | blends the edges of a texture region outward (`WB/WHeightMapEdit.cpp:1211-1442`) | automatic after Paint/Fill, and a tool |
| BlendEdgeTool | blends one cell from a source cell (`WB/BlendEdgeTool.cpp:78-81`) | later (fine work) |
| EyedropperTool | picks the texture under the cursor (Alt) | **Eyedropper** |
| BorderTool | edits the playable boundaries (`WB/BorderTool.cpp:121-155`) | later (resize phase) |
| WaterTool | draws a water polygon, or fills: traces where the water height crosses the terrain (`WB/WaterTool.cpp:197-488`) | **Water area**, **Water fill** |
| "passable" mode of Tile/BigTile | sets cliff bits by hand (`WB/TerrainMaterial.cpp:514-555`) | **Passability** (open question 8.4) |
| "Show Impassable Areas" | view of steep cells by a slope angle (`WB/wbview3d.cpp:2192-2194`) | a **passability overlay** from the stored bits (what the game uses) |
| New / Resize dialogs | width, height, border, initial height; resize with 9 anchors (`WB/NewHeightMap.cpp:122-231`, `WB/WHeightMapEdit.cpp:1782-1911`) | **New map** now, **Resize** later |

**Texture painting.** `setTileNdx` adds the class to the map when needed and clears the cell's
blend, extra blend and cliff entries (`WB/WHeightMapEdit.cpp:817-833`); `allocateTiles` refuses when
the tiles would pass `NUM_SOURCE_TILES` or the atlas has no room (`WB/WHeightMapEdit.cpp:887-926`).
`blendSpecificTiles` picks the blend shape from where the source cell is (same row: horizontal,
same column: vertical, else a diagonal; a long diagonal flips; `WB/WHeightMapEdit.cpp:1101-1200`) and
`findOrCreateBlendTile` reuses an identical record (`:1066-1098`). 3-way blends go into the extra
layer under rules about flips (`:1167-1195`). `autoBlendOut` flood-fills a region, absorbs foreign
cells surrounded by it and blends every border cell by how many sides it shares (`:1211-1442`).
`optimizeTiles` rebuilds the classes in order of first use and drops redundant blends
(`:1666-1774`). **We mirror these rules**: the result must be what the engine draws (the editor's
renderer already draws blends with the engine's per-corner weights, `Editor/core/src/map_scene.cpp:266-320`),
and a map painted by us must look like one painted by EA's tool. The known bugs we do not copy:
the stale `x`/`y` in `optimizeTiles`' cliff remap (`:1765-1768`), `removeCliffMapping` resetting
the cliff count to 0 instead of 1 (`:2581`), the `[i]`/`[j]` slip at `:270`.

**Cliff textures.** `doCliffAdjustment` stretches the UVs of steep cells along the slope so the
texture does not smear, matching neighbours and handling tiling wrap (`WB/WHeightMapEdit.cpp:2242-2569`,
`:2587-2757`, `:3118-3332`); its "steep" test (more than 7.5 units over a cell) differs from the
passability rule. WorldBuilder runs it only as an explicit flood-fill mode. We mirror it as a tool
(and maybe automatically, 8.5).

**New document.** WorldBuilder's dialog has no texture field: the map is painted with the last
texture class loaded from INI (`WB/WHeightMapEdit.cpp:150-155`); defaults height 16, 100×100, border
30 (`WB/WorldBuilderDoc.cpp:1246-1266`). It clears the sides to the neutral player
(`WB/WorldBuilderDoc.cpp:1288-1289`), adds a "Default Water" polygon over the whole map at GameData's
`WaterPositionZ` (`WB/WorldBuilderDoc.cpp:1299-1315`), and **keeps the previous map's WorldInfo and
lighting** (not reset). We choose the texture explicitly, and the lighting and WorldInfo from the
game's defaults, not from whatever was open before.

**Saving.** WorldBuilder writes the chunk versions of 1.1; it never checks start positions
(nothing warns about a missing `Player_1_Start`). We check them (3.2).

---

## 3. Feature set and phases

### 3.1 The core model

The terrain becomes editable data in the core, next to `MapDocument`'s objects
(`Editor/core/src/map_document.h:49-58`: today every chunk but ObjectsList and WaypointsList is
copied byte for byte):

- A `MapTerrain` value: width, height, border, boundaries, heights, the four cell arrays, the cliff
  bits, texture classes, edge classes, blend tiles, cliff infos, plus every field read but not
  modeled (the legacy int of a class) so that an unchanged terrain encodes to the same bytes.
- `TerrainEncoder` writes `HeightMapData` v4 and `BlendTileData` v8 (cliff rows of `(width+7)/8`
  bytes). `MapDocument::save` writes a terrain chunk **only when it changed**; otherwise the
  original bytes, as today.
- Terrain edits join the existing undo history (`MapDocument::begin/commit`, `Edit`): a terrain
  change records the touched cells' before and after (5.3), so one undo goes back through object,
  layer and terrain edits in order.
- The rules are classes named after their job (`AGENTS.md` style): `HeightBrush`, `TexturePainter`
  (getTileNdxForClass, blendSpecificTiles, autoBlendOut, optimizeTiles), `CliffRule`
  (setCellCliffFlagFromHeights), `CliffTextureMapper` (doCliffAdjustment), `WaterTracer` (the fill
  mode). Each gets its own core tests.
- **Deterministic tools.** Brush falloff and height results are computed in integers (fixed point)
  with a defined rounding, so the same command text gives the same map bytes on every platform.
  That makes "an AI script builds the map" reproducible and lets CI compare digests.

### 3.2 Phases

Every phase ships its mouse tools, its agent commands, **its read side** (4.4) and its "?" help
together; "a feature without its agent command is not done" (`AGENTS.md`).

| Phase | Content | Verified by |
|---|---|---|
| **T0. Terrain model and writer** (done 03/12/2026) | `MapTerrain`, the encoder, the passability bits kept instead of dropped, terrain in the undo history; no tools yet | core tests: encode(parse(chunk)) == chunk for fixtures (`test_map_writer.h`); a new `end-editor-cli --reencode-terrain` over every map of the archives: **the 116 version 8 maps re-encode byte for byte, the 34 older ones read back the same** (see "T0 as built"); `--roundtrip-maps` 150/150 unchanged |
| **T1. New map** (done 04/12/2026) | `map.new` and the New Map sheet: name, playable width and height (cells), border, base height, texture class, number of start positions (2..8; placed on a ring, movable afterwards), saved as `.endmap` (1.9); start positions movable and countable (`map.start`); the map-level check: fewer than two start positions → a warning on save and Play ("not in the multiplayer list") | core tests: the new map parses with no warnings, has every chunk of 1.9, start waypoints 1..N; **the game**: `-testMap <new>.endmap -headless` prints `TEST_MAP ok mode=skirmish positions=N` with AI opponents that own objects; the same run on macOS, Linux and Windows prints **the same `TEST_MAP logic_crc` lines**; the map list shows it with " (N)"; `--ui-check` on both clients: the sheet, the map shown, Play. **As built**: see "T1 as built" below |
| **T2. Heights** (done 05/12/2026) | Raise, Lower, Plateau, Smooth, Ramp; round/square brush, width, feather, strength; the cliff bits follow the engine rule on every changed cell; objects keep their height above the ground (they follow); the shape commands for the AI (4.2) | core tests per tool (exact bytes for a fixture stroke, clamping at 0 and 255, cliff bits by the rule, one undo step per stroke, undo back to identical bytes); `--ui-check` on both clients: a stroke with real mouse events raises the ground under the cursor, undo; `--perf` with a brush drag (5); the T1 game check on a map with hills and a cliff wall: `TEST_MAP ok` and equal logic CRCs on the three platforms. **As built**: see "T2 as built" below |
| **T3. Textures** (done 05/12/2026) | the texture palette (Terrain.ini classes with their `Class`, `BlendEdges`, `RestrictConstruction` and "?" help), Paint, Fill, Eyedropper, automatic edge blending (autoBlendOut rules), 3-way blends, optimize on save; refusal with a note when the map would pass a limit (1.4) | core tests: WorldBuilder's blend rules on fixtures (each blend shape, long diagonal, 3-way, reuse of identical records), limits refused, optimize; the editor's own render compared with the engine's look by `--map-snapshot`; `--ui-check` both clients; a painted map started headless (the engine reads the tables: `TEST_MAP ok`). **As built**: see "T3 as built" below |
| **T4. Water** (done 04/12/2026) | Water area (a water polygon trigger with a height), Water fill (trace where the water height meets the terrain, like WorldBuilder's fill mode), set the height of a water area; rivers later. Builds on the areas work's polygon editing | core tests: polygon written with the water flag and z on every point, the fill trace on a fixture basin; the game: a unit ordered into the sea does not path there (`CELL_WATER`), a ship does: a `TEST_MAP` line for the pathfinder's cell type at given points (new, small); `--ui-check` both clients. **As built**: see "T4 as built" below |
| **T5. Passability and cliff textures** (done 05/12/2026) | the passability overlay (the stored bits: what the game uses), the Passability brush (if 8.4 says so), Cliff texture (doCliffAdjustment) | core tests: bits written in v8 rows, the cliff UV rules on fixtures; the game: `TEST_MAP` cell types at points on both sides of a painted wall; equal CRCs on the three platforms. **As built**: see "T5 as built" below |
| **T6. Resize and boundaries** | Resize with anchor, border change, playable boundaries (BorderTool) | core tests: objects, polygons and waypoints shifted with the anchor; the game check |
| **T7. Showing AI edits** (section 6, later) | the edit stream, agent session state, client animations | section 6 |
| **Hormuz** (acceptance) | the owner's map, built once with the mouse and once by an AI through the agent server only | the map in the skirmish list, Play, the trigger set of `END-TRIGGERS-DESIGN.md` 13 running on its areas; crossing the strait: the tech shipyard of `END-SHIPYARD-DESIGN.md` (first version built 05/12/2026: `scripts/qa/maps/shipyard/map.ini`, section 10). **The AI-built map: first version 06/12/2026**, "Hormuz as built by an AI" below |

**T0 as built (03/12/2026).** `Editor/core/src/terrain/`: `MapTerrain` (`MapFile::terrain`), `TerrainDecoder`,
`TerrainEncoder`, `CliffRule`, `TerrainBlockCopier` and the undo step `TerrainChange` in `MapDocument`
(`changeTerrain`, `changeTerrainTables`; one history with the other edits), the store tables
`map_terrain_data`, `map_terrain_classes`, `map_terrain_boundaries`, and the read side `GET /map/terrain` and
`GET /map/terrain/at` (the terrain fields of 4.4's row; the water area, areas and nearest objects of that row come
with T4 and the areas work). Differences from the plan above, found on the data:
- "All 150 re-encode byte for byte" cannot hold for an encoder of version 8 only: 34 of the 150 maps have an older
  BlendTileData (31 version 7, 3 version 6; every HeightMapData is version 4). `--reencode-terrain` checks the
  116 version 8 maps byte for byte (all pass) and that the 34 older ones, written as version 8 and read again, give
  the same terrain (all pass). An edited older map is saved as version 8, as WorldBuilder would.
- Version 7's missing bits (the last cells of each row) come from the heights when read, like the engine built
  without `RETAIL_COMPATIBLE_CRC`; written as version 8 they are stored.
- Some shipped maps say 0 cliff infos (or 0 blend tiles); the model keeps an empty table so the count is written
  back as 0, and every per-cell index then reads as 0, as in the engine.
- The decoder's out-of-range indices are kept as `TerrainIndexRepair` records (none in the 150 maps besides the
  zero-record tables); a T3 tool that writes such a cell must drop its record.
- Not in T0: `--edit-maps` gains its terrain stroke with T2 (no terrain command exists before); the view's terrain
  chunks are not rebuilt after a terrain undo yet (T2, 5.1).

**T1 as built (04/12/2026).** `Editor/core/src/new_map/`: `map.new\t<name>\t<width>\t<height>\t<border>\t<base height>\t
<texture>\t<start positions>[\treplace]` (`NewMapCommandParser`; at most 1024 x 1024 with the border (below), heights 0..159.375,
2..8 start positions) builds the map with `NewMapWriter` (the chunks of 1.9 in
WorldBuilder's order and versions, written with a new `DataChunkWriter`; the terrain through T0's `TerrainEncoder`) and
`NewMapBuilder` (the start waypoints placed with `MapDocument::placeNamedWaypoint`, like the waypoint tool), opens it like
an END map and saves it as `<user Maps>/<name>/<name>.endmap` (its name: `mapName` = `MAP:<letters of the name>`, the name
itself in map.str, so the list shows "Name (N)"). `GameDataReader` reads GameData.ini as the engine does (Default, then
the file; `TimeOfDay`, `Weather`, `WaterPositionZ`, the three terrain and three object lights per time of day). The
texture class's tiles are counted from the TGA as WorldBuilder's `loadBitmap` counts them (64-pixel tiles, at most 10 x
10). `map.start\t<n>\t<x>,<y>` moves start n or places the next number (a gap is refused: the game counts up to the first
missing one), inside the playable area; `map.starts\t<count>` (0..8) places the missing ones on the ring and removes those
past the count; one undo step each; the map's players, teams and list name follow. The map-level check: Save and Play of
a map of fewer than two start positions add a warning to the note (kind `warning`, orange in both clients). Read side:
`GET /new_map` (the defaults, the size presets), `GET /terrain/textures` (Terrain.ini's types with `Class`,
`RestrictConstruction`, whether the game has the image). Both clients: File > New Map… (⌘N / Ctrl+N) with the "?" of each
setting (`editor_terms`, subject `new_map`). Measured and decided where the doc was silent (proposals, from WorldBuilder or
the engine):
- **Largest size (decision 7)**: the whole map, width and height plus the border on both sides, is at most 1024 x 1024
  (`NewMapSize::maximumMapSide`): border 30 → up to 964 x 964 cells, border 200 → 624 x 624. The sheets offer the presets
  that fit the border typed. Such a map is under 10 MB, inside the 16 MB transfer limit.
- The defaults are WorldBuilder's New dialog's: 100 x 100 cells, border 30, height 16 steps (10 world units, above the
  Default Water at GameData's 7); the texture WorldBuilder would paint with, the first Terrain.ini type whose image the
  game has (AsphaltType1 in Zero Hour; the three TRANSITION types before it have no TGA), 2 start positions.
- The skirmish sides are one per playable faction of PlayerTemplate.ini, as decided; Zero Hour's list has
  `FactionBossGeneral` (PlayableSide = Yes), which WorldBuilder's hard-coded button does not add, so a new map has
  `SkirmishBossGeneral` too (15 sides in all).
- The ring: an ellipse around the middle of the playable area at 0.35 of its width and height, start 1 in the south
  west, the others clockwise at equal angles (two face each other). The engine has no rule; positions are whole units.
- The Default Water's z is `WaterPositionZ` truncated to a whole unit (WorldBuilder's `ICoord3D`); its outline covers the
  border too, as WorldBuilder's.
- The shadow color written is W3DShadowManager's own default, `0x7FA0A0A0`, what WorldBuilder writes for a new map.
- `map.new` of a name in use is refused (`error:map_exists`) unless `replace`; the sheets ask before they replace.
- The map-level warning is shown for every map (an EA mission map too: it is true there, and Play says it starts it as
  a mission).
Verified: core tests, the game headless on macOS (`scripts/qa/maps/run-editor-new-map-test-macos.sh`: `TEST_MAP ok
mode=skirmish positions=4` with three AI opponents owning objects), `--roundtrip-maps` 150 of 150, the UI checks
(`--ui-check-new-map`) on both clients (Editor/README.md, step 16). Not verified: the same game run on Linux and Windows
(the equal `logic_crc` lines of the row above; only macOS was run).

**T4 as built (04/12/2026).** `Editor/core/src/water/`: the commands `water.area <name> <height> <polygon:...|rect:...>`
(made, or the outline and height of the water area of that name replaced), `water.fill <name> <x>,<y> <height>
[<spacing>]`, `water.height <name> <height>`, the water tool `terrain.tool water` with `water.mode area|fill` and
`water.tool_height` (`WaterCommandParser`, `WaterEditor`); WorldBuilder's fill ported as `WaterTracer`
(`fillTheArea` and `adjustSpacing` with the engine's numbers: `mapZtoHeight`'s +0.01, `getHeight`'s 0 outside the
data, ICoord3D truncation, 3000 steps, spacing 20); `WaterLocator` mirrors `getWaterHandle` / `isUnderwater` for the
read side: `GET /map/terrain/at` names the water area at a point and whether the ground is under it, `GET
/map/snapshot?layers=water` (the first layer of 4.4; `info` and the water areas with the playable cells the pathfinder
makes `CELL_WATER`). Both clients have the Water tool (Area / Fill, the height, "?" help) and a Height field for a
selected water area. The engine got only `-testMapCells` (read only, after the CRC line). Decisions taken where the
doc was silent, all from WorldBuilder or the engine (proposals for the owner):
- Water heights are whole world units (WorldBuilder's `Int`, the file's integer z), commands take 0..159.375 and round
  (`floor(h + 0.5)`); the tool's default is WorldBuilder's 7.
- With the water tool the water areas (only) are drawn and picked, like `PolygonTool::pickPolygon` under the water
  tool; the polygon trigger layer is not turned on (the rule of 7edfef761).
- `water.area` / `water.fill` with the name of an area (no water flag) or a waypoint is refused; a river is never
  edited (`water.height` refuses it: its banks have their own heights; rivers later).
- A fill's points are 20 units apart (WorldBuilder's dialog default); the agent command takes another spacing, the
  tool does not offer it.
- A version 1 PolygonTriggers chunk (no water flag) holding a water area is written as version 4.
- Grid (wave) water is not modeled by the read side (no `WaveGuide` maps in T4's scope).

**T2 as built (05/12/2026).** `Editor/core/src/heights/` and `terrain/`: the tools `terrain.tool raise|lower|plateau|
smooth|ramp` with `terrain.brush <round|square> <width> <feather>`, `terrain.strength`, `terrain.target`, `terrain.smoothing
<rate> [<radius>]`, `terrain.ramp_width` (`HeightCommandParser`, `HeightEditor`); a press on the ground starts a stroke (the
document's step stays open until the release: one undo step), the ramp's press and release are its ends. WorldBuilder's tools
ported as `BrushFalloff` (`calcRoundBlendFactor`, `calcSquareBlendFactor`, `getCenterIndex`), `HeightBrush` (MoundTool,
DigTool, BrushTool, FeatherTool's `mouseMoved`) and `TerrainRamp` (`applyRamp`); every sample a tool sets goes through
`TerrainHeightWriter` (`WorldHeightMapEdit::setHeight`: the four cells' bits by the rule, decision 4). The shape commands of
4.2: `terrain.height <shape> <set|raise|lower|at_least|at_most> <value> [<feather>]`, `terrain.smooth <shape> <strength>
[<radius>]`, `terrain.ramp <x0>,<y0>[,<z0>] <x1>,<y1>[,<z1>] <width>`, `terrain.heights <x0>,<y0> <spacing> <columns> <rows>
<values>` (`TerrainShapeParser`: `disc:`, `rect:`, `polygon:`, `path:`; `ShapeDistance`, `HeightShaper`); one undo step each;
the note says how many samples changed, by how much, and how many cells became impassable or passable. The view's chunks are
built again after every height edit, undo and redo (`MapDocument::takeChangedTerrain`, `TerrainChunkBuilder` moved out of
`buildMapScene`, `EditorCore::refreshTerrainView`): only the chunks over the changed samples (two samples around them for
the normals), the rows get the map row's new `terrain_revision`, the clients upload only those (5.1); the objects there are
written again (they keep their height above the ground). Read side: `GET /map/snapshot`'s `heights` and `passability`
layers with `grid` and `region` (4.4), the settings in `GET /state`. Both clients: the Heights tool in the placement bar,
its options row and the "?" of every term (`editor_terms`, subject `terrain`), the brush and the ramp drawn on the ground.
Decided where the doc was silent (proposals for the owner, all from WorldBuilder or the engine):
- **Integers** (3.1): the brushes' distances in 1/256 of a sample (a square root rounded down), weights in 1/65536,
  positions of the shape commands in 1/16 world unit, heights rounded `floor(x + 0.5)` like WorldBuilder's `floor(f + 0.5)`
  (the ramp cuts down like its `(UnsignedByte)` cast). A result can differ from WorldBuilder's floats only where a distance
  is within 1/256 of a sample of a brush edge.
- **One brush** (round or square, width, feather) for Raise, Lower, Plateau and Smooth; WorldBuilder keeps one per tool. Its
  defaults are WorldBuilder's (3 samples wide, feather 3; raise and lower 3 steps; plateau 16 steps; smooth rate 2, radius 1;
  ramp 20 a side). The brush is set in world units and rounded to whole samples (1..51, feather 0..20), the strength to whole
  steps (1..21): the answer and the store say the values used.
- **Square for every brush tool**: WorldBuilder's mound, dig and feather tools are round only (no square option); here the
  brush's shape applies to them too. Smooth uses the brush's width with no feather (WorldBuilder's feather tool has a size
  of its own).
- **Timing of a stroke**: raise and lower apply on the press and then at most every 60 ms of the editor's clock while the
  mouse moves (MoundTool's `MIN_DELAY_TIME`); plateau not twice on the same sample in a row (BrushTool); smooth at every
  move (FeatherTool). The shape commands apply once, so an AI's result does not depend on time.
- **Ramp**: made on the release (WorldBuilder applies it with a button of its options); the ends at the ground's height,
  bilinear over the samples (WorldBuilder takes the drawn triangles' height). `width` is the whole band: WorldBuilder's
  dialog value is half of it (`BuildRectFromSegmentAndWidth` goes that far on each side), so the default is 40. Every sample
  strictly inside the band is set; WorldBuilder's flood fill from the middle can miss samples of a band narrower than a
  cell's diagonal.
- **Shape commands**: a sample is weighted by its distance from the shape: full inside, then a straight fall over `feather`
  world units (the brushes' rule in world units). `terrain.smooth`'s strength is FeatherTool's rate / 255 (0..1), applied
  once, the radius 1 unless given. `terrain.heights` is bilinear between the four values around a sample, rounded to the
  nearest step; samples outside the grid are left. A shape that misses the map is refused with a note (no step). A shape
  command while a mouse stroke is open is refused ("Finish the stroke first").
- **The bits of unchanged samples**: like `setHeight`, every sample a tool visits gets its cells' bits from the rule, also
  when its height stays: on a map with painted bits (Tournament Desert has many) a brush clears those under it. Shown in the
  note ("N cells became passable").
- **Snapshot layers**: without `grid` the blocks are as many cells as make at most 64 on the longer side; the heights are
  the lowest, mean and highest sample at the corners of a block's cells; a passability character is `#` when a cell of
  the block has the stored bit, else `~` when one is under water, else `.`; rows from the south.
- **Bar**: one "Heights" tool in the placement bar (the tools would not fit with five more), its own row chooses Raise,
  Lower, Plateau, Smooth or Ramp; picking it again gives the height tool used last.
Not in T2: batches (`POST /commands`, decision 10's undo per batch) and `GET /map/changes`; the heights blob still lives in
the map row and is written whole after each change (5.2), the undo history is not capped by bytes (5.3).
Verified: core tests on the three platforms' compilers, `--roundtrip-maps` 150/150, `--edit-maps` terrain stroke and undo
150/150 to the original bytes, `--ui-check-heights` on both clients (macOS 28 ok, Windows 44 ok), `--perf` brush (macOS),
the game check (`run-editor-heights-test-macos.sh`): `TEST_MAP ok`, the wall a cliff, `logic_crc` AC9C97B2 on macOS and
Linux. Not verified: the Windows game run (no Windows game build at hand).

**T3 as built (05/12/2026).** `Editor/core/src/textures/`: the tools `terrain.tool paint|fill|eyedropper|blend` with
`terrain.texture <class>` (the Terrain.ini name; any case, kept as Terrain.ini writes it), Paint's brush the height tools'
(`terrain.brush`: its shape and width); the commands of 4.2 `terrain.paint <shape> <class> [auto|none]` (the cells whose
middle is in the shape, then the edges blended unless `none`), `terrain.fill <x>,<y> <class> [replace]`, and
`terrain.blend <x>,<y>` (the Blend tool: WorldBuilder's AutoEdgeOutTool); one undo step each, a Paint stroke one too
(`TextureCommandParser`, `TextureEditor`). WorldBuilder's `WorldHeightMapEdit` rules ported with the same order of work:
`TexturePainter` (getTileNdxForClass, getTextureClass, setTileNdx, getTexClassNeighbors, blendTile, blendSpecificTiles with
the 3-way rules of GameData's `Use3WayTerrainBlends`, findOrCreateBlendTile, autoBlendOut, blendToThisClass),
`TextureFiller` (floodFill, its replace and the class swap), `TileOptimizer` (optimizeTiles), `TextureClassAllocator`
(allocateTiles, canFitTexture) and `TextureAtlasFit` (updateTileTexturePositions on this fork's grid). An edit is worked
out on a copy of the terrain and what differs goes into the document (`changeTerrain`, `changeTerrainTables`); a written
cell drops its `TerrainIndexRepair` (T0's note). When a texture is new to the map the core makes the view's terrain
texture again (`TerrainAtlasBuilder`, moved out of `buildMapScene`; the map row's `atlas_revision`) and every chunk. Read
side: `GET /map/snapshot`'s `textures` layer (the dominant base texture per block, a legend with each class's cells and
`RestrictConstruction`), `GET /map/terrain/at`'s `blend_texture_class`, `extra_blend_texture_class`,
`restrict_construction`, `GET /terrain/textures` with `tiles`, `tile_width`, `color`, the "?" `help` and the open map's
`map_cells`; the tool's texture in `GET /state`. Both clients: the placement bar's Textures tool, its palette (Terrain.ini's
types under their `Class`, swatches, "?" of every type and term). Decided where the doc was silent (proposals for the
owner, all from WorldBuilder or the engine):
- **Paint's brush** is the height tools' brush (one brush, as T2 decided): its width in whole cells (WorldBuilder's Big Tile
  tool's width; its default 3), centered like `getCenterIndex`; the feather does not apply (WorldBuilder's tile tools have
  none). **Round** (WorldBuilder's tile tools are square only): the cells whose middle is within half the width of the
  brush's middle, plus `calcRoundBlendFactor`'s 0.05; widths 1 to 3 are the square.
- **Blending after Paint**: WorldBuilder's tile tools do not blend; its Auto Edge Out does, on a click. Here the release of
  a stroke (and `terrain.paint` unless `none`) runs `autoBlendOut` from every painted cell in the order painted, skipping
  cells already in a region it blended. **Fill does not blend afterwards**: WorldBuilder's floodFill keeps each filled
  cell's blend and turns the blends of the old texture around the region into blends of the new one, so the edges stay
  soft; an `autoBlendOut` after it would blend those edges twice. Fill, Eyedropper and Blend act at the press
  (WorldBuilder's Eyedropper and Auto Edge Out at mouseDown, its fill at mouseUp: a click is both). A stroke applies the
  brush every half cell between two mouse positions (WorldBuilder: every 2 pixels of the view).
- **Limits** (1.4): a texture the map lacks is refused before anything changes when its tiles would pass
  `NUM_SOURCE_TILES` 1024, the classes `NUM_TEXTURE_CLASSES` 256, or the classes would not fit the engine's terrain
  texture (`updateTileTexturePositions` on this fork's 31 x 31 grid of 256 + 8 pixel tiles, not WorldBuilder's 2048 atlas);
  the note names the limit and that Fill with replace can put it in place of a texture of the map. When the blend tiles
  would pass `NUM_BLEND_TILES` 16192, the edit is tried again on the tables optimized (WorldBuilder optimizes when a stroke
  adds a class and after every fill); still too many: refused, nothing changed (a stroke is taken back at its release).
  Fill of a texture that does not fit is refused, not turned into a replace (WorldBuilder asks a yes/no for that); replace
  with a texture the map lacks of more tiles than the old one does nothing, as in WorldBuilder.
- **How full the map is** (owner, 05/12/2026): the palette shows "Terrain texture: N% used" with a bar: the share of the
  engine's terrain texture (8192 x 8192 pixels) the map's classes take as `updateTileTexturePositions` packs them, each
  placed class w x w slots of 264 x 264 pixels (the tile with its padding); not a count of slots or tiles, since the texture
  is an area that holds a few big textures or many small ones. Its "?" says in plain words what it is and what happens at the
  limit (a new texture is refused; Fill with replace swaps one for another); when the tiles (1024), the classes (256) or the
  blend tiles (16192) are nearer to full, the "?" names that one. A texture the map lacks that would be refused now is greyed
  with the reason in its tooltip and "?". One measure for both (`TextureUsageMeter`): `TextureClassAllocator::check` refuses
  through it, so the line and the refusal cannot disagree. Store `map_texture_usage`, `map_texture_refusals`; agent
  `GET /terrain/textures` `usage`, `fits`, `refused_by` (with the detailed numbers).
- **Optimize on save**: when a step that changed the textures is done, the map is written with its tables optimized
  (`optimizeTiles`: the classes in order of first use, column by column as its loops go; identical blend tiles one, unused
  ones gone, a forced flip without a 3-way blend dropped, a blend of the cell's own tile removed); the open document keeps
  its own numbering, so the undo history stays valid. Not copied: the stale `x`/`y` of its cliff remap (a cliff info keeps
  its tile's place in its class) and a tile of no class becoming Terrain.ini's first type (it becomes the map's first class).
- A table that says it has 0 blend tiles gets its unused slot 0 before the first record (`m_numBlendedTiles` starts at 1).
- Not in T3: `updateFlatCellForAdjacentCliffs` (a painted flat cell next to stretched cliff cells takes their texture
  coordinates): with the cliff textures of T5. Custom blend edges (decision 8: later): the BlendEdges types are listed and
  explained but not painted, every blend is an alpha blend, the edge classes of a map are kept as they are.
- **The palette**: every Terrain.ini type, grouped by its `Class` (WorldBuilder's tree folders); WorldBuilder hides the
  BlendEdges types, here they and the types whose image the game lacks are shown greyed with their "?". Each type's swatch
  is its image halved down to 64 x 64 and its average color, read a slice per update after the game opened (the status
  row's `texture_swatch_revision`). The texture chosen at first is the one a new map is painted with (the first type the
  game has an image of).
- **Snapshot keys**: `a`..`z`, `A`..`Z`, `0`..`9` in the order of the map's texture classes, `?` a block of tiles of no
  class, `*` past 62 classes; a block shows the class most of its cells have as their base texture.
Verified: core tests on the three platforms' compilers, `--roundtrip-maps` 150/150, `--edit-maps` paint stroke and undo
150/150 to the original bytes, `--ui-check-textures` on both clients (macOS 50 ok, Windows 63 ok), `--perf` paint (macOS),
`--map-snapshot` of a painted map beside a WorldBuilder one (by eye), the game check (`run-editor-textures-test-macos.sh`):
`TEST_MAP ok`, `logic_crc` 96E79100 on macOS, Linux and Windows. Not done: a texture new to the map rebuilds the atlas and
every chunk (about 1 s on a 99-chunk map, 5.4 asks for less); `updateFlatCellForAdjacentCliffs` (T5).

**T5 as built (05/12/2026).** `Editor/core/src/passability/` and `textures/`: the Passability brush `terrain.tool passability`
with `terrain.passability_mode <passable|impassable>` (a press on the ground starts a stroke, every cell under the brush gets
the bit, the release ends it: one undo step), the overlay switch `terrain.passability_overlay <1|0>`, and the command an AI
uses, `terrain.passability <shape> <auto|passable|impassable>` (`PassabilityCommandParser`, `PassabilityEditor`; `auto` is
`setCellCliffFlagFromHeights`); the Cliff texture tool `terrain.tool cliff_texture` and `terrain.cliff_texture <x>,<y>`
(WorldBuilder's doCliffAdjustment, one undo step). WorldBuilder's cliff texture code ported as `CliffTextureMapper`
(doCliffAdjustment, updateForAdjacentCliffs, updateFlatCellForAdjacentCliffs, adjustForTiling, addCliffInfo) with its order of
work and its float arithmetic in the file's units (EA's 2048-pixel atlas of 64-pixel tiles: TEX_PER_CELL 1/64, a class
width x 64 / 2048 wide), compiled without fused multiply-add so a command gives the same bytes on every platform. T3's
leftover is done: a cell painted with a brush one cell wide (WorldBuilder's Tile tool, setTileNdx's `singleTile`) and every
blend (blendSpecificTiles) take coordinates joining the stretched cliff cells of their class next to them, as in WorldBuilder.
The overlay is built by the core: every terrain chunk row has the triangles of its impassable cells
(`map_terrain.impassable_indices`, into the chunk's own vertices), written again with the chunk after each edit, undo and redo;
the clients draw them red while `map_editor.passability_visible`. Read side: `GET /state`'s `passability_mode`,
`passability_shown`, `passability_visible`; the snapshot's passability layer counts `painted_cells` (the stored bit is not the
rule's); `GET /map/terrain/at`'s `cliff_texture_class` (`map_terrain_data.cliff_info_tiles`). The "?" of the new terms
(`editor_terms`, subject `terrain`: `passability_brush`, `passability_mode`, `passability_overlay`, `cliff_texture`,
`cliff_info`). Decided where the doc was silent (proposals for the owner, all from WorldBuilder or the engine):
- **The brush** is the one brush of T2 and T3 (shape and width in whole cells; no feather, like WorldBuilder's tile tools,
  whose "Painting pathing info" mode is the Passability brush), applied every half cell between mouse positions as Paint's.
  Its cells are Paint's (WorldBuilder's TileTool loops to the map's last sample column and row, so a brush there sets those
  bits too, as it does). Its modes are WorldBuilder's two buttons, Impassable at first (`m_paintingPassable` false); `auto`
  only in the command (there is no button for it in WorldBuilder; it restores what a height edit would make).
- **`terrain.passability`** takes the cells whose middle is in the shape, as `terrain.paint`. A command or stroke that changes
  no bit leaves no undo step and says so.
- **The overlay shows the stored bits only** (decision 4), red over each cell whose bit is set. WorldBuilder's view also colors
  cells by a slope angle, the border and cliff-mapped cells (HeightMap.cpp); those are not drawn. It is shown while the
  Passability brush is the tool (WorldBuilder turns its impassable view on with "Painting pathing info") and, for the other
  tools, with the switch (its View > Show Impassable Areas).
- **A height edit recomputes the cells it touches** (decision 4, T2's `TerrainHeightWriter`): a painted wall under a height
  stroke goes back to the rule, and the overlay shows it at once (the note of the height edit says how many cells became
  passable).
- **Cliff texture** acts at the press, like T3's Fill (WorldBuilder's flood fill acts at the release; a click is both). The
  steep test is WorldBuilder's (two neighbouring corners more than STRETCH_LIMIT / 2 = 0.75 cells of height apart: more than 12
  steps), not the passability rule. It is a texture edit: the map is saved with its tables optimized, as WorldBuilder
  optimizes after it.
- **Not copied from WorldBuilder**: the uninitialized edge length of a stretched cell's north neighbour (the order of its
  neighbours is longest edge first; the north edge is u2 - u3, v2 - v3 as its comment says); a division by zero in
  updateForAdjacentCliffs' "vertical edge" fix (an edge of no u span is left as it is instead of getting NaN coordinates);
  the uninitialized `flip` of a flat cell's info (written 0); the x87 inverse square root estimate (the exact one is used, so a
  map stretched by WorldBuilder can differ in the last bits); `removeCliffMapping`'s count of 0 (not used).
- **Cliff infos are never reused or dropped**, as in WorldBuilder (each click adds a record per stretched cell; optimizeTiles
  keeps them): a click that would pass `NUM_CLIFF_INFO` 32384 is refused with a note, nothing changed. A map whose table says 0
  records gets the unused slot 0 first (as T3 does for blend tiles; WorldBuilder would give the first record index 0, "not
  stretched").
- **Flat cells joining cliffs while painting** only for a brush one cell wide and for blends (WorldBuilder's two places);
  `terrain.paint` (a shape, no WorldBuilder counterpart) is the Big Tile tool's case: its cells lose their stretching.
Verified: core tests on the three platforms' compilers, `--roundtrip-maps` 150/150, `--edit-maps` Passability stroke and
undo 150/150 to the original bytes, `--ui-check-passability` on both clients (macOS 57 ok, Windows 65 ok; a real stroke and
⌘Z / Ctrl+Z back to the same bits), the game check (`run-editor-passability-test-macos.sh`): the painted wall on flat ground
`type=cliff`, both its sides `type=clear`, a gap painted passable on a steep wall `type=clear`, `logic_crc` 0665B663 on macOS,
Linux and Windows. Not done: the stretched textures compared by eye with WorldBuilder's in a 3D view.

**Renamed 07/12/2026 (owner): "Straight to Hormuz"** (a pun on the strait): the map list shows "Straight to Hormuz (4)" and the
builder writes `<user Maps>/Straight to Hormuz/Straight to Hormuz.endmap`; the repository folder `scripts/qa/maps/hormuz/` and
the test names (HormuzLoad, HormuzAI, ...) stay. The entries below keep the name of their day.

**Hormuz as built by an AI (06/12/2026), first version.** The skirmish map "Strait of Hormuz" (4) made from nothing with agent
commands only: `scripts/qa/maps/hormuz/build_hormuz_map.py` (map.new, terrain.heights / height / smooth / ramp, water.area,
terrain.paint / cliff_texture, map.ini.set, map.str.set, map.place, selection.*, polygon.create, triggers.set_all_text,
scripts.import, map.save), saved as `<user Maps>/Strait of Hormuz/Strait of Hormuz.endmap`; the same commands give the same
bytes. Two commands were missing and were added to the core: `map.ini.set` (the map's whole map.ini: the shipyard's objects)
and `scripts.import` (WorldBuilder's script file Import: the computer players' "[END additions] ships" groups and teams),
Editor/README.md. What the owner decided: a strait splits the map into two shores, nobody walks across; two neutral tech
shipyards on each shore (END-SHIPYARD-DESIGN.md 10, battleship 2000, 3000 since 07/12/2026); Kharg with oil derricks and no rules of its own; the
oil price follows the tension (hormuz.etg's rules unchanged; its area condition names this map's areas); the computer's
ship teams (10.8); the third playtest's fixes (a Center clear of the bases, the derricks the neutral player's, $100 from the
start). **Placeholders (ours, for the owner to correct):**
- 4 players, two per shore: start 1 south-west (700, 800), 2 north-west (700, 2700), 3 north-east (2800, 2700), 4 south-east
  (2800, 800); north an Iran-like coast, south an Oman / Musandam-like coast with a rocky headland in the middle.
- Size: Tournament B's, 3500 x 3500 playable, border 30. Land at 30, sea bed at 8, the water area "Strait" at 22 (the
  shipyard wants the shore 8 above the water). The strait runs west to east with a bend to the north in the middle,
  about 920 wide at the edges and 1100 in the middle; the coasts are cliffs (a 20-unit slope).
- Kharg: an island in the middle of the strait (480 x 340) with 3 TechOilDerricks and a beach on its north and south
  side; 2 derricks in the middle of each shore; a SupplyDock near each start and a SupplyWarehouse in the middle of
  each shore.
- Shipyards at x 900 and 2600 on each coast, turned to the water, 112 from its edge (look A); a beach (ramp, 160 wide)
  next to each, on its base's side.
- Areas: InnerPerimeter1..4 / OuterPerimeter1..4 (the skirmish AI's base areas; the outer ones to the water's edge,
  with the shore's shipyard and beach); for the trigger set Strait (the water area itself), Kharg, Center (1175..2325 x
  1395..2545, a square of side 1150 around Kharg clear of every inner perimeter), Oil North and Oil South (the shore
  derricks).
- The look: a gentle roll of the land (a 100-unit grid of heights, flat near the coasts and bases), foothills along the
  north edge, higher mountains along the south edge, hills in the corners; textures SandLargeType3 / SandLargeType4 for the
  two shores with patches, SandType3wet and SandMediumType9blue2 under water, CliffLargeType9 stretched on the coasts,
  SandMediumType13b beaches, RocksType6 on hills; palms, desert shrubs and rock clusters placed by a seeded generator.
- **The hill towns (07/12/2026, the owner's design; every position, building and size a placeholder):** a small town
  on the hills in the middle of each shore's far edge, north (centre 1760, 3300) and south (1760, 230): a plateau at 56
  (LAND + 26), its flat top 540 x 380, a walkable slope of 220 around it; packed earth (DirtMediumType8), a main street
  west to east and two cross streets (Cobble02), a road down the slope towards the strait, and a free square in the
  middle (140 x 110, CobblestoneType1) for a GLA Tunnel Network or a Sneak Attack exit; 11 stock civilian buildings
  (Mogadishu houses, shops, a small apartment, an arched house, a dome) facing the streets, and props (a well, food
  carts, a cart, crates, barrels, street lamps, palms). Areas "Town North", "Town South" and their "... Square". **Why
  the battleship cannot shell them** (END-SHIPYARD-DESIGN.md 10.11): height. Its gun cannot aim at anything 10 or more
  above the ship (EA's pitch limits of that gun, and with END's `PitchLimitsGroundTargets` not at the ground there
  either); a ship floats at 26 and the towns stand at 56. Its range stays the whole map, so the rest of each shore,
  the bases included, stays under its fire. The other ships' guns do not reach 800 inland. A GLA player who lands
  can walk up into a town and build a tunnel there that the sea cannot touch, so a tunnel from shore to shore is
  possible.
**Checked** (`scripts/qa/maps/run-hormuz-map-tests-macos.sh`, `-noaudio`): the map starts as a 4-player skirmish named
"Strait of Hormuz", the 6 triggers compile and run (no missing function, none failed), the income shows $100, the
shipyards and derricks are the neutral player's, the strait is water on both sides of Kharg, the shores, Kharg and every
beach are passable land, and a flood fill over all 55301 cells of the band between the coasts finds **no ground path from
one shore to the other**. **The computer players and the shipyards (decision of 06/12/2026, tentative: the coordinator's, on the owner's word to
take its recommendation on technical forks).** At first the computer player took no shipyard on this map: the stock
skirmish scripts' tech capture team hunts with the capture button (`TEAM_HUNT_WITH_COMMAND_BUTTON`,
`CommandButtonHuntUpdate::scanClosestTarget`) over its "Tech Buildings" list (TechOilDerrick, TechHospital, ... no
shipyard; the attack priority set matches templates exactly) and took the nearest target without asking whether it could
get there: after its shore's two derricks its infantry walked to the coast facing Kharg and stayed. Chosen:
- **an engine change**: a capture hunt skips a building its unit cannot reach on its own locomotors (the pathfinder's
  terrain zones, `AIUpdateInterface::isQuickPathAvailable`; read only, the same on every machine). Only capture hunts
  change; the replay tests (stock skirmish AI on stock and custom maps) keep their CRCs on the three platforms;
- **the shipyard on the list**: every side's "[END additions] ships" group gives EndTechShipyard the stock set's priority
  (5000) in its faction's "Tech Building Priority" (`scripts/qa/maps/shipyard/ai_additions.py`), so the team takes the
  nearest shipyard it can reach like any tech building.
The alternative, if the engine change causes trouble: map-side only, an END addition sending the side's capture infantry
to its own shore's shipyard (no engine change; every shipyard map carries it). With the change: the computer player
(seed 1, China Tank General, north-east) took both north shipyards, built gunboats, a battleship and a transport, and its
invasion crossed the strait, drove up a south beach and unloaded in the local player's base.
**The owner's first playtest (06/12/2026, replay `ototo.rep`: him, USA Superweapon General, south-east, against one GLA
Stealth General computer, north-west; 31:51, traced headless with positions).** The computer took both north shipyards
and built 2 transports, 18 gunboats and 9 battleships; its land attack teams (terrorists, combat bikes, rocket buggies,
bomb trucks, rebels) stood at the water's edge of its own shore, up to about eight of them at a time between minutes 10
and 30: the stock teams end their attack with `TEAM_HUNT`, whose target (`AIHuntState`, `AI::findClosestEnemy`) was the
nearest enemy across the strait, and the path to it ends at the shore. The owner asked that land teams not wait at the
shore and that a computer without shipyards go for its superweapon (and GLA for a Sneak Attack tunnel), else defend.
Built (tentative, the coordinator's decision for the engine part):
- **Engine**: a hunter whose locomotors are ground only hunts only targets it can get to (terrain zones,
  `isQuickPathAvailable`) or already reaches with its weapons (`PartitionFilterReachableTarget`); with none left it stays
  where it is. Ships, amphibious units and aircraft hunt as before. The replay tests keep every CRC.
- **Map side** (`ai_additions.py`, each side's "[END additions] ships" group): once the side has owned a shipyard and owns
  none, it builds its faction's superweapon (the stock scripts fire it when ready), and a GLA side fires its Sneak Attack
  whenever the power is ready.
Checked: Hormuz games with one computer player (seeds 1 to 3, China Tank, USA Superweapon, China; traced) show no land
unit of the computer at the coasts after the first minutes; with the shipyards destroyed at 8 minutes by a test script
(`hormuz/no-shipyard-test.json`) the computer built its superweapon (China Tank General: its nuclear missile launcher at
10.6 minutes). Not checked: the Sneak Attack in a game (the computer did not have the power in these runs). Logic CRCs
with these changes (macOS = Linux; Windows below): HormuzLoad `F88DE46D` and HormuzFour `967D7BD1` unchanged, HormuzAI
`DA871503` (the map's additions changed), HormuzNoShipyard (27000 frames) `0D1C2FD7`; the shipyard map's ShipyardAI
`0FDD4E6F`, its other runs unchanged; the replay tests unchanged (macOS 13/13, Linux 13/13).
Logic CRCs with the engine change, the same map file: HormuzLoad (900 frames, 3 computer players) `F88DE46D`,
HormuzFour (3600, 3) `967D7BD1`, HormuzAI (18000, 1) `BEAE08A8`, equal on macOS arm64 and Linux x86_64 (casablanca, the CI's
Docker image) and Windows x86 (the CI's build of 5da7fc81b in the Parallels VM). The replay tests keep every CRC (macOS
13 passed, Linux 13 passed; Windows in the VM 8 passed and the other 5 with every compare equal, failing only for the VM's
lack of Python and the traces on the shared folder, as before). `--roundtrip-maps`
150 of 150 byte for byte.

Throughout: the **EA map round trip stays unchanged** (`--roundtrip-maps` 150/150 byte for byte;
`--edit-maps` gains a terrain stroke and its undo, which must give back the original bytes), the
core tests run on the three CI platforms, `Editor/README.md`'s Test coverage table gets a row per
feature, and the cross-platform replay tests stay green (no engine change in T0–T4; T4/T5 add only
`TEST_MAP` output).

A test map for the game checks is **made at run time** by `end-editor-cli` from a command script
(`map.new`, strokes, paint, water, start positions), never committed and never made of EA assets,
like `scripts/qa/maps/run-map-scripting-tests-macos.sh` does for triggers.

---

## 4. The text/AI API

The agent server (`Editor/README.md`, "Agent server"; `Editor/core/src/agent/`) already takes one
command line per `POST /command` and answers reads from readers over the store. Terrain adds
commands (parsed once into typed values in `commands.h`, refused before anything runs when
malformed) and, with **equal weight (owner, 02/12/2026)**, reads: the AI must see what it made as
data, the way a browser agent reads a page through its accessibility tree, and check that its edit
changed what it intended. An image is the second channel.

### 4.1 Units and shapes

- Positions in world units, origin at the playable area's corner, as `map.place` takes them.
  Heights in world units (0..159.375), rounded to the 0.625 steps; the answer says the value used.
- A **shape** is one argument, parsed into `std::variant<Disc, Rectangle, Polygon, Path>`:
  `disc:<x>,<y>,<radius>`, `rect:<x0>,<y0>,<x1>,<y1>`, `polygon:<x>,<y>;<x>,<y>;...`,
  `path:<width>;<x>,<y>;<x>,<y>;...` (a band along a polyline: coasts, ramps, roads of ground).
  `feather` (world units) softens the edge like WorldBuilder's brushes.
- Names are the engine's: texture classes by their Terrain.ini name, water areas and areas by their
  polygon trigger name, start positions by n (`Player_<n>_Start`).

### 4.2 Editing commands

Mouse tools (the client sends the tool and its settings; strokes are the existing
`map.press` / `map.drag` / `map.release` with ground points, the gesture rules stay in the core,
`Editor/core/src/map_editor.h:14-24`; one stroke = one undo step):

| Command | Meaning |
|---|---|
| `terrain.tool\t<raise\|lower\|plateau\|smooth\|ramp\|paint\|fill\|eyedropper\|blend\|cliff_texture\|passability\|water>` | the active tool (`object`, `waypoint`, `road`, `bridge` stay) |
| `terrain.brush\t<round\|square>\t<width>\t<feather>` | brush shape and size (world units) |
| `terrain.strength\t<value>` / `terrain.target\t<height>` | raise/lower amount per step; plateau height |
| `terrain.texture\t<class>` | the texture Paint and Fill use |

Shape commands (what an AI uses; each is one undo step, each answers with its effect, 4.4):

| Command | Meaning (WorldBuilder / engine counterpart) |
|---|---|
| `map.new\t<name>\t<width>\t<height>\t<border>\t<base height>\t<texture>\t<start positions>` | a new map (1.9) |
| `terrain.height\t<shape>\t<set\|raise\|lower\|at_least\|at_most>\t<value>\t<feather>` | plateau / mound / dig; `at_least` raises an island without cutting existing hills, `at_most` digs a sea bed without filling valleys |
| `terrain.smooth\t<shape>\t<strength>` | FeatherTool |
| `terrain.ramp\t<x0>,<y0>[,<z0>]\t<x1>,<y1>[,<z1>]\t<width>` | RampTool (ends at the ground when no z) |
| `terrain.heights\t<x0>,<y0>\t<spacing>\t<columns>\t<rows>\t<values>` | a grid of heights (comma separated, row by row from the south), interpolated onto the samples: an AI draws a coarse relief in one call |
| `terrain.paint\t<shape>\t<class>[\t<blend auto\|none>]` | TileTool/BigTileTool + autoBlendOut on the edge |
| `terrain.fill\t<x>,<y>\t<class>[\t<replace>]` | FloodFillTool |
| `terrain.cliff_texture\t<x>,<y>` | the cliff-texture mode |
| `terrain.passability\t<shape>\t<auto\|passable\|impassable>` | `auto` = the engine's rule from heights; the others only if 8.4 allows painting |
| `water.area\t<name>\t<height>\t<polygon>` | a water polygon trigger (creates or replaces it) |
| `water.fill\t<name>\t<x>,<y>\t<height>` | WaterTool's fill: the outline traced where the water meets the terrain |
| `water.height\t<name>\t<height>` | every point's z |
| `map.start\t<n>\t<x>,<y>` / `map.starts\t<count>` | place or move `Player_<n>_Start`; set how many exist |
| `map.resize\t...`, `map.boundary\t...` | phase T6 |

Areas (named polygon triggers such as "Strait" and "Kharg") come from the areas work; objects
(derricks) from `map.place`; triggers from `triggers.*`.

**Batches.** `POST /commands` takes several command lines; all are parsed first (one malformed line
refuses the whole batch with its line number), then run as **one undo step**, and the answer has
each line's effect. An AI then builds "the strait" as one step the user can undo.

Example, an AI building the start of the strait (heights in world units; `BeachSand` and `IslandSand` stand for Terrain.ini class names):

```bash
A=http://127.0.0.1:47800
curl -s -X POST $A/command --data-binary $'map.new\tHormuz\t480\t400\t60\t12.5\tBeachSand\t2'
curl -s -X POST $A/commands --data-binary $'terrain.height\tpath:900;0,2200;1600,1900;3200,2100;4800,1700\tat_most\t0\t300
terrain.height\tdisc:2900,1500,250\tat_least\t15\t120
water.area\tSea\t6.25\tpolygon:0,0;4800,0;4800,4000;0,4000
terrain.paint\tdisc:2900,1500,280\tIslandSand'
curl -s "$A/map/snapshot?grid=40&layers=heights,water,passability"
```

### 4.3 Typed at the boundary

Each command is a struct in `commands.h` (`NewMap`, `TerrainHeight { Shape shape; HeightMode heightMode;
float value; float feather; }`, ...), `Shape` and `HeightMode` are a `std::variant` and an
`enum class`; the parser checks numbers, ranges (height 0..159.375, width/height/border by the
engine's limits, start positions 2..8) and point lists once. What depends on the map (a texture
class Terrain.ini has, a water area's name, a limit the map would pass) is checked when it runs and
answered with 409 and a note, as today. Requests (`GET`) are typed the same way in
`agent/request_parser.h`.

### 4.4 Reading the map (owner, 02/12/2026)

**(owner)** The AI reads the map as structure first; a picture is secondary. The model sees the
real data and verifies that an edit did what it meant.

Built on the existing `GET /state` and the readers (`Editor/core/src/agent/readers/`: a
`TerrainReader` beside `MapReader`, injected by reference, fakes in the router tests):

| Request | Answer |
|---|---|
| `GET /map/snapshot?grid=<cells>&layers=<list>[&region=x0,y0,x1,y1][&format=json\|text]` | **the map as structure**: `info` (name, size, border, playable rectangle, height range, the map's `revision`), and per layer: `heights` (a grid of `cells` × `cells` world units per entry: min, mean, max), `textures` (dominant texture class per grid cell + a legend: name, cell count, `RestrictConstruction`), `passability` (rows of characters: `.` clear, `#` cliff, `~` water, with the counts), `water` (areas: name, height, points, cells under water), `areas` (polygon triggers: name, layer, points), `objects` (counts by template and kind, and each object with id, template, position, owner; `?template=` filters), `starts` (n, position), `players`. `region` reads a part at full resolution (one entry per cell). `format=text` gives one character per grid cell (height band digit, `~`, `#`, `1`..`8` for start positions, `$` for supply/tech positions) with a legend: a compact view a language model reads well. |
| `GET /map/terrain/at?x=..&y=..` | one point: ground height, texture, blend, cliff bit, under which water area, which areas contain it, the nearest objects |
| `GET /map/changes?since=<revision>` | **the diff**: every step since that revision (also undo and redo), each with its source (user or agent), its command line, the cell rectangle it touched, cells changed, height change (min, max, mean), texture cells before → after by class, cliff bits set/cleared, water and areas added/changed/removed, objects placed/moved/removed (ids) |
| `GET /map/snapshot?...&since=<revision>` | only the grid entries that differ from that revision |
| every command's answer | `revision` before and after and its own `changes` (the same shape), so "since the last command" needs no second request |
| `GET /terrain/textures` | Terrain.ini's texture classes: name, `Class`, `BlendEdges`, `RestrictConstruction`, the "?" help, its average color, whether the map uses it |
| `GET /map/image.png?size=<px>&layers=<list>[&region=...]` | **the second channel**: a top-down picture made by the core on the CPU (the preview's coloring, `Editor/core/src/map_preview.cpp`, at any size, with overlays: water, cliff hatching, area outlines and names, start labels, objects as dots). Works headless (`--serve`). |

The diff comes from the undo history: every `Edit` already knows what it changed before and after;
a journal keeps per step the summary above (not the data), keyed by the document's `revision`
(`map_document.h:92-95`), so `since` is cheap. After an undo past a revision the answer says so.

**What exists today for images.** `--map-snapshot` renders a map **file** from disk with the
client's GPU renderer (default view, `--top`, `--look`), on macOS and Windows; it does not see the
running editor's unsaved edits. `--snapshot` and `--gif` are for models. The core writes only the
128×128 preview at save. The agent server has no image endpoint. So: the CPU top-down image above
first; a 3D view of the live editor (the client renders on request, through a request row in the
store) only if the AI needs perspective (8.11).

---

## 5. Performance

Targets: a brush stroke updates the picture at the client's frame rate on the biggest shipped maps
(710×710 samples, MD_GLA05; the "2016-era map size" of the request is read as the sizes the game
ships) and on a typical 4–6 player map (490×490), in both clients; undo of a full-map operation is
instant.

**Today's layout.** The core writes terrain as 32×32-cell chunks, one store row each, "so an edit
can replace only the chunks it touches" (`Editor/core/src/map_scene.h:29-37`); each cell has its own
four 56-byte vertices (`map_scene.h:17-27`): 224 bytes per cell plus 24 bytes of indices. That is
about 113 MB of vertices for 710×710 (54 MB for 490×490), and 229 KB + 24 KB per chunk. Both
clients replace the whole terrain when the scene changes (`Editor/macos/MapView.swift:747`,
`:803-832`; `Editor/windows/EndEditor/Render/MapRenderer.cs:207-211`, `:308-328`). The whole height
map is a blob in the `map` row (`storage.h:230`), which the clients use for picking.

**Changes.**
1. **Dirty chunks only.** An edit marks the cells it changed; normals need one cell around, so the
   dirty rectangle grows by one; only those chunks are rebuilt (`buildChunks` per chunk,
   `map_scene.cpp:168`) and their rows replaced, each with a `revision`. The map row gets a
   `terrain_revision`; a client reads only rows newer than the last it has and re-uploads only
   those buffers. A brush of width 20 cells touches at most 4 chunks: about 1 MB per update.
2. **Heights per chunk.** The heights blob moves into the chunk rows (33×33 samples each) so a
   stroke does not rewrite 0.5 MB per update; picking reads them per chunk.
3. **Strokes coalesce.** Drag samples arriving within one update are applied together; the store is
   written once per update (the existing slice rule, about 40 ms and 4 MB, `Editor/README.md`
   "Layout"). While a stroke is active the client reads the store at its frame rate instead of the
   10-per-second limit of idle reads.
4. **Texture changes** rebuild only the atlas when a class is added; painting with classes the map
   has only rebuilds chunks.
5. **Optional later:** shared vertices with per-cell attributes in a texture would cut the vertex
   data by about four; only if the measurements ask for it.

**Undo memory.** A step keeps, per touched 32×32 block, a copy of the block's state before its first
change in that step (copy on first touch): heights 1 byte per sample, the four cell arrays 8 bytes
per cell, cliff bits 1 bit; the after state is the current data or the next step's before. A stroke
over 4 blocks costs about 40 KB; a full-map operation on 710×710 about 4.5 MB. The history is capped
by bytes (oldest steps dropped), the cap set from measurements; table changes (classes, blend
tiles) are small and stored whole.

**Measured by** `--perf` with new scenarios on both clients (the gui-sandbox VM and the Windows VM,
as in step 4 and step 8): a 3-second brush drag on MD_GLA05 and on Tournament Island: frame
intervals, missed vsyncs, the longest core update, store bytes written per update, main-thread
time; the UI check fails above a threshold set from the first measurements (as the loading checks
do).

**Later** (owner's decision, 05/12/2026; not urgent):
1. **A new texture goes into free atlas space.** Today a texture new to the map makes the core build the
   whole terrain texture and every chunk again (about 1 s of the map view standing still on the first press
   of a stroke, `--perf` paint). Instead the new class is placed into free space of the existing atlas (the
   same packing as `updateTileTexturePositions` gives it, so the layout stays the engine's) and only that
   region is uploaded; chunks whose cells do not use it keep their texture coordinates.
2. **`--perf` on Windows and in CI.** The Windows client gets the `--perf` scenarios the macOS one has, and
   CI runs `--perf` with a threshold on the longest map frame, so a freeze like the one above fails a check.

---

## 6. Showing AI edits in the editor (owner's wish, 02/12/2026; later phase)

**(owner)** When the AI edits, the editor shows it with an effect: for example a "cinematic mode"
like WC3's black bars at the top and bottom (the user's controls are taken away, they just watch).
Edits are clearly visible and nicely animated: the terrain rising, a texture spreading, an area
drawing itself, objects appearing. The camera can move to where the change happens. It is a
selling point: "watch the AI edit your map". **Not required for the first terrain phases** (T7).

What the core exposes (clients decide nothing, they animate what the store says):
- **Agent session state** in the store: active or not, since when, the last request, whether a
  batch is running. The agent server knows it already (a request in flight, `pending_jobs`).
- **An edit stream**: a table of steps (the same journal as `GET /map/changes`) with the source
  (agent or user), the kind, the world rectangle, and what an animation needs: for terrain the
  before heights of the touched chunks (the after state is the current data), for textures the
  cells and the stroke's start point (to spread from), for areas and water the points in order, for
  objects the ids. Rows are kept for a short window and dropped after.
- **Pacing**: an option for the agent server to answer a command only after the client reports its
  animation done (a store row the client writes back through a command), so an AI's edits are
  watchable instead of landing all at once.

Open UX questions for the owner:
- Can the user interrupt (Esc takes control back) and does that pause the AI or only the camera?
- Does the AI wait for each animation (watchable, slower) or does the editor play them behind (fast
  AI, a queue to watch)? A speed control?
- Camera: fly to every change, or only when the change is off screen?
- Undo while watching: one step per AI request, per batch, or per session?
- Recording: should the editor record the session as a video or GIF to share?

---

## 7. Open / future: AI playtesting (owner's idea, 02/12/2026)

**(owner)** Before the first public launch, the AI tests the map, headless and visually in the
game. Fast reactions may need a small fast local model, "like the amygdala", that hands off to a
big model when thinking is needed; how is not known yet. Recorded as the owner's idea only; the
model part is not designed here.

What exists: `-testMap` with `-headless` runs a map for a number of logic frames and prints
`TEST_MAP` lines: start, players and money, deposit amounts, map objects, the END map identity,
`logic_crc`, save/load (`Core/GameEngine/Source/Common/TestMap.cpp:113-566`). That is a fixed
script, not an interactive game.

What the game would need (questions, not decisions):
- A structured read of the game state (players, money, units with positions and orders, the
  visible map), the game's counterpart of the editor's `GET /map/snapshot`.
- Commands that act like a player (orders through the same message stream a player's input and a
  replay use, so logic and CRCs stay the engine's), the counterpart of `POST /command`.
- Local only and off unless asked, like the editor's agent server; it must not change the
  simulation or its CRC.
- Headless (fast, many games) and visual (screenshots of the real game) modes.
- Open: does the playtest talk to the game directly, or through the editor (Play already starts
  the game and reads its log)? What should a playtest report: errors, balance numbers, "the AI got
  stuck at the strait"?

---

## 8. Open questions for the owner

Only decisions the code cannot make:

1. **Format of new maps.** Save new maps only as `.endmap` (one file; Play already writes one), or
   also offer EA's `.map`?
2. **Defaults of a new map.** Lighting and WorldInfo from the game's defaults (GameData.ini), or a
   "new from a shipped map" option that copies a map's lighting and time of day? Should a new map
   get WorldBuilder's "Default Water" area over the whole map at GameData's `WaterPositionZ`, or no
   water until the author adds it?
3. **Skirmish sides.** A new multiplayer map gets `PlyrCivilian` and one `Skirmish<Faction>` side per
   playable faction from PlayerTemplate.ini (what the skirmish AI needs, 1.7). Automatic, or a
   choice in the New Map sheet? (This also decides what happens when END has factions of its own.)
4. **Painted passability.** The engine reads stored bits, so painting "impassable" on flat ground (or
   "passable" on a steep slope) works in the game. Offer the Passability brush? And should a height
   edit recompute painted cells, as WorldBuilder does, or keep them?
5. **Cliff textures.** Stretch the texture of steep cells automatically after each height edit, or
   only with the explicit tool, as WorldBuilder?
6. **Height import.** Import heights from a grayscale image (for example a real elevation map of the
   strait)? If real-world data is used, its license must allow it in a map.
7. **Largest new map.** The engine takes up to 8192 per side and 4096² samples, but an `.endmap` is
   transferred only up to 16 MB, and terrain alone is about 9 bytes per cell. Which sizes should
   the New Map sheet offer?
8. **Custom blend edges** (the `BlendEdges` textures): mirror them in T3 or later? The editor's
   renderer does not draw them yet (`map_scene.cpp:316`).
9. **Rivers** (`isRiver`, flowing water): needed for Hormuz, or later?
10. **Undo granularity for the AI**: one step per command, per batch (proposed), or per session?
11. **Image channel**: is the core's top-down image enough for the AI, or should the client's 3D
    view of the live editor be requested too?
12. The UX questions of section 6 and the playtesting questions of section 7.

## Decisions (owner, 02/12/2026; confirmed 04/12/2026)

Answers to the open questions above. Items 1, 6, 9 and 10 and the Passability brush in 4 are the
owner's answers. Where he asked "what is right" (2, 3, the recompute in 4) or did not answer
(5, 7, 8, 11), the entry was a **proposal** that mirrors the engine and EA's own tool
(WorldBuilder). **On 04/12/2026 the owner confirmed items 1, 2, 3, 4 (the recompute), 5 and 7 as
written here** ("New Map is the base of everything: you open a new map with a virgin palette and
start sketching"); 8 and 11 stay proposals. The same day he replaced 7 (below).

1. **Format**: new maps are saved only as `.endmap`. (Confirmed 04/12/2026.)
2. **Defaults of a new map**: lighting and WorldInfo are written explicitly from the game's own
   defaults (GameData.ini), never inherited from the previously open map (WorldBuilder's bug). A
   new map gets WorldBuilder's "Default Water" area over the whole map at GameData's
   `WaterPositionZ`, as EA's tool does: terrain below that height is sea. Copying lighting from a
   shipped map can come later as a separate command. (Confirmed by the owner 04/12/2026.)
3. **Skirmish sides**: added automatically to a new multiplayer map (`PlyrCivilian` + one
   `Skirmish<Faction>` per playable faction), the set every shipped multiplayer map has and the
   skirmish AI needs. (Confirmed by the owner 04/12/2026.)
4. **Painted passability**: the Passability brush is offered. A height edit recomputes the cells
   it touches, as WorldBuilder does; the overlay shows the stored bits so the author sees it. (The
   recompute confirmed by the owner 04/12/2026; it applies from T2, the height tools.)
5. **Cliff textures**: only with the explicit tool, as WorldBuilder (T5). (Confirmed by the owner
   04/12/2026.)
6. **Height import from an image**: not needed. The goal is an interesting map on a recognizable
   theme, not a copy of the real strait; coasts are drawn with shapes (by hand or by an AI).
7. **Largest new map**: **1024 x 1024 with the border inside** (owner, 04/12/2026; first it was the sizes that fit
   16 MB). Not tied to the file size: maps may get extra layers later (like the underground in Heroes 3).
8. **Custom blend edges**: later.
9. **Rivers**: later, if the playtests of the map's gameplay ask for them.
10. **Undo for the AI**: both. `cancel last command` undoes one command, `cancel last batch` undoes
    the whole last batch (a batch is one undo step, its commands can also be undone one by one).
11. **Image channel**: the core's top-down image first; the client's 3D view later.

