#pragma once

// end-editor-cli --end-map: an END map file for the game's test maps (scripts/qa/maps), made from an EA
// .map (with its map.ini and map.str next to it, when there are, and (END @feature fnc12 17/12/2026) the animation
// clips of its art/w3d folder, MapAnimationFolder) and a trigger set in the text form. Needs no
// game folder. The set is parsed, not checked, so a test map can carry a type error; a raw trigger
// row is written as it is (one that does not parse), so the game's refusal at load can be tested.

#include <filesystem>
#include <optional>
#include <string>

namespace end_editor_tools {

    class EndMapMaker {
      public:
        // "" when the file was written, else why not.
        std::string make(const std::filesystem::path& mapPath,
                         const std::filesystem::path& triggerSetPath,
                         const std::filesystem::path& outputPath,
                         const std::optional<std::filesystem::path>& rawTriggerRowPath) const;

      private:
        std::optional<std::string> readFile(const std::filesystem::path& path) const;
    };
}
