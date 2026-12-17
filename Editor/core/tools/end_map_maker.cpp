#include "end_map_maker.h"

#include "map_animation_folder.h"
#include "triggers/map_triggers.h"

#include "end_map/ea_map_converter.h"
#include "end_map/ea_map_sources.h"
#include "end_map/end_map_writer.h"

#include <algorithm>
#include <fstream>
#include <iterator>

namespace end_editor_tools {

    std::optional<std::string> EndMapMaker::readFile(const std::filesystem::path& path) const {
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            return std::nullopt;
        }
        return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }

    std::string EndMapMaker::make(const std::filesystem::path& mapPath,
                                  const std::filesystem::path& triggerSetPath,
                                  const std::filesystem::path& outputPath,
                                  const std::optional<std::filesystem::path>& rawTriggerRowPath) const {
        const std::optional<std::string> mapBytes = this->readFile(mapPath);
        if (!mapBytes) {
            return "cannot read " + mapPath.string();
        }
        const std::optional<std::string> mapIni = this->readFile(mapPath.parent_path() / "map.ini");
        const std::optional<std::string> mapStringFile = this->readFile(mapPath.parent_path() / "map.str");
        const std::optional<std::string> triggerSet = this->readFile(triggerSetPath);
        if (!triggerSet) {
            return "cannot read " + triggerSetPath.string();
        }

        end_map::EaMapSources eaMapSources;
        eaMapSources.map = *mapBytes;
        if (mapIni) {
            eaMapSources.mapIni = *mapIni;
        }
        if (mapStringFile) {
            eaMapSources.mapStringFile = *mapStringFile;
        }
        end_map::MapContent mapContent = end_map::EaMapConverter().convert(eaMapSources);

        end_editor::MapTriggers mapTriggers;
        if (std::string problem = mapTriggers.load(*triggerSet); !problem.empty()) {
            return triggerSetPath.string() + ": " + problem;
        }
        mapTriggers.writeContent(mapContent);
        if (rawTriggerRowPath) {
            const std::optional<std::string> rawRow = this->readFile(*rawTriggerRowPath);
            if (!rawRow) {
                return "cannot read " + rawTriggerRowPath->string();
            }
            end_map::TriggerRow triggerRow;
            triggerRow.position = static_cast<std::int64_t>(mapContent.triggers.size());
            triggerRow.name = "Raw row";
            triggerRow.text = *rawRow;
            mapContent.triggers.push_back(std::move(triggerRow));
        }
        // END @feature fnc12 17/12/2026 The map's animation clips (<map folder>/art/w3d), in map_files' name order.
        for (const auto& [name, bytes]: end_editor::MapAnimationFolder().read(mapPath.parent_path())) {
            mapContent.mapFiles.push_back(end_map::MapFileRow{name, std::vector<char>(bytes.begin(), bytes.end())});
        }
        std::sort(mapContent.mapFiles.begin(),
                  mapContent.mapFiles.end(),
                  [](const end_map::MapFileRow& left, const end_map::MapFileRow& right) {
                      return left.name < right.name;
                  });
        if (std::optional<end_map::WriteError> writeError = end_map::EndMapWriter().writeFile(mapContent, outputPath)) {
            return "cannot write " + outputPath.string() + ": " + writeError->message;
        }
        return "";
    }
}
