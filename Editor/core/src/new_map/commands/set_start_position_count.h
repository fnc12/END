#pragma once

namespace end_editor {

    // "map.starts\t<count>": how many start positions the map has (0..8). Missing ones are placed on the
    // ring a new map uses; the ones past the count (the highest numbers) are removed.
    struct SetStartPositionCount {
        int count = 2;

        bool operator==(const SetStartPositionCount&) const = default;
    };
}
