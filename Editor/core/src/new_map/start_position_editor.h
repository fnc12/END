#pragma once

#include "map_document.h"
#include "new_map/commands/start_position_edit.h"
#include "new_map/start_position_outcome.h"
#include "new_map/start_position_ring.h"

#include <array>

namespace end_editor {

    // The map's start positions: the waypoints Player_1_Start .. Player_<n>_Start, which the game counts
    // from 1 up to the first number missing (MapCache: a map of two or more is in the skirmish and
    // multiplayer lists, its start buildings go there, GameLogic::startNewGame). map.start places start n
    // (the next number) or moves it; map.starts sets how many there are, placing the missing ones on the
    // ring and removing those past the count. Inside the playable area only. One undo step each.
    class StartPositionEditor {
      public:
        StartPositionOutcome run(const StartPositionEdit& startPositionEdit, MapDocument& mapDocument) const;

        // The playable area in world units (x0, y0, x1, y1): boundary 0, the one the game plays in.
        std::array<float, 4> playable(const MapDocument& mapDocument) const;

      private:
        StartPositionOutcome apply(const SetStartPosition& setStartPosition, MapDocument& mapDocument) const;

        StartPositionOutcome apply(const SetStartPositionCount& setStartPositionCount, MapDocument& mapDocument) const;

        StartPositionRing startPositionRing;
    };
}
