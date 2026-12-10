#pragma once

#include "storage.h"

#include <vector>

namespace end_editor::client {

    // The sides the New Map dialog offers for a border (in cells): the core's size presets that fit inside the
    // largest side (the whole map with its border on both sides), and the largest playable side itself.
    class NewMapSizes {
      public:
        std::vector<int> sizes(const NewMapRow& newMapRow, int border) const;
    };
}
