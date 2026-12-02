#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_trigger_parts: The parts of a line's phrase, in order: plain text (`path` "") or a piece of an argument, the
    // argument at `path` (an argument path; a nested call's own words belong to it, its arguments
    // have their own). `value_type` is what the argument must be (its parameter's type), `slot`
    // "argument" or "variable" (a set line's variable), `text_form` the argument's text, `depth`
    // how deep it is nested (1 a line's own argument), `help` the "?" of its type when the type is an
    // engine term (kind_of, object_status, death_type: etg::valueTypeHelp), "" otherwise.
    struct MapTriggerPartRow {
        std::int64_t id = 0;
        std::int64_t lineId = 0;
        int position = 0;
        std::string text;
        std::string path;
        std::string valueType;
        std::string slot;
        std::string textForm;
        int depth = 0;
        std::string help;
    };
}
