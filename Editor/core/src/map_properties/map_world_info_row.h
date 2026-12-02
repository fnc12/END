#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_world_info: a value of the open map's WorldInfo (its world dictionary), in file order. type:
    // "bool", "int", "real", "string" (ASCII) or "unicode"; value: its text form.
    struct MapWorldInfoRow {
        std::int64_t id = 0;
        int position = 0;
        std::string key;
        std::string type;
        std::string value;
    };
}
