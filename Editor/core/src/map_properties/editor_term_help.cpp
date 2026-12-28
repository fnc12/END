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
            EditorTermRow{
                0,
                "map",
                "slot_rules",
                "Slot rules",
                "What the skirmish and network lobbies let players choose on this map, slot by slot; an END map "
                "keeps them in its map_slots table. A map without them gets the lobby's usual slots. Each row is one "
                "slot of the lobby, slot 0 first (the host's, so a human must be able to take it): who controls it "
                "(any: open, closed, a human or a skirmish computer; human; computer; map: a computer player without "
                "the skirmish AI, its units moved by the map's triggers), the factions it may pick (PlayerTemplate "
                "names separated by ';', empty: the lobby's list; hidden: the map gives the faction and the lobby "
                "does not show it), its difficulty, the start positions it may take (numbers separated by ';', empty: "
                "any, none: no start position, its camera starts at its first ally's), the teams it may join and "
                "whether it gets its faction's Command Center and units (starting objects), and the money it starts "
                "with (a number from 0; empty: the lobby's Starting Cash). Locked: the lobby shows "
                "the value and does not let it change. The game refuses to start a game that breaks them. Save "
                "refuses rules the game cannot play and says why."},
            EditorTermRow{
                0,
                "map",
                "victory",
                "Victory",
                "Who decides that a player has lost (map_rules' victory). By the engine, as always: a player with no "
                "buildings and no units left is defeated, and the game ends when one alliance is left. By the "
                "triggers: the engine never defeats a player for having nothing left, only the map's triggers do, "
                "and the game ends the same way when one alliance is left."},
            EditorTermRow{
                0,
                "map",
                "general_powers",
                "General's powers",
                "Whether the players have the general's powers (map_rules' general_powers). On, as always: a player "
                "starts at rank 1 with a general's point, is promoted for experience, gets more points and buys the "
                "general's powers with them (the computer players too). Off: no player has general's points or is "
                "promoted, so nobody, human or computer, buys a general's power, and the general's powers window "
                "offers nothing to buy. The map's own scripts and triggers may still give a power."},
            EditorTermRow{
                0,
                "map",
                "radar",
                "Radar",
                "Whether the players have the radar from the start (map_rules' radar). Normal, as always: a player "
                "has the radar while he has a building or a unit that gives it (a Command Center, a radar van). On: "
                "every player, human or computer, has the radar from the first second to the end of the game, "
                "without such a building, as in Dota (EA's scripts give it with RADAR_FORCE_ENABLE)."},
            EditorTermRow{
                0,
                "triggers",
                "run_order",
                "Run order",
                "The order in which the game runs the triggers: one list for the whole map, the order of the map "
                "file's trigger rows (END-TRIGGERS-DESIGN.md 9.6). Categories are only folders and do not change "
                "it. When an event happens, every trigger that is on and listens to it runs in this order, its "
                "conditions and then its actions, before the next trigger starts. In a frame the game runs the Map "
                "initialization triggers first (once, at the start), then the periodic ones that are due "
                "(time.every), each in run order; an engine event (object.did_die) runs its triggers at the moment "
                "the engine raises it, also in run order. So with Calm before Oil price, when both are due Calm "
                "lowers TensionPoints first and Oil price sees the lower value. A new trigger runs last; Earlier and "
                "Later (triggers.run_order) move it, also past triggers of other categories."},
        };
    }
}
