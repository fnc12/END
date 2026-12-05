// A new map (END-TERRAIN-EDITOR-DESIGN.md, phase T1): map.new builds it from the game's data (new_map/),
// opens it like any END map and saves it into the user Maps folder; the start positions' commands and the
// map-level check of Save and Play.
#include "editor_core.h"

#include "end_map/format.h"
#include "map_strings.h"
#include "new_map/game_data_reader.h"
#include "new_map/new_map_builder.h"
#include "new_map/new_map_size.h"
#include "textures/texture_help.h"

#include <algorithm>

namespace end_editor {

    namespace {
        std::string lower(std::string_view text) {
            std::string result(text);
            std::transform(result.begin(), result.end(), result.begin(), [](unsigned char c) {
                return char(std::tolower(c));
            });
            return result;
        }

        // A Targa header (WorldHeightMap::countTiles): true colour (type 2 or 10), 24 or 32 bits.
        bool readTargaSize(std::string_view header, int& width, int& height) {
            if (header.size() < 18) {
                return false;
            }
            const auto byte = [&](std::size_t at) {
                return int(std::uint8_t(header.at(at)));
            };
            if (byte(1) != 0 || (byte(2) != 2 && byte(2) != 10) || byte(16) < 24 || byte(16) > 32) {
                return false;
            }
            width = byte(12) | (byte(13) << 8);
            height = byte(14) | (byte(15) << 8);
            return true;
        }

        // The label of a map name in map.str: "MAP:" and its letters and digits ("Strait of Hormuz" ->
        // "MAP:StraitOfHormuz"), each word starting with a capital; "MAP:NewMap" when none are ASCII.
        std::string mapNameLabel(std::string_view name) {
            std::string label = "MAP:";
            bool wordStart = true;
            for (const char character: name) {
                const auto c = static_cast<unsigned char>(character);
                if (c < 0x80 && std::isalnum(c)) {
                    label.push_back(wordStart ? char(std::toupper(c)) : char(c));
                    wordStart = false;
                } else {
                    wordStart = true;
                }
            }
            return label.size() == 4 ? "MAP:NewMap" : label;
        }
    }

    std::filesystem::path EditorCore::userMapPath(std::string_view name) const {
        const std::string folder(name);
        return std::filesystem::path(this->userMapsFolder) / folder /
               (folder + std::string(end_map::Format::extension));
    }

    const TerrainType* EditorCore::findTerrainType(std::string_view name) const {
        const auto found = std::find_if(this->terrainTypes.begin(), this->terrainTypes.end(), [&](const auto& type) {
            return lower(type.name) == lower(name);
        });
        return found == this->terrainTypes.end() ? nullptr : &*found;
    }

    void EditorCore::writeNewMapDefaults() {
        // Terrain.ini: DefaultTerrain (Data/INI/Default/Terrain.ini) is what every type starts from; the
        // first copy of Terrain.ini wins, older ones (base Generals) add the names it lacks.
        this->terrainTypes.clear();
        TerrainType defaults;
        defaults.terrainClass = "NONE";
        std::string defaultText;
        if (this->files.read("data/ini/default/terrain.ini", defaultText)) {
            for (auto& type: parseTerrainTypeList(defaultText, defaults)) {
                if (type.name == "DefaultTerrain") {
                    defaults = type;
                    defaults.name.clear();
                }
            }
        }
        this->files.readEach("data/ini/terrain.ini", [&](const std::string& text) {
            for (auto& type: parseTerrainTypeList(text, defaults)) {
                if (!this->findTerrainType(type.name)) {
                    this->terrainTypes.push_back(std::move(type));
                }
            }
        });
        this->gameDataDefaults = GameDataReader().read(this->files);

        this->storage->remove_all<TerrainTextureRow>();
        this->pendingSwatches.clear();
        NewMapRow newMapRow;
        TexturePalette texturePalette;
        texturePalette.use3WayTerrainBlends = this->gameDataDefaults.use3WayTerrainBlends;
        const TextureHelp textureHelp;
        for (const auto& type: this->terrainTypes) {
            std::string header;
            int width = 0;
            int height = 0;
            const bool available = this->files.readPrefix("art/terrain/" + lower(type.texture), 18, header) &&
                                   readTargaSize(header, width, height) && width >= 64 && height >= 64;
            TerrainTextureRow terrainTextureRow{0,
                                                type.name,
                                                type.texture,
                                                type.terrainClass,
                                                type.blendEdges,
                                                type.restrictConstruction,
                                                available};
            if (available) {
                // WorldHeightMapEdit::loadImagesFromTerrainType: 64-pixel tiles, the largest square of at
                // most 10 x 10.
                const int tilesPerSide = std::min({width / 64, height / 64, 10});
                terrainTextureRow.tiles = tilesPerSide * tilesPerSide;
                terrainTextureRow.tileWidth = tilesPerSide;
                texturePalette.globalTextureClasses.push_back(
                    GlobalTextureClass{type.name, tilesPerSide * tilesPerSide, tilesPerSide, type.blendEdges});
            }
            terrainTextureRow.help = textureHelp.typeHelp(type, terrainTextureRow.tiles, terrainTextureRow.tileWidth);
            const auto id = this->storage->insert(terrainTextureRow);
            if (available) {
                this->pendingSwatches.emplace_back(id, type.texture);
            }
            // WorldBuilder paints a new map with the last texture class it loaded, the first type of
            // Terrain.ini it could load (it walks the types from the last one read).
            if (available && newMapRow.texture.empty()) {
                newMapRow.texture = type.name;
            }
        }
        this->editor.setTexturePalette(std::move(texturePalette), newMapRow.texture);
        if (!this->pendingSwatches.empty() && !this->queued<ReadTextureSwatches>()) {
            this->jobs.push_back(ReadTextureSwatches{});
        }
        newMapRow.waterHeight = std::int32_t(this->gameDataDefaults.waterPositionZ);
        newMapRow.sides = std::int32_t(2 + this->playableFactions.size());
        newMapRow.largestSide = NewMapSize::maximumMapSide;
        newMapRow.sizePresets = "100,150,200,250,300,400,500,600,800,1000";
        newMapRow.transferLimit = NewMapSize::transferLimit;
        this->storage->replace(newMapRow);
    }

    std::string EditorCore::accept(NewMap&& command) {
        if (!this->loader) {
            return "error:no_game";
        }
        if (this->userMapsFolder.empty()) {
            return this->refuse("error:no_user_maps",
                                "A new map is saved into the user Maps folder: there is none (maps.user)");
        }
        const auto* type = this->findTerrainType(command.texture);
        if (!type) {
            return this->refuse("error:unknown_texture",
                                "map.new: no " + command.texture +
                                    " in Terrain.ini (GET /terrain/textures lists them)");
        }
        command.texture = type->name;  // as Terrain.ini writes it: the engine compares it as written
        const auto target = this->userMapPath(command.name);
        std::error_code errorCode;
        if (!command.replace && std::filesystem::exists(target, errorCode)) {
            return this->refuse("error:map_exists",
                                "A map named " + command.name +
                                    " is in the Maps folder already; send it again with "
                                    "replace to write over it");
        }
        this->setMapState(target.string(), "loading", "Making the new map");
        this->jobs.push_back(std::move(command));
        return "";
    }

    void EditorCore::runNewMap(const NewMap& newMap) {
        const auto target = this->userMapPath(newMap.name);
        const auto fail = [&](const std::string& message) {
            this->storage->transaction([&] {
                this->clearMap();
                this->setMapState(target.string(), "error", message);
                this->editor.setNote(message, "error");
                this->publishEditor();
                return true;
            });
        };
        const auto* type = this->findTerrainType(newMap.texture);
        std::string header;
        int width = 0;
        int height = 0;
        if (!type || !this->files.readPrefix("art/terrain/" + lower(type->texture), 18, header) ||
            !readTargaSize(header, width, height)) {
            fail("map.new: the texture " + newMap.texture + " has no Targa image in Art/Terrain");
            return;
        }
        // WorldHeightMapEdit::loadBitmap: tiles of 64 x 64 pixels (WorldBuilder's TILE_PIXEL_EXTENT), the
        // largest square of at most 10 x 10 the image holds.
        const int tilesPerSide = std::min({width / 64, height / 64, 10});
        if (tilesPerSide < 1) {
            fail("map.new: the texture " + newMap.texture + " is smaller than one tile (64 x 64 pixels)");
            return;
        }
        NewMapGameData newMapGameData;
        newMapGameData.gameDataDefaults = this->gameDataDefaults;
        newMapGameData.factions = this->playableFactions;
        newMapGameData.textureClass = MapTextureClass{0, tilesPerSide * tilesPerSide, tilesPerSide, 0, type->name};
        newMapGameData.mapNameLabel = mapNameLabel(newMap.name);
        std::string error;
        auto mapBytes = NewMapBuilder().build(newMap, newMapGameData, error);
        if (!error.empty()) {
            fail("map.new: " + error);
            return;
        }
        // Its name in the game's map list: WorldInfo's mapName and that label's string in map.str.
        auto mapStrings = MapStrings::parse("");
        mapStrings.set(newMapGameData.mapNameLabel, newMap.name);
        MapSources mapSources;
        mapSources.path = target.string();
        mapSources.name = newMap.name;
        mapSources.mapBytes = std::move(mapBytes);
        mapSources.endMap = true;
        mapSources.stringsText = mapStrings.render();
        this->openMapSources(std::move(mapSources));
        if (!this->document) {
            return;
        }
        // Saved as soon as it is open (the preview needs the scene's colors), in the same update when the
        // map is small, else after the open's last slice.
        this->queueBeforeModelLoading(SaveMapTo{target.string(),
                                                false,
                                                false,
                                                "New map " + newMap.name + ": " + std::to_string(newMap.width) + " x " +
                                                    std::to_string(newMap.height) + " cells, border " +
                                                    std::to_string(newMap.border) + ", " +
                                                    std::to_string(newMap.startPositions) + " start positions"});
    }

    std::string EditorCore::startPositionWarning() const {
        if (!this->document) {
            return "";
        }
        const auto count = this->document->startPositions();
        if (count >= 2) {
            return "";
        }
        return "Warning: " + std::to_string(count) + " start position" + (count == 1 ? "" : "s") +
               " (the waypoints Player_1_Start, Player_2_Start...): with fewer than two the map is not in the "
               "game's skirmish and multiplayer lists";
    }

    void EditorCore::publishStartPositions() {
        if (!this->document) {
            return;
        }
        const auto count = this->document->startPositions();
        const auto& map = this->document->map();
        const auto players = mapPlayers(map, count);
        this->storage->remove_all<MapPlayerRow>();
        for (const auto& player: players) {
            this->storage->insert(MapPlayerRow{0,
                                               player.name,
                                               player.displayName,
                                               player.team,
                                               int(player.color),
                                               player.neutral,
                                               player.start});
        }
        this->editor.setTeams(mapTeams(map, count), players.empty() ? std::string() : players.front().team);
        // The start waypoints' colors and labels follow their number.
        for (const auto& entry: this->document->objects()) {
            if (entry.id != 0 && !entry.removed && startPositionOf(entry.object) != 0) {
                this->writeMapObject(entry.id);
            }
        }
        this->publishProperties();
    }
}
