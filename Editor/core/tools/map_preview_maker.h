#pragma once

// end-editor-cli --render-map-preview: a map's preview (end_editor::renderMapPreview: its heights, its tiles' colors,
// water and lit slopes) as a PNG with the playable area's shape, `longSide` pixels on its longer side, for people to
// look at (the website's map pages: "The whole map"). The game's own preview.tga stays square (mapPreviewSize): its
// map dialog gives it the map's shape back. Reads an END map (.endmap) or an EA map (.map); the tiles' colors come
// from the game data of the folders given. Prints the picture's size.

#include <filesystem>
#include <vector>

namespace end_editor_tools {

    class MapPreviewMaker {
      public:
        // 0 when the picture was written; else what went wrong is printed.
        int make(const std::vector<std::filesystem::path>& gameFolders,
                 const std::filesystem::path& mapPath,
                 int longSide,
                 const std::filesystem::path& outputPath) const;
    };
}
