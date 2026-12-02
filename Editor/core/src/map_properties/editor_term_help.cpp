#include "map_properties/editor_term_help.h"

namespace end_editor {

    std::vector<EditorTermRow> EditorTermHelp::terms() const {
        return {
            EditorTermRow{
                0,
                "map",
                "world_info",
                "WorldInfo",
                "The map's world dictionary: keys with a value each, kept in the map file's WorldInfo chunk (the "
                "engine reads it into MapObject::getWorldDict()). WorldBuilder's Map Settings dialog edits it: "
                "mapName (the map's name in the map lists), compression, weather. The editor lists every key the map "
                "has and edits mapName here; any key can be set with map.world_info.set."},
            EditorTermRow{
                0,
                "map",
                "map_name",
                "Map name (mapName)",
                "WorldInfo's mapName. It is not the name itself but the label of a string, like "
                "\"MAP:HormuzPlaytest\": the game's map list (MapCache::addMap) looks the label up like every text "
                "of the game, first in its own string table (generals.csf), then in the map's strings (map.str), and "
                "shows that string. A label found nowhere shows as MISSING: '<label>'. Without a mapName the list "
                "shows the map's file name. Give a map a label of its own with the MAP: prefix and its text under "
                "Map strings (map.str)."},
            EditorTermRow{
                0,
                "map",
                "list_name",
                "Name in the map list",
                "What the game's map lists (Skirmish, Network, the map's preview) show for this map, worked out the "
                "way MapCache::addMap does: the string of mapName's label, else the file name (with its extension); "
                "on a map of two or more start positions (the waypoints Player_1_Start, Player_2_Start, ...) the "
                "number of them in brackets after it, \"Hormuz Playtest (2)\"."},
            EditorTermRow{
                0,
                "map",
                "map_str",
                "Map strings (map.str)",
                "The map's own string file: for each entry a label, the text in quotes and END (GameText.cpp, "
                "parseMapStringFile). An END map holds it inside; an EA map has it as map.str next to the map file. "
                "The game reads it when it loads the map and looks a label up there only when its own string table "
                "(generals.csf) does not have it, so a map's label must be new: MAP:<something>. Labels are compared "
                "without case. What uses them: WorldInfo's mapName, an object's DisplayName = MAP:<object> in "
                "map.ini, and the triggers' label(\"MAP:...\") (message.all, oil.show_income). A text with letters "
                "beyond ASCII makes the file UTF-8: the editor writes the byte order mark, which tells the game so."},
        };
    }
}
