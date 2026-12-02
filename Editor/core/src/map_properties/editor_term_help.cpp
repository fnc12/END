#include "map_properties/editor_term_help.h"

namespace end_editor {

    std::vector<EditorTermRow> EditorTermHelp::terms() const {
        return {
            EditorTermRow{
                0,
                "map",
                "map_str",
                "Map strings (map.str)",
                "The map's own string file: for each entry a label, the text in quotes and END (GameText.cpp, "
                "parseMapStringFile). An END map holds it inside; an EA map has it as map.str next to the map file. "
                "The game reads it when it loads the map and looks a label up there only when its own string table "
                "(generals.csf) does not have it, so a map's label must be new: MAP:<something>. Labels are compared "
                "without case. What uses them: the map's name (WorldInfo's mapName), an object's DisplayName = "
                "MAP:<object> in "
                "map.ini, and the triggers' label(\"MAP:...\") (message.all, oil.show_income). A text with letters "
                "beyond ASCII makes the file UTF-8: the editor writes the byte order mark, which tells the game so."},
        };
    }
}
