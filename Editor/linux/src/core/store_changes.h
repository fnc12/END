#pragma once

#include "core/editor_change.h"
#include "core/game_data.h"
#include "core/map_models_change.h"
#include "core/map_objects_change.h"
#include "core/map_progress.h"
#include "core/objects_data.h"
#include "core/opened_map.h"
#include "core/polygon_triggers_change.h"
#include "core/preview_change.h"
#include "core/terrain_change.h"
#include "model/map_edit_state.h"
#include "model/map_properties_data.h"
#include "model/map_triggers.h"
#include "storage.h"

#include <optional>
#include <string>
#include <vector>

namespace end_editor::client {

    // What a read of the store found changed since the read before (nothing: unchanged). Made on the core's
    // thread, taken by EditorModel on the UI thread.
    struct StoreChanges {
        std::optional<StatusRow> status;
        std::optional<GameData> gameData;
        // Only the map list changed (a map saved into the user Maps folder).
        std::optional<std::vector<MapListRow>> maps;
        // The object templates and the open map's layer (a new game, or the open map's layer changed them).
        std::optional<ObjectsData> objectsData;
        // The map row's path: what the map changes below belong to.
        std::string mapPath;
        std::optional<OpenedMap> openedMap;
        std::optional<MapProgress> mapProgress;
        std::optional<MapEditState> mapEditState;
        std::optional<MapObjectsChange> mapObjectsChange;
        std::optional<PolygonTriggersChange> polygonTriggersChange;
        std::optional<TerrainChange> terrainChange;
        std::optional<MapModelsChange> mapModelsChange;
        std::optional<EditorChange> editorChange;
        std::optional<PlayRow> playRow;
        std::optional<PreviewChange> previewChange;
        // The texture palette again (its swatches were written after the game opened).
        std::optional<std::vector<TerrainTextureRow>> terrainTextures;
        std::optional<MapTextureUsageRow> textureUsage;
        std::vector<MapTextureRefusalRow> textureRefusals;
        std::optional<std::vector<PolygonTriggerTermRow>> polygonTriggerTerms;
        std::optional<std::vector<EditorTermRow>> editorTerms;
        // The open map's name, WorldInfo and strings (a new map, or properties_revision grew).
        std::optional<MapPropertiesData> mapProperties;
        // The open map's END triggers, when their tables changed or an Apply was answered (empty without a map).
        std::optional<MapTriggers> mapTriggers;

        bool empty() const;
    };
}
