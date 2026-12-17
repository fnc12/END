// The END map file in the editor (END-TRIGGERS-DESIGN.md 7.10): an .endmap opened into the same
// model as an EA map, and "Save as END map" through the EA map converter of the EndMap library.
#include "editor_core.h"

#include <algorithm>

#include "game_launch.h"
#include "map_preview.h"

#include "end_map/ea_map_converter.h"
#include "end_map/end_map_reader.h"
#include "end_map/end_map_writer.h"
#include "end_map/map_asset_file_name.h"
#include "end_map/map_file_names.h"
#include "end_map/map_string_file.h"

namespace end_editor {

    namespace {
        std::string toString(const std::vector<char>& bytes) {
            return std::string(bytes.begin(), bytes.end());
        }
    }

    std::string EditorCore::readEndMap(std::string bytes,
                                       std::string& mapBytes,
                                       std::optional<std::string>& iniText,
                                       std::optional<std::string>& stringsText,
                                       MapSideFiles& mapSideFiles,
                                       std::string& triggersText) const {
        const end_map::EndMapReader endMapReader;
        auto read = endMapReader.read(std::move(bytes));
        if (const auto* readError = std::get_if<end_map::ReadError>(&read)) {
            return "not an END map this editor reads: " + readError->message;
        }
        auto& mapContent = std::get<end_map::MapContent>(read);
        MapTriggers mapTriggers;
        if (auto problem = mapTriggers.readContent(mapContent); !problem.empty()) {
            return "the triggers of this END map cannot be read: " + problem;
        }
        triggersText = mapTriggers.text();
        mapBytes = toString(mapContent.mapChunks.bytes);
        for (const auto& mapIniRow: mapContent.mapIni) {
            if (mapIniRow.name == end_map::MapFileNames::mapIni) {
                iniText = toString(mapIniRow.text);
            } else if (mapIniRow.name == end_map::MapFileNames::soloIni) {
                mapSideFiles.soloIni = toString(mapIniRow.text);
            }
        }
        if (!mapContent.mapStrings.empty()) {
            const end_map::MapStringFile mapStringFile;
            stringsText = mapStringFile.render(mapContent.mapStrings);
        }
        for (const auto& mapFileRow: mapContent.mapFiles) {
            if (mapFileRow.name == end_map::MapFileNames::readme) {
                mapSideFiles.readme = toString(mapFileRow.bytes);
            } else if (mapFileRow.name == end_map::MapFileNames::assetUsage) {
                mapSideFiles.assetUsage = toString(mapFileRow.bytes);
            } else if (end_map::MapAssetFileName{}.isAnimationFileName(mapFileRow.name)) {
                mapSideFiles.animationFiles.insert_or_assign(mapFileRow.name, toString(mapFileRow.bytes));
            }
        }
        return "";
    }

    std::string EditorCore::writeEndMapFile(const std::filesystem::path& target) {
        const auto map = this->savedMapBytes();
        const auto preview =
            encodeTga(mapPreviewSize, mapPreviewSize, renderMapPreview(this->document->map(), this->tileColors));
        const auto iniText = this->layer.iniText();
        const auto stringsText = this->layer.stringsText();
        end_map::EaMapSources eaMapSources;
        eaMapSources.game = end_map::Game::zeroHour;
        if (!this->userMapsFolder.empty() && isBaseGameUserMaps(this->userMapsFolder)) {
            eaMapSources.game = end_map::Game::generals;
        }
        eaMapSources.map = map;
        eaMapSources.preview = std::string_view(preview.data(), preview.size());
        if (iniText) {
            eaMapSources.mapIni = *iniText;
        }
        if (stringsText) {
            eaMapSources.mapStringFile = *stringsText;
        }
        if (this->sideFiles.soloIni) {
            eaMapSources.soloIni = *this->sideFiles.soloIni;
        }
        if (this->sideFiles.readme) {
            eaMapSources.readme = *this->sideFiles.readme;
        }
        if (this->sideFiles.assetUsage) {
            eaMapSources.assetUsage = *this->sideFiles.assetUsage;
        }
        const end_map::EaMapConverter eaMapConverter;
        const end_map::EndMapWriter endMapWriter;
        auto mapContent = eaMapConverter.convert(eaMapSources);
        this->triggers.writeContent(mapContent);
        // END @feature fnc12 17/12/2026 The map's animation clips as they were opened; map_files stays in name order.
        for (const auto& [name, bytes]: this->sideFiles.animationFiles) {
            mapContent.mapFiles.push_back(end_map::MapFileRow{name, std::vector<char>(bytes.begin(), bytes.end())});
        }
        std::sort(mapContent.mapFiles.begin(),
                  mapContent.mapFiles.end(),
                  [](const end_map::MapFileRow& left, const end_map::MapFileRow& right) {
                      return left.name < right.name;
                  });
        if (const auto writeError = endMapWriter.writeFile(mapContent, target)) {
            return "error: " + writeError->message;
        }
        return "";
    }
}
