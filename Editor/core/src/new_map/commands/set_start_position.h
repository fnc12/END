#pragma once

#include "polygons/commands/polygon_point.h"

namespace end_editor {

    // "map.start\t<n>\t<x>,<y>": start position n (the waypoint Player_<n>_Start, 1..8) placed or moved
    // there (world units). A new one must be the next number: the game counts them from 1 up to the
    // first one missing (WaypointMap::update, MapCache).
    struct SetStartPosition {
        int start = 1;
        PolygonPoint at;

        bool operator==(const SetStartPosition&) const = default;
    };
}
