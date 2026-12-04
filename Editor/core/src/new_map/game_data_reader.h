#pragma once

#include "game_files.h"
#include "new_map/game_data_defaults.h"

#include <string_view>

namespace end_editor {

    // Reads what a new map takes from GameData.ini (GameDataDefaults) the way the engine does:
    // Data/INI/Default/GameData.ini, then Data/INI/GameData.ini over it (a later value wins), each the
    // first copy the game's folders have. Colors are R:G:B of 0..255 read as 0..1 (INI::parseRGBColor),
    // light positions X:Y:Z (INI::parseCoord3D).
    class GameDataReader {
      public:
        GameDataDefaults read(const GameFiles& gameFiles) const;

        // One file's GameData block over `gameDataDefaults`.
        void readText(std::string_view text, GameDataDefaults& gameDataDefaults) const;
    };
}
