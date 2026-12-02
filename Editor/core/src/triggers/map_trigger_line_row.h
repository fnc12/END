#pragma once

#include <cstdint>
#include <string>

namespace end_editor {

    // map_trigger_lines: A row of a trigger's right side, in display order: a section header ("events", "conditions",
    // "actions"), a line ("event", "condition", "action", "set", "if", "comment"), or an if's
    // "then" / "else" header. `path` is the line's (a header's: its list's first place); `drop_path`
    // where a line dropped on this row goes (after it; a header's: the start of its list);
    // `add_path` a header's end of its list (a new line), "" for lines. `enabled` false: a line
    // turned off (a comment that reads as a line of its section). `error`: the checker's first
    // message on the line. `run_error`: the message of the last test play's runtime error at this
    // line's path (map_trigger_run_errors), "" none. `help`: the "?" of the engine terms the line uses
    // ("<function id>: <help>" paragraphs, EngineTermHelp), "" none.
    struct MapTriggerLineRow {
        std::int64_t id = 0;
        std::int64_t triggerId = 0;
        int position = 0;
        std::string section;
        std::string kind;
        std::string path;
        std::string dropPath;
        std::string addPath;
        int depth = 0;
        bool enabled = true;
        std::string text;
        std::string phrase;
        std::string error;
        std::string runError;
        std::string help;
    };
}
