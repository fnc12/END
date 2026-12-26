#pragma once

#include "agent/model/layer.h"
#include "agent/model/map_properties.h"
#include "agent/model/map_slot_rules.h"
#include "agent/model/map_string.h"
#include "agent/model/map_object.h"
#include "agent/model/map_object_detail.h"
#include "agent/model/player.h"
#include "agent/model/polygon_trigger.h"

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace end_editor::agent {

    // Reads the open map: its placed objects, the selection, its players and its own objects (the
    // layer), its polygon triggers, its properties and strings.
    class MapReader {
      public:
        virtual ~MapReader() = default;

        // In id order; those of one template when `templateName` is not "".
        virtual std::vector<MapObject> mapObjects(std::string_view templateName) const = 0;

        // None when the map has no object with that id.
        virtual std::optional<MapObjectDetail> mapObjectDetail(std::int64_t id) const = 0;

        // The selected objects' ids, in the order they were selected.
        virtual std::vector<std::int64_t> selection() const = 0;

        virtual std::vector<Player> players() const = 0;

        virtual Layer layer() const = 0;

        // The polygon triggers in file order, with their points; those whose name has `search` (no
        // case) when it is not "".
        virtual std::vector<PolygonTrigger> polygonTriggers(std::string_view search) const = 0;

        // None when the map has no polygon trigger with that id.
        virtual std::optional<PolygonTrigger> polygonTrigger(std::int64_t id) const = 0;

        // The open map's WorldInfo and its name in the map list; none without a map.
        virtual std::optional<MapProperties> mapProperties() const = 0;

        // The open map's slot rules and map rules, and what is wrong with them; none without a map.
        virtual std::optional<MapSlotRules> mapSlotRules() const = 0;

        // The open map's map.str entries, in file order.
        virtual std::vector<MapString> mapStrings() const = 0;
    };
}
