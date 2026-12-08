#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_trigger_categories: A category of the open map's triggers, in order (the tree's folders). Never purple: the
    // game has no trigger categories to compare with (END-TRIGGERS-DESIGN.md 12.1).
    struct MapTriggerCategoryRow {
        std::int64_t id = 0;
        int position = 0;
        std::string name;
        int triggerCount = 0;
        bool purple = false;
    };
}
