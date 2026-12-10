#pragma once

#include "core/game_data.h"
#include "core/map_models_change.h"
#include "core/terrain_change.h"
#include "core/objects_data.h"
#include "model/map_header.h"
#include "model/map_polygon_trigger.h"
#include "model/map_scene.h"
#include "model/preview_model.h"
#include "storage.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor::client {

    // The client's read-only connection to the core's store (storage.h), through sqlite_orm. The core is the only
    // writer; a table it has not made yet, or a read between its transactions, gives nothing until the next tick.
    class StoreReader {
      public:
        explicit StoreReader(std::string_view databasePath);

        // The SQLite release of this connection: the client checks it is the core's pinned one.
        std::string sqliteVersion() const;

        std::optional<StatusRow> status();

        GameData gameData();

        std::vector<MapListRow> maps();

        std::vector<ObjectRow> objects();

        // The objects with every command set, button and armor, and the open map's layer.
        ObjectsData objectsData();

        // The preview's model row without its pose: name, state, message, revision.
        std::optional<ModelRow> modelHeader();

        // The preview's model with its pose; its parts and textures only `withGeometry` (else those of `previous`).
        PreviewModel previewModel(bool withGeometry, const PreviewModel& previous);

        // The preview model's animations by name.
        std::vector<std::string> animationNames();

        std::vector<TerrainTextureRow> terrainTextures();

        std::vector<EditorTermRow> editorTerms();

        std::optional<MapHeader> mapHeader();

        // The open map without its models.
        MapScene mapScene();

        std::vector<std::string> mapWarnings();

        std::vector<MapPlayerRow> mapPlayers();

        std::vector<MapObjectRow> mapObjects();

        std::vector<MapLinkRow> mapLinks();

        std::vector<MapPolygonTrigger> mapPolygonTriggers();

        std::vector<MapWaterRow> mapWater();

        std::vector<PolygonTriggerTermRow> polygonTriggerTerms();

        // The ground after an edit: the heights and the chunks built again after `revision`.
        TerrainChange terrainChange(std::int64_t revision);

        std::optional<MapTextureRow> terrainAtlas();

        // Model textures with ids above `afterId`.
        std::vector<MapModelTextureRow> mapModelTextures(std::int64_t afterId);

        // Models loaded since `afterId` (ready or failed, not pending), with their parts.
        std::vector<MapModel> mapModels(std::int64_t afterId);

        std::optional<MapEditorRow> mapEditor();

        std::vector<std::int64_t> mapSelection();

        std::vector<MapPolygonDraftRow> polygonDraft();

        std::optional<PlayRow> play();

        std::optional<MapTextureUsageRow> textureUsage();

        // The textures the open map could not take now, with the core's reason.
        std::vector<MapTextureRefusalRow> textureRefusals();

        // The object's properties dictionary as the map stores it.
        std::vector<MapPropertyRow> mapObjectProperties(std::int64_t objectId);

      private:
        Storage storage;
    };
}
