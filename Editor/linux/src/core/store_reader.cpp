#include "core/store_reader.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <system_error>

namespace end_editor::client {

    using namespace sqlite_orm;

    StoreReader::StoreReader(std::string_view databasePath) :
        storage(makeStorage(std::string(databasePath),
                            {.open_forever = true, .open_mode = sqlite_orm::db_open_mode::readonly})) {}

    std::string StoreReader::sqliteVersion() const {
        return sqlite3_libversion();
    }

    std::optional<StatusRow> StoreReader::status() {
        if (auto statusRow = this->storage.get_pointer<StatusRow>(1)) {
            return std::move(*statusRow);
        }
        return std::nullopt;
    }

    GameData StoreReader::gameData() {
        GameData gameData;
        for (auto& warningRow: this->storage.iterate<WarningRow>(order_by(&WarningRow::id))) {
            gameData.warnings.push_back(std::move(warningRow.text));
        }
        gameData.maps = this->maps();
        gameData.roadTypes = this->storage.get_all<RoadTypeRow>(order_by(&RoadTypeRow::id));
        gameData.factions = this->storage.get_all<FactionRow>(order_by(&FactionRow::id));
        gameData.playerColors = this->storage.get_all<PlayerColorRow>(
            multi_order_by(order_by(&PlayerColorRow::index), order_by(&PlayerColorRow::id)));
        if (auto newMapRow = this->storage.get_pointer<NewMapRow>(1)) {
            gameData.newMapRow = std::move(*newMapRow);
        }
        gameData.terrainTextures = this->terrainTextures();
        gameData.editorTerms = this->editorTerms();
        return gameData;
    }

    std::vector<MapListRow> StoreReader::maps() {
        return this->storage.get_all<MapListRow>(order_by(&MapListRow::name).collate_nocase());
    }

    std::vector<ObjectRow> StoreReader::objects() {
        return this->storage.get_all<ObjectRow>(order_by(&ObjectRow::name).collate_nocase());
    }

    ObjectsData StoreReader::objectsData() {
        ObjectsData objectsData;
        objectsData.objects = this->objects();
        for (auto& commandSetSlotRow: this->storage.iterate<CommandSetSlotRow>()) {
            if (commandSetSlotRow.slot < 1 || commandSetSlotRow.slot > 18) {
                continue;
            }
            objectsData.commandSets[commandSetSlotRow.setName].at(std::size_t(commandSetSlotRow.slot - 1)) =
                std::move(commandSetSlotRow.button);
        }
        for (auto& commandButtonRow: this->storage.iterate<CommandButtonRow>()) {
            auto name = commandButtonRow.name;
            objectsData.commandButtons.insert_or_assign(std::move(name), std::move(commandButtonRow));
        }
        for (auto& [name]: this->storage.select(columns(&ArmorRow::name), order_by(&ArmorRow::name))) {
            objectsData.armors.push_back(std::move(name));
        }
        if (auto layerRow = this->storage.get_pointer<LayerRow>(1)) {
            objectsData.layerRow = std::move(*layerRow);
        }
        objectsData.layerWeapons = this->storage.get_all<LayerWeaponRow>(order_by(&LayerWeaponRow::id));
        objectsData.layerNotes = this->storage.get_all<LayerNoteRow>(order_by(&LayerNoteRow::id));
        return objectsData;
    }

    std::optional<ModelRow> StoreReader::modelHeader() {
        for (auto& [name, state, message, revision]:
             this->storage.select(columns(&ModelRow::name, &ModelRow::state, &ModelRow::message, &ModelRow::revision),
                                  where(c(&ModelRow::id) == 1),
                                  limit(1))) {
            ModelRow modelRow;
            modelRow.name = std::move(name);
            modelRow.state = std::move(state);
            modelRow.message = std::move(message);
            modelRow.revision = revision;
            return modelRow;
        }
        return std::nullopt;
    }

    PreviewModel StoreReader::previewModel(bool withGeometry, const PreviewModel& previous) {
        PreviewModel previewModel;
        if (auto modelRow = this->storage.get_pointer<ModelRow>(1)) {
            previewModel.modelRow = std::move(*modelRow);
        }
        if (!withGeometry) {
            previewModel.parts = previous.parts;
            previewModel.textures = previous.textures;
            previewModel.geometryKey = previous.geometryKey;
            return previewModel;
        }
        previewModel.parts = this->storage.get_all<ModelPartRow>(order_by(&ModelPartRow::id));
        for (auto& modelTextureRow: this->storage.iterate<ModelTextureRow>()) {
            auto name = modelTextureRow.name;
            previewModel.textures.insert_or_assign(std::move(name), std::move(modelTextureRow));
        }
        previewModel.geometryKey = previewModel.modelRow.name + "#" + std::to_string(previewModel.modelRow.revision);
        return previewModel;
    }

    std::vector<std::string> StoreReader::animationNames() {
        std::vector<std::string> names;
        for (auto& [name]:
             this->storage.select(columns(&ModelAnimationRow::name), order_by(&ModelAnimationRow::name))) {
            names.push_back(std::move(name));
        }
        return names;
    }

    std::vector<TerrainTextureRow> StoreReader::terrainTextures() {
        return this->storage.get_all<TerrainTextureRow>(order_by(&TerrainTextureRow::id));
    }

    std::vector<EditorTermRow> StoreReader::editorTerms() {
        return this->storage.get_all<EditorTermRow>(order_by(&EditorTermRow::id));
    }

    std::optional<MapHeader> StoreReader::mapHeader() {
        for (auto& [path,
                    name,
                    state,
                    message,
                    progress,
                    revision,
                    modelRevision,
                    modelsLoaded,
                    modelCount,
                    objectRevision,
                    undoCount,
                    redoCount,
                    edited,
                    lastObject,
                    editMessage,
                    savedPath,
                    saveConflict,
                    polygonRevision,
                    terrainRevision,
                    atlasRevision,
                    triggerRevision,
                    triggerErrors,
                    propertiesRevision,
                    saveName]: this->storage.select(columns(&MapRow::path,
                                                            &MapRow::name,
                                                            &MapRow::state,
                                                            &MapRow::message,
                                                            &MapRow::progress,
                                                            &MapRow::revision,
                                                            &MapRow::modelRevision,
                                                            &MapRow::modelsLoaded,
                                                            &MapRow::modelCount,
                                                            &MapRow::objectRevision,
                                                            &MapRow::undoCount,
                                                            &MapRow::redoCount,
                                                            &MapRow::edited,
                                                            &MapRow::lastObject,
                                                            &MapRow::editMessage,
                                                            &MapRow::savedPath,
                                                            &MapRow::saveConflict,
                                                            &MapRow::polygonRevision,
                                                            &MapRow::terrainRevision,
                                                            &MapRow::atlasRevision,
                                                            &MapRow::triggerRevision,
                                                            &MapRow::triggerErrors,
                                                            &MapRow::propertiesRevision,
                                                            &MapRow::saveName),
                                                    where(c(&MapRow::id) == 1),
                                                    limit(1))) {
            MapHeader mapHeader;
            mapHeader.path = std::move(path);
            mapHeader.name = std::move(name);
            mapHeader.state = std::move(state);
            mapHeader.message = std::move(message);
            mapHeader.progress = progress;
            mapHeader.revision = revision;
            mapHeader.modelRevision = modelRevision;
            mapHeader.modelsLoaded = modelsLoaded;
            mapHeader.modelCount = modelCount;
            mapHeader.mapEditState = MapEditState{objectRevision,
                                                  undoCount,
                                                  redoCount,
                                                  edited,
                                                  lastObject,
                                                  std::move(editMessage),
                                                  std::move(savedPath),
                                                  std::move(saveConflict),
                                                  polygonRevision,
                                                  terrainRevision,
                                                  atlasRevision,
                                                  triggerRevision,
                                                  triggerErrors,
                                                  propertiesRevision,
                                                  std::move(saveName)};
            return mapHeader;
        }
        return std::nullopt;
    }

    MapScene StoreReader::mapScene() {
        MapScene mapScene;
        if (auto mapRow = this->storage.get_pointer<MapRow>(1)) {
            mapScene.key = mapRow->path + "#" + std::to_string(mapRow->revision);
            mapScene.name = std::move(mapRow->name);
            mapScene.width = mapRow->width;
            mapScene.height = mapRow->height;
            mapScene.border = mapRow->border;
            mapScene.playable = {float(mapRow->playableX0),
                                 float(mapRow->playableY0),
                                 float(mapRow->playableX1),
                                 float(mapRow->playableY1)};
            mapScene.lighting.resize(mapRow->lighting.size() / sizeof(float));
            if (!mapScene.lighting.empty()) {
                std::memcpy(mapScene.lighting.data(),
                            mapRow->lighting.data(),
                            mapScene.lighting.size() * sizeof(float));
            }
            mapScene.heights = std::move(mapRow->heights);
            mapScene.waterColor = {float(mapRow->waterR),
                                   float(mapRow->waterG),
                                   float(mapRow->waterB),
                                   float(mapRow->waterA)};
            mapScene.waterRepeat = float(mapRow->waterRepeat);
            mapScene.terrainRevision = mapRow->terrainRevision;
            mapScene.atlasRevision = mapRow->atlasRevision;
            mapScene.objectsRevision = mapRow->objectRevision;
            mapScene.polygonRevision = mapRow->polygonRevision;
        }
        for (auto& mapTextureRow: this->storage.iterate<MapTextureRow>()) {
            if (mapTextureRow.name == "terrain") {
                mapScene.atlas = std::move(mapTextureRow);
            } else if (mapTextureRow.name == "water") {
                mapScene.waterTexture = std::move(mapTextureRow);
            }
        }
        mapScene.terrain = this->storage.get_all<MapTerrainRow>(order_by(&MapTerrainRow::id));
        mapScene.water = this->mapWater();
        mapScene.objects = this->mapObjects();
        mapScene.links = this->mapLinks();
        mapScene.polygonTriggers = this->mapPolygonTriggers();
        return mapScene;
    }

    std::vector<std::string> StoreReader::mapWarnings() {
        std::vector<std::string> warnings;
        for (auto& mapWarningRow: this->storage.iterate<MapWarningRow>(order_by(&MapWarningRow::id))) {
            warnings.push_back(std::move(mapWarningRow.text));
        }
        return warnings;
    }

    std::vector<MapPlayerRow> StoreReader::mapPlayers() {
        return this->storage.get_all<MapPlayerRow>(
            multi_order_by(order_by(&MapPlayerRow::neutral).desc(), order_by(&MapPlayerRow::id)));
    }

    std::vector<MapObjectRow> StoreReader::mapObjects() {
        return this->storage.get_all<MapObjectRow>(order_by(&MapObjectRow::id));
    }

    std::vector<MapLinkRow> StoreReader::mapLinks() {
        return this->storage.get_all<MapLinkRow>(order_by(&MapLinkRow::id));
    }

    std::vector<MapPolygonTrigger> StoreReader::mapPolygonTriggers() {
        std::vector<MapPolygonTrigger> polygonTriggers;
        for (auto& mapPolygonRow: this->storage.iterate<MapPolygonRow>(order_by(&MapPolygonRow::position))) {
            polygonTriggers.push_back(MapPolygonTrigger{std::move(mapPolygonRow), {}});
        }
        for (auto& mapPolygonPointRow: this->storage.iterate<MapPolygonPointRow>(
                 multi_order_by(order_by(&MapPolygonPointRow::triggerId), order_by(&MapPolygonPointRow::position)))) {
            for (auto& polygonTrigger: polygonTriggers) {
                if (polygonTrigger.mapPolygonRow.triggerId == mapPolygonPointRow.triggerId) {
                    polygonTrigger.points.push_back(mapPolygonPointRow);
                    break;
                }
            }
        }
        return polygonTriggers;
    }

    std::vector<MapWaterRow> StoreReader::mapWater() {
        return this->storage.get_all<MapWaterRow>(order_by(&MapWaterRow::id));
    }

    std::vector<PolygonTriggerTermRow> StoreReader::polygonTriggerTerms() {
        return this->storage.get_all<PolygonTriggerTermRow>(order_by(&PolygonTriggerTermRow::id));
    }

    TerrainChange StoreReader::terrainChange(std::int64_t revision) {
        TerrainChange terrainChange;
        for (auto& [heights]: this->storage.select(columns(&MapRow::heights), where(c(&MapRow::id) == 1), limit(1))) {
            terrainChange.heights = std::move(heights);
        }
        terrainChange.chunks = this->storage.get_all<MapTerrainRow>(where(c(&MapTerrainRow::revision) > revision),
                                                                    order_by(&MapTerrainRow::id));
        return terrainChange;
    }

    std::optional<MapTextureRow> StoreReader::terrainAtlas() {
        auto rows = this->storage.get_all<MapTextureRow>(where(c(&MapTextureRow::name) == "terrain"), limit(1));
        if (rows.empty()) {
            return std::nullopt;
        }
        return std::move(rows.front());
    }

    std::vector<MapModelTextureRow> StoreReader::mapModelTextures(std::int64_t afterId) {
        return this->storage.get_all<MapModelTextureRow>(where(c(&MapModelTextureRow::id) > afterId),
                                                         order_by(&MapModelTextureRow::id));
    }

    std::vector<MapModel> StoreReader::mapModels(std::int64_t afterId) {
        std::vector<MapModel> models;
        for (auto& mapModelRow: this->storage.iterate<MapModelRow>(
                 where(c(&MapModelRow::id) > afterId && c(&MapModelRow::state) != "pending"),
                 order_by(&MapModelRow::id))) {
            models.push_back(MapModel{std::move(mapModelRow), {}});
        }
        if (models.empty()) {
            return models;
        }
        const std::int64_t first = models.front().mapModelRow.id;
        const std::int64_t last = models.back().mapModelRow.id;
        std::size_t at = 0;
        for (auto& mapModelPartRow: this->storage.iterate<MapModelPartRow>(
                 where(between(&MapModelPartRow::modelId, first, last)),
                 multi_order_by(order_by(&MapModelPartRow::modelId), order_by(&MapModelPartRow::id)))) {
            while (at < models.size() && models.at(at).mapModelRow.id < mapModelPartRow.modelId) {
                ++at;
            }
            if (at < models.size() && models.at(at).mapModelRow.id == mapModelPartRow.modelId) {
                models.at(at).parts.push_back(std::move(mapModelPartRow));
            }
        }
        return models;
    }

    std::optional<MapEditorRow> StoreReader::mapEditor() {
        if (auto mapEditorRow = this->storage.get_pointer<MapEditorRow>(1)) {
            return std::move(*mapEditorRow);
        }
        return std::nullopt;
    }

    std::vector<std::int64_t> StoreReader::mapSelection() {
        std::vector<std::int64_t> selection;
        for (auto& [objectId]:
             this->storage.select(columns(&MapSelectionRow::objectId), order_by(&MapSelectionRow::id))) {
            selection.push_back(objectId);
        }
        return selection;
    }

    std::vector<MapPolygonDraftRow> StoreReader::polygonDraft() {
        return this->storage.get_all<MapPolygonDraftRow>(order_by(&MapPolygonDraftRow::id));
    }

    std::optional<PlayRow> StoreReader::play() {
        if (auto playRow = this->storage.get_pointer<PlayRow>(1)) {
            return std::move(*playRow);
        }
        return std::nullopt;
    }

    std::optional<MapTextureUsageRow> StoreReader::textureUsage() {
        if (auto mapTextureUsageRow = this->storage.get_pointer<MapTextureUsageRow>(1)) {
            return std::move(*mapTextureUsageRow);
        }
        return std::nullopt;
    }

    std::vector<MapTextureRefusalRow> StoreReader::textureRefusals() {
        return this->storage.get_all<MapTextureRefusalRow>(order_by(&MapTextureRefusalRow::id));
    }

    MapScripts StoreReader::mapScripts() {
        MapScripts mapScripts;
        mapScripts.players = this->storage.get_all<MapScriptPlayerRow>(order_by(&MapScriptPlayerRow::id));
        mapScripts.nodes = this->storage.get_all<MapScriptRow>(multi_order_by(order_by(&MapScriptRow::playerId),
                                                                              order_by(&MapScriptRow::groupId),
                                                                              order_by(&MapScriptRow::position)));
        mapScripts.hints = this->storage.get_all<MapScriptHintRow>(
            where(c(&MapScriptHintRow::playerId) == 0 && c(&MapScriptHintRow::scriptId) == 0),
            order_by(&MapScriptHintRow::id));
        return mapScripts;
    }

    ScriptDetail StoreReader::scriptDetail(std::int64_t scriptId) {
        ScriptDetail scriptDetail;
        std::vector<std::int64_t> lineIds;
        for (auto& mapScriptLineRow: this->storage.iterate<MapScriptLineRow>(
                 where(c(&MapScriptLineRow::scriptId) == scriptId),
                 multi_order_by(order_by(&MapScriptLineRow::clause), order_by(&MapScriptLineRow::position)))) {
            lineIds.push_back(mapScriptLineRow.id);
            scriptDetail.lines.push_back(ScriptLine{std::move(mapScriptLineRow), {}});
        }
        // "if", then "then", then "else"; by clause and position within each.
        const auto sectionRank = [](const ScriptLine& scriptLine) {
            const auto& section = scriptLine.mapScriptLineRow.section;
            if (section == "if") {
                return 0;
            }
            return section == "then" ? 1 : 2;
        };
        std::stable_sort(scriptDetail.lines.begin(),
                         scriptDetail.lines.end(),
                         [&sectionRank](const ScriptLine& left, const ScriptLine& right) {
                             return sectionRank(left) < sectionRank(right);
                         });
        if (!lineIds.empty()) {
            for (auto& mapScriptPartRow: this->storage.iterate<MapScriptPartRow>(
                     where(in(&MapScriptPartRow::lineId, lineIds)),
                     multi_order_by(order_by(&MapScriptPartRow::lineId), order_by(&MapScriptPartRow::position)))) {
                for (auto& scriptLine: scriptDetail.lines) {
                    if (scriptLine.mapScriptLineRow.id == mapScriptPartRow.lineId) {
                        scriptLine.parts.push_back(std::move(mapScriptPartRow));
                        break;
                    }
                }
            }
        }
        scriptDetail.hints = this->storage.get_all<MapScriptHintRow>(where(c(&MapScriptHintRow::scriptId) == scriptId),
                                                                     order_by(&MapScriptHintRow::id));
        return scriptDetail;
    }

    MapPropertiesData StoreReader::mapProperties() {
        MapPropertiesData mapPropertiesData;
        if (auto mapPropertiesRow = this->storage.get_pointer<MapPropertiesRow>(1)) {
            mapPropertiesData.mapPropertiesRow = std::move(*mapPropertiesRow);
        }
        mapPropertiesData.worldInfo = this->storage.get_all<MapWorldInfoRow>(order_by(&MapWorldInfoRow::position));
        mapPropertiesData.strings = this->storage.get_all<MapStringEntryRow>(order_by(&MapStringEntryRow::position));
        mapPropertiesData.slotRules = this->mapSlotRules();
        return mapPropertiesData;
    }

    MapSlotRulesData StoreReader::mapSlotRules() {
        MapSlotRulesData mapSlotRulesData;
        mapSlotRulesData.mapSlots =
            this->storage.get_all<end_map::MapSlotRow>(order_by(&end_map::MapSlotRow::position));
        if (auto mapRuleRow = this->storage.get_pointer<end_map::MapRuleRow>(std::string("victory"))) {
            mapSlotRulesData.victory = std::move(mapRuleRow->value);
        }
        if (auto mapRuleRow = this->storage.get_pointer<end_map::MapRuleRow>(std::string("general_powers"))) {
            mapSlotRulesData.generalPowers = std::move(mapRuleRow->value);
        }
        if (auto mapRuleRow = this->storage.get_pointer<end_map::MapRuleRow>(std::string("radar"))) {
            mapSlotRulesData.radar = std::move(mapRuleRow->value);
        }
        if (auto mapSlotRulesCheckRow = this->storage.get_pointer<MapSlotRulesCheckRow>(1)) {
            mapSlotRulesData.problem = std::move(mapSlotRulesCheckRow->problem);
        }
        return mapSlotRulesData;
    }

    std::int64_t StoreReader::triggerApplySerial() {
        for (auto& [serial]: this->storage.select(columns(&MapTriggerApplyRow::serial),
                                                  where(c(&MapTriggerApplyRow::id) == 1),
                                                  limit(1))) {
            return serial;
        }
        return 0;
    }

    MapTriggers StoreReader::mapTriggers() {
        MapTriggers mapTriggers;
        for (auto& [revision, errors]: this->storage.select(columns(&MapRow::triggerRevision, &MapRow::triggerErrors),
                                                            where(c(&MapRow::id) == 1),
                                                            limit(1))) {
            mapTriggers.revision = revision;
            mapTriggers.errorTotal = errors;
        }
        mapTriggers.categories =
            this->storage.get_all<MapTriggerCategoryRow>(order_by(&MapTriggerCategoryRow::position));
        mapTriggers.triggers = this->storage.get_all<MapTriggerRow>(order_by(&MapTriggerRow::position));
        for (auto& mapTriggerLineRow: this->storage.iterate<MapTriggerLineRow>(
                 multi_order_by(order_by(&MapTriggerLineRow::triggerId), order_by(&MapTriggerLineRow::position)))) {
            mapTriggers.lines.push_back(MapTriggerLine{std::move(mapTriggerLineRow), {}});
        }
        // The parts by their line: the lines' ids are not in order of the lines, so they are looked up.
        std::map<std::int64_t, std::size_t> lineIndex;
        for (std::size_t index = 0; index < mapTriggers.lines.size(); ++index) {
            lineIndex.emplace(mapTriggers.lines.at(index).mapTriggerLineRow.id, index);
        }
        for (auto& mapTriggerPartRow: this->storage.iterate<MapTriggerPartRow>(
                 multi_order_by(order_by(&MapTriggerPartRow::lineId), order_by(&MapTriggerPartRow::position)))) {
            const auto found = lineIndex.find(mapTriggerPartRow.lineId);
            if (found != lineIndex.end()) {
                mapTriggers.lines.at(found->second).parts.push_back(std::move(mapTriggerPartRow));
            }
        }
        mapTriggers.errors = this->storage.get_all<MapTriggerErrorRow>(order_by(&MapTriggerErrorRow::id));
        mapTriggers.runErrors = this->storage.get_all<MapTriggerRunErrorRow>(order_by(&MapTriggerRunErrorRow::id));
        mapTriggers.variables =
            this->storage.get_all<MapTriggerVariableRow>(order_by(&MapTriggerVariableRow::position));
        mapTriggers.predefined =
            this->storage.get_all<MapPredefinedVariableRow>(order_by(&MapPredefinedVariableRow::id));
        mapTriggers.presets = this->storage.get_all<MapTriggerPresetRow>(order_by(&MapTriggerPresetRow::id));
        mapTriggers.functions = this->storage.get_all<TriggerFunctionRow>(order_by(&TriggerFunctionRow::id));
        if (auto mapTriggerApplyRow = this->storage.get_pointer<MapTriggerApplyRow>(1)) {
            mapTriggers.apply = std::move(*mapTriggerApplyRow);
        }
        return mapTriggers;
    }

    std::vector<MapPropertyRow> StoreReader::mapObjectProperties(std::int64_t objectId) {
        return this->storage.get_all<MapPropertyRow>(where(c(&MapPropertyRow::objectId) == objectId),
                                                     order_by(&MapPropertyRow::id));
    }
}
