#pragma once

#include <string_view>

namespace etg {

    // The names of the map the triggers are for: its areas, object types, string labels, the names of its
    // placed objects (WorldBuilder's object name, the map object's objectName) and of its waypoints, and the sides of
    // the game's player templates (PlayerTemplate.ini's Side: "America", "ChinaTankGeneral"). This
    // default knows nothing and accepts every name (a trigger set checked on its own); a map
    // overrides it.
    class MapNames {
      public:
        virtual ~MapNames() = default;

        virtual bool hasArea(std::string_view name) const;

        virtual bool hasObjectType(std::string_view name) const;

        virtual bool hasLabel(std::string_view label) const;

        virtual bool hasObjectName(std::string_view name) const;

        virtual bool hasWaypointName(std::string_view name) const;

        virtual bool hasSide(std::string_view name) const;
    };
}
