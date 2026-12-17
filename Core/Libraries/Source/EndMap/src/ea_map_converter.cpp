#include "end_map/ea_map_converter.h"

#include "end_map/format_version_rule.h"
#include "end_map/map_file_names.h"
#include "end_map/map_string_file.h"

namespace end_map {

    namespace {
        std::vector<char> toBytes(std::string_view bytes) {
            return std::vector<char>(bytes.begin(), bytes.end());
        }
    }

    MapContent EaMapConverter::convert(const EaMapSources& eaMapSources) const {
        MapContent mapContent;
        mapContent.mapInfo.game = std::int64_t(eaMapSources.game);
        mapContent.mapInfo.converterVersion = version;
        mapContent.mapChunks.bytes = toBytes(eaMapSources.map);

        for (const auto& [name, text]: {std::pair{MapFileNames::mapIni, eaMapSources.mapIni},
                                        std::pair{MapFileNames::soloIni, eaMapSources.soloIni}}) {
            if (text) {
                mapContent.mapIni.push_back(
                    MapIniRow{std::int64_t(mapContent.mapIni.size()), std::string(name), toBytes(*text)});
            }
        }

        if (eaMapSources.mapStringFile) {
            const MapStringFile mapStringFile;
            mapContent.mapStrings = mapStringFile.parse(*eaMapSources.mapStringFile);
        }

        // In name order (the primary key's): assetusage.txt, preview.tga, readme.txt.
        for (const auto& [name, bytes]: {std::pair{MapFileNames::assetUsage, eaMapSources.assetUsage},
                                         std::pair{MapFileNames::preview, eaMapSources.preview},
                                         std::pair{MapFileNames::readme, eaMapSources.readme}}) {
            if (bytes) {
                mapContent.mapFiles.push_back(MapFileRow{std::string(name), toBytes(*bytes)});
            }
        }
        // END @feature fnc12 17/12/2026 The version its content needs (an EA map whose map.ini uses ExtendModule: 2).
        const FormatVersionRule formatVersionRule;
        mapContent.mapInfo.formatVersion = formatVersionRule.requiredVersion(mapContent);
        return mapContent;
    }
}
