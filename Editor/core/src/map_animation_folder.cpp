#include "map_animation_folder.h"

#include "end_map/map_asset_file_name.h"

#include <cctype>
#include <fstream>
#include <iterator>
#include <system_error>

namespace end_editor {

    std::string MapAnimationFolder::lowercase(std::string text) const {
        for (char& character: text) {
            character = char(std::tolower(static_cast<unsigned char>(character)));
        }
        return text;
    }

    std::filesystem::path MapAnimationFolder::findEntry(const std::filesystem::path& folder,
                                                        const std::string& name) const {
        std::error_code error;
        for (const auto& entry: std::filesystem::directory_iterator(folder, error)) {
            if (this->lowercase(entry.path().filename().string()) == name) {
                return entry.path();
            }
        }
        return {};
    }

    std::map<std::string, std::string> MapAnimationFolder::read(const std::filesystem::path& mapFolder) const {
        std::map<std::string, std::string> files;
        const std::filesystem::path artFolder = this->findEntry(mapFolder, "art");
        if (artFolder.empty()) {
            return files;
        }
        const std::filesystem::path w3dFolder = this->findEntry(artFolder, "w3d");
        if (w3dFolder.empty()) {
            return files;
        }
        const end_map::MapAssetFileName mapAssetFileName;
        std::error_code error;
        for (const auto& entry: std::filesystem::directory_iterator(w3dFolder, error)) {
            if (!entry.is_regular_file(error)) {
                continue;
            }
            const std::string name = std::string(end_map::MapAssetFileName::animationFolder) +
                                     this->lowercase(entry.path().filename().string());
            if (!mapAssetFileName.isAnimationFileName(name)) {
                continue;
            }
            std::ifstream file(entry.path(), std::ios::binary);
            if (!file) {
                continue;
            }
            files.insert_or_assign(name,
                                   std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()));
        }
        return files;
    }
}
