#pragma once

// end-editor-cli --render-cameo: one ModelCameo block of an INI file (a map's map.ini) drawn the way the game draws
// it (end_model::CameoRenderer), from the game data of the folders given, into a PNG. Prints the picture's size, how
// many of its pixels show a model and the warnings.

#include <filesystem>
#include <string>
#include <vector>

namespace end_editor_tools {

    class CameoMaker {
      public:
        // 0 when the picture was written; else what went wrong is printed.
        int make(const std::vector<std::filesystem::path>& gameFolders,
                 const std::filesystem::path& iniPath,
                 const std::string& imageName,
                 const std::filesystem::path& outputPath) const;
    };
}
