#include "agent/readers/store_map_reader.h"

#include <string>

namespace end_editor::agent {

    namespace {
        MapObject mapObjectOf(const MapObjectRow& mapObjectRow) {
            return MapObject{mapObjectRow.id,
                             mapObjectRow.templateName,
                             mapObjectRow.kind,
                             mapObjectRow.x,
                             mapObjectRow.y,
                             mapObjectRow.z,
                             mapObjectRow.height,
                             mapObjectRow.angle,
                             mapObjectRow.owner,
                             mapObjectRow.flags,
                             mapObjectRow.start,
                             mapObjectRow.side,
                             mapObjectRow.hidden};
        }
    }

    StoreMapReader::StoreMapReader(Storage& storage) : storage(storage) {}

    std::vector<MapObject> StoreMapReader::mapObjects(std::string_view templateName) const {
        using namespace sqlite_orm;
        std::vector<MapObject> mapObjects;
        if (templateName.empty()) {
            for (const auto& mapObjectRow: this->storage.iterate<MapObjectRow>(order_by(&MapObjectRow::id))) {
                mapObjects.push_back(mapObjectOf(mapObjectRow));
            }
        } else {
            for (const auto& mapObjectRow:
                 this->storage.iterate<MapObjectRow>(where(c(&MapObjectRow::templateName) == std::string(templateName)),
                                                     order_by(&MapObjectRow::id))) {
                mapObjects.push_back(mapObjectOf(mapObjectRow));
            }
        }
        return mapObjects;
    }

    std::optional<MapObjectDetail> StoreMapReader::mapObjectDetail(std::int64_t id) const {
        using namespace sqlite_orm;
        const auto mapObjectRow = this->storage.get_pointer<MapObjectRow>(id);
        if (!mapObjectRow) {
            return std::nullopt;
        }
        MapObjectDetail mapObjectDetail;
        mapObjectDetail.mapObject = mapObjectOf(*mapObjectRow);
        for (auto& mapPropertyRow: this->storage.iterate<MapPropertyRow>(where(c(&MapPropertyRow::objectId) == id),
                                                                         order_by(&MapPropertyRow::id))) {
            mapObjectDetail.mapObjectProperties.push_back(MapObjectProperty{std::move(mapPropertyRow.key),
                                                                            std::move(mapPropertyRow.type),
                                                                            std::move(mapPropertyRow.value)});
        }
        return mapObjectDetail;
    }

    std::vector<std::int64_t> StoreMapReader::selection() const {
        using namespace sqlite_orm;
        return this->storage.select(&MapSelectionRow::objectId, order_by(&MapSelectionRow::id));
    }

    std::vector<Player> StoreMapReader::players() const {
        using namespace sqlite_orm;
        std::vector<Player> players;
        for (auto& mapPlayerRow: this->storage.iterate<MapPlayerRow>(order_by(&MapPlayerRow::id))) {
            players.push_back(Player{std::move(mapPlayerRow.name),
                                     std::move(mapPlayerRow.displayName),
                                     std::move(mapPlayerRow.team),
                                     mapPlayerRow.neutral,
                                     mapPlayerRow.start});
        }
        return players;
    }

    Layer StoreMapReader::layer() const {
        using namespace sqlite_orm;
        Layer layer;
        for (auto& layerRow: this->storage.iterate<LayerRow>(where(c(&LayerRow::id) == 1))) {
            layer.layerSummary = LayerSummary{layerRow.objectCount,
                                              layerRow.errorCount,
                                              layerRow.warningCount,
                                              layerRow.edited,
                                              std::move(layerRow.message),
                                              std::move(layerRow.iniText),
                                              std::move(layerRow.stringsText)};
        }
        for (auto& objectRow:
             this->storage.iterate<ObjectRow>(where(c(&ObjectRow::layer) != ""), order_by(&ObjectRow::name))) {
            LayerObject layerObject;
            layerObject.name = std::move(objectRow.name);
            layerObject.layer = std::move(objectRow.layer);
            layerObject.parent = std::move(objectRow.parent);
            layerObject.displayText = std::move(objectRow.displayText);
            layerObject.model = std::move(objectRow.model);
            layerObject.commandSet = std::move(objectRow.commandSet);
            layerObject.buildCost = objectRow.buildCost;
            layerObject.buildTime = objectRow.buildTime;
            layerObject.scale = objectRow.scale;
            layerObject.tint = {objectRow.tintR, objectRow.tintG, objectRow.tintB};
            layerObject.maxHealth = objectRow.maxHealth;
            layerObject.armor = std::move(objectRow.armor);
            layerObject.mapChanged = std::move(objectRow.mapChanged);
            layerObject.changedSlots = std::move(objectRow.changedSlots);
            for (auto& layerWeaponRow:
                 this->storage.iterate<LayerWeaponRow>(where(c(&LayerWeaponRow::object) == layerObject.name),
                                                       order_by(&LayerWeaponRow::id))) {
                LayerWeapon layerWeapon;
                layerWeapon.slot = std::move(layerWeaponRow.slot);
                layerWeapon.weapon = std::move(layerWeaponRow.weapon);
                layerWeapon.mapWeapon = layerWeaponRow.mapWeapon;
                if (layerWeaponRow.hasDamage) {
                    layerWeapon.damage = layerWeaponRow.damage;
                }
                layerObject.layerWeapons.push_back(std::move(layerWeapon));
            }
            for (const auto& [slot, button]:
                 this->storage.iterate(select(columns(&CommandSetSlotRow::slot, &CommandSetSlotRow::button),
                                              where(c(&CommandSetSlotRow::setName) == layerObject.commandSet),
                                              order_by(&CommandSetSlotRow::slot)))) {
                layerObject.commandSetButtons.push_back(CommandSetButton{slot, button});
            }
            layer.layerObjects.push_back(std::move(layerObject));
        }
        for (auto& layerNoteRow: this->storage.iterate<LayerNoteRow>(order_by(&LayerNoteRow::id))) {
            layer.layerNotes.push_back(
                LayerNote{std::move(layerNoteRow.object), std::move(layerNoteRow.level), std::move(layerNoteRow.text)});
        }
        return layer;
    }

    PolygonTrigger StoreMapReader::polygonTriggerOf(MapPolygonRow mapPolygonRow) const {
        using namespace sqlite_orm;
        PolygonTrigger polygonTrigger{mapPolygonRow.triggerId,
                                      std::move(mapPolygonRow.name),
                                      std::move(mapPolygonRow.kind),
                                      mapPolygonRow.water,
                                      mapPolygonRow.river,
                                      mapPolygonRow.riverStart,
                                      std::move(mapPolygonRow.layer),
                                      mapPolygonRow.added,
                                      mapPolygonRow.changed,
                                      {}};
        polygonTrigger.points.reserve(std::size_t(mapPolygonRow.pointCount));
        for (const auto& [x, y, z]:
             this->storage.select(columns(&MapPolygonPointRow::x, &MapPolygonPointRow::y, &MapPolygonPointRow::z),
                                  where(c(&MapPolygonPointRow::triggerId) == mapPolygonRow.triggerId),
                                  order_by(&MapPolygonPointRow::position))) {
            polygonTrigger.points.push_back({x, y, z});
        }
        return polygonTrigger;
    }

    std::vector<PolygonTrigger> StoreMapReader::polygonTriggers(std::string_view search) const {
        using namespace sqlite_orm;
        std::vector<PolygonTrigger> polygonTriggers;
        const auto lowered = [](std::string_view text) {
            std::string result(text);
            for (auto& character: result) {
                if (character >= 'A' && character <= 'Z') {
                    character = char(character - 'A' + 'a');
                }
            }
            return result;
        };
        const auto wanted = lowered(search);
        for (auto& mapPolygonRow: this->storage.iterate<MapPolygonRow>(order_by(&MapPolygonRow::position))) {
            if (!wanted.empty() && lowered(mapPolygonRow.name).find(wanted) == std::string::npos) {
                continue;
            }
            polygonTriggers.push_back(this->polygonTriggerOf(std::move(mapPolygonRow)));
        }
        return polygonTriggers;
    }

    std::optional<PolygonTrigger> StoreMapReader::polygonTrigger(std::int64_t id) const {
        using namespace sqlite_orm;
        auto mapPolygonRows = this->storage.get_all<MapPolygonRow>(where(c(&MapPolygonRow::triggerId) == id), limit(1));
        if (mapPolygonRows.empty()) {
            return std::nullopt;
        }
        return this->polygonTriggerOf(std::move(mapPolygonRows.front()));
    }

    std::optional<MapProperties> StoreMapReader::mapProperties() const {
        using namespace sqlite_orm;
        auto propertiesRows = this->storage.get_all<MapPropertiesRow>(where(c(&MapPropertiesRow::id) == 1), limit(1));
        if (propertiesRows.empty()) {
            return std::nullopt;
        }
        auto& propertiesRow = propertiesRows.front();
        MapProperties mapProperties{std::move(propertiesRow.mapName),
                                    std::move(propertiesRow.listName),
                                    std::move(propertiesRow.listNameSource),
                                    propertiesRow.startPositions,
                                    propertiesRow.purple,
                                    {}};
        for (auto& worldInfoRow: this->storage.iterate<MapWorldInfoRow>(order_by(&MapWorldInfoRow::position))) {
            mapProperties.worldInfo.push_back(WorldInfoValue{std::move(worldInfoRow.key),
                                                             std::move(worldInfoRow.type),
                                                             std::move(worldInfoRow.value)});
        }
        return mapProperties;
    }

    std::optional<MapSlotRules> StoreMapReader::mapSlotRules() const {
        using namespace sqlite_orm;
        // The check's row is there while a map is open.
        auto checkRows =
            this->storage.get_all<MapSlotRulesCheckRow>(where(c(&MapSlotRulesCheckRow::id) == 1), limit(1));
        if (checkRows.empty()) {
            return std::nullopt;
        }
        MapSlotRules mapSlotRules;
        mapSlotRules.problem = std::move(checkRows.front().problem);
        for (auto& mapSlotRow: this->storage.iterate<end_map::MapSlotRow>(order_by(&end_map::MapSlotRow::position))) {
            mapSlotRules.slots.push_back(MapSlot{mapSlotRow.position,
                                                 std::move(mapSlotRow.controller),
                                                 mapSlotRow.controllerLocked,
                                                 std::move(mapSlotRow.factions),
                                                 mapSlotRow.factionHidden,
                                                 std::move(mapSlotRow.difficulty),
                                                 mapSlotRow.difficultyLocked,
                                                 std::move(mapSlotRow.startPositions),
                                                 std::move(mapSlotRow.teams),
                                                 std::move(mapSlotRow.startingObjects),
                                                 std::move(mapSlotRow.startingMoney)});
        }
        for (auto& mapRuleRow: this->storage.iterate<end_map::MapRuleRow>(order_by(&end_map::MapRuleRow::key))) {
            mapSlotRules.rules.push_back(MapRule{std::move(mapRuleRow.key), std::move(mapRuleRow.value)});
        }
        return mapSlotRules;
    }

    std::vector<MapString> StoreMapReader::mapStrings() const {
        using namespace sqlite_orm;
        std::vector<MapString> mapStrings;
        for (auto& stringRow: this->storage.iterate<MapStringEntryRow>(order_by(&MapStringEntryRow::position))) {
            mapStrings.push_back(MapString{std::move(stringRow.label),
                                           std::move(stringRow.text),
                                           stringRow.gameLabel,
                                           std::move(stringRow.usedBy)});
        }
        return mapStrings;
    }
}
