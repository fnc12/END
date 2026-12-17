#pragma once

// END @feature fnc12 17/12/2026 The animation clips a map maker puts next to an EA map, in the map's folder:
// <map folder>/art/w3d/<clip>.w3d (folder names in any case, Art/W3D as the game's own). Opening the map (or
// end-editor-cli --end-map) reads them, and the END map saved from it carries them in map_files
// (end_map::MapAssetFileName), where the game finds them while the map is loaded.

#include <filesystem>
#include <map>
#include <string>

namespace end_editor {

    class MapAnimationFolder {
      public:
        // "art/w3d/<clip>.w3d" -> the file's bytes, for each file there whose lowercase name is a clip file name;
        // other files are left out. Empty when the folder has none.
        std::map<std::string, std::string> read(const std::filesystem::path& mapFolder) const;

      private:
        // The entry of folder named name in any case, or an empty path.
        std::filesystem::path findEntry(const std::filesystem::path& folder, const std::string& name) const;

        std::string lowercase(std::string text) const;
    };
}
