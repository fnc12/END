#pragma once

#include <cstdint>

namespace etg {

    // What a text parameter names: its argument must be a text literal, and the name must exist.
    enum class NameKind : std::uint8_t {
        none,
        area,
        objectType,
        label,
        trigger,
        kindOf,  // the engine's KindOf names (kind_of_names.h)
        objectStatus,  // the engine's ObjectStatus names (object_status_names.h)
        deathType,  // the engine's DeathType names (death_type_names.h)
        radarEventType,  // the engine's RadarEventType names (radar_event_type_names.h)
        objectName,  // the names of the map's placed objects (MapNames::hasObjectName)
        waypointName,  // the names of the map's waypoints (MapNames::hasWaypointName)
        side,  // the sides of the game's player templates (MapNames::hasSide)
        difficulty,  // the engine's GameDifficulty names (difficulty_names.h)
    };
}
