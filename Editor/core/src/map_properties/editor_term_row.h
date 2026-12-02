#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // editor_terms: the "?" help of an engine term the UI shows (AGENTS.md, "The editor follows the
    // engine"). subject: "map" (the map's properties and strings) or "triggers"; term: its key
    // ("world_info", "map_name", "map_str", "list_name", "run_order"); title: what the UI calls it;
    // help: what it is in the engine, in plain words, and where it comes from.
    struct EditorTermRow {
        std::int64_t id = 0;
        std::string subject;
        std::string term;
        std::string title;
        std::string help;
    };
}
