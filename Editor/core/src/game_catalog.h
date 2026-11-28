#pragma once

#include "game_files.h"
#include "ini_text.h"
#include "string_table.h"

#include <array>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor {

    // A command set has 18 slots; the control bar shows the first 14 (ControlBar.h
    // MAX_COMMANDS_PER_SET: the last four are for scripts only).
    inline constexpr std::size_t commandSetSlots = 18;
    inline constexpr std::size_t shownCommandSlots = 14;

    // Where a definition is written: a game INI file (normalized path) and its line.
    struct Source {
        std::string file;
        int line = 0;
    };

    // A CommandButton (CommandButton.ini), the fields the editor shows and follows.
    struct ButtonInfo {
        std::string name;
        std::string command;  // UNIT_BUILD, FIRE_WEAPON, SPECIAL_POWER, ...
        std::string object;  // what UNIT_BUILD / DOZER_CONSTRUCT builds
        std::string weaponSlot;  // FIRE_WEAPON: PRIMARY, SECONDARY, TERTIARY
        std::string specialPower;
        std::string upgrade;
        std::string textLabel;
        std::string buttonImage;
        std::string descriptLabel;
        Source source;
    };

    struct CommandSetInfo {
        std::string name;
        std::array<std::string, commandSetSlots> slots;  // button names, "" empty
        Source source;
    };

    struct WeaponInfo {
        std::string name;
        std::optional<float> primaryDamage;
        std::optional<float> secondaryDamage;
        Source source;
    };

    // Reads one line of a block into a definition (its opening line and End are skipped).
    void readButtonLine(ButtonInfo& button, const ini::LineView& line);
    void readCommandSetLine(CommandSetInfo& set, const ini::LineView& line);
    void readWeaponLine(WeaponInfo& weapon, const ini::LineView& line);

    // What the game data defines besides objects, for map objects: command buttons and sets,
    // weapons, the names of armors, special powers and upgrades, and the string table.
    struct GameCatalog {
        std::map<std::string, ButtonInfo, std::less<>> buttons;
        std::map<std::string, CommandSetInfo, std::less<>> commandSets;
        std::map<std::string, WeaponInfo, std::less<>> weapons;
        std::vector<std::string> armors;
        std::vector<std::string> specialPowers;
        std::vector<std::string> upgrades;
        StringTable strings;

        // Reads them from the mounted game files (the copy of each file the game reads).
        void read(const GameFiles& files, std::vector<std::string>& warnings);
        void clear();
    };

    // The lines of the top-level block that opens at `line` (1-based) of a game INI file, as
    // written (for copying a definition into a map's map.ini); empty when there is none.
    std::vector<std::string> readBlockLines(const GameFiles& files, const Source& source);
}
