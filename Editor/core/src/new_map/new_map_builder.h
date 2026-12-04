#pragma once

#include "new_map/commands/new_map.h"
#include "new_map/new_map_game_data.h"
#include "new_map/new_map_writer.h"
#include "new_map/start_position_ring.h"

#include <string>

namespace end_editor {

    // A new map's .map bytes: NewMapWriter's chunks, then the start positions placed the way the waypoint
    // tool places a waypoint (MapDocument), named Player_1_Start .. Player_<n>_Start, on the ring
    // (StartPositionRing).
    class NewMapBuilder {
      public:
        // "" in `error` when built; else why not (the bytes are then empty).
        std::string build(const NewMap& newMap, const NewMapGameData& newMapGameData, std::string& error) const;

      private:
        NewMapWriter newMapWriter;
        StartPositionRing startPositionRing;
    };
}
