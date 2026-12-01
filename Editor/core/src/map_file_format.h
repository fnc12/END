#pragma once

// The two map formats the editor reads and writes (END-TRIGGERS-DESIGN.md 7.10): EA's .map (with
// map.ini, map.str and the preview next to it), byte for byte, and the END map file, .endmap (one
// file, Core/Libraries/Source/EndMap).

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>

namespace end_editor {

    enum class MapFileFormat {
        ea,
        end,
    };

    // By the file name's extension, in any case: .endmap is an END map, anything else EA's.
    inline MapFileFormat mapFileFormatOf(const std::filesystem::path& path) {
        auto extension = path.extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char character) {
            return char(std::tolower(character));
        });
        if (extension == ".endmap") {
            return MapFileFormat::end;
        }
        return MapFileFormat::ea;
    }
}
