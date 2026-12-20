#pragma once

// END @feature fnc12 17/12/2026 The names of a map's own art in map_files, next to MapFileNames' fixed side files: a
// W3D animation clip the map ships ("art/w3d/<clip>.w3d"). While the map is loaded the game finds it under that path
// like a file of its own archives (FileSystem::mountMapFiles), so an animation "<skeleton>.<clip>" of the map's INI
// resolves to it.

#include <cstddef>
#include <string_view>

namespace end_map {

    class MapAssetFileName {
      public:
        // The folder of a map's animation clips, as the game's own W3D folder (W3D_DIR_PATH), lowercase.
        static constexpr std::string_view animationFolder = "art/w3d/";

        static constexpr std::string_view animationExtension = ".w3d";

        // A W3D name field is 16 bytes with its terminating zero.
        static constexpr std::size_t maximumClipNameLength = 15;

        // "art/w3d/<clip>.w3d" with a clip name of 1 to 15 characters a-z, 0-9 and '_' (lowercase only, so one clip has one
        // name on every file system and in the content digest).
        bool isAnimationFileName(std::string_view name) const;

        // The clip name of an animation file name ("art/w3d/endprone.w3d" -> "endprone"); "" for any other name.
        std::string_view clipName(std::string_view name) const;
    };
}
