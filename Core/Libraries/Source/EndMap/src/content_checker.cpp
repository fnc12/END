#include "end_map/content_checker.h"

#include "end_map/format.h"
#include "end_map/format_version_rule.h"
#include "end_map/game.h"
#include "end_map/map_asset_file_name.h"
#include "end_map/map_audio_file_checker.h"
#include "end_map/map_audio_file_name.h"
#include "end_map/map_file_names.h"
#include "end_map/slot_rules_checker.h"
#include "end_map/utf8_text.h"
#include "end_map/w3d_animation_file_checker.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <set>
#include <string_view>
#include <vector>

namespace end_map {

    namespace {
        // Positions >= 0 and strictly increasing; the problem, or "" none.
        template<class Row>
        std::string positionProblem(std::string_view table, const std::vector<Row>& rows) {
            std::int64_t previous = -1;
            for (const auto& row: rows) {
                if (row.position <= previous) {
                    return std::string(table) + ": positions not strictly increasing from 0 (" +
                           std::to_string(row.position) + " after " + std::to_string(previous) + ")";
                }
                previous = row.position;
            }
            return {};
        }

        std::string textProblem(std::string_view table, std::string_view column, std::string_view text) {
            if (!isValidUtf8WithoutZero(text)) {
                return std::string(table) + "." + std::string(column) + ": not UTF-8 text without zero bytes";
            }
            return {};
        }
    }

    std::optional<std::string> ContentChecker::check(const MapContent& mapContent) const {
        const auto& mapInfo = mapContent.mapInfo;
        if (mapInfo.id != 1) {
            return "map_info: the row's id is not 1";
        }
        // The version the content needs, no other (FormatVersionRule).
        const FormatVersionRule formatVersionRule;
        const std::int64_t requiredVersion = formatVersionRule.requiredVersion(mapContent);
        if (mapInfo.formatVersion != requiredVersion) {
            return "map_info: format_version " + std::to_string(mapInfo.formatVersion) + ", its content needs " +
                   std::to_string(requiredVersion);
        }
        // The version's own release, no other: one content, one file.
        if (mapInfo.minimumEndVersion != formatVersionRule.minimumEndVersion(mapInfo.formatVersion)) {
            return "map_info: minimum_end_version '" + mapInfo.minimumEndVersion + "' is not format version " +
                   std::to_string(mapInfo.formatVersion) + "'s";
        }
        if (mapInfo.game != std::int64_t(Game::zeroHour) && mapInfo.game != std::int64_t(Game::generals)) {
            return "map_info: unknown game " + std::to_string(mapInfo.game);
        }
        if (mapInfo.converterVersion < 0) {
            return "map_info: negative converter_version";
        }
        if (mapContent.mapChunks.id != 1) {
            return "map_chunks: the row's id is not 1";
        }

        std::vector<std::string> problems;
        problems.push_back(positionProblem("map_ini", mapContent.mapIni));
        problems.push_back(positionProblem("map_strings", mapContent.mapStrings));
        problems.push_back(positionProblem("trigger_categories", mapContent.triggerCategories));
        problems.push_back(positionProblem("trigger_variables", mapContent.triggerVariables));
        problems.push_back(positionProblem("triggers", mapContent.triggers));
        problems.push_back(positionProblem("predefined_initials", mapContent.predefinedInitials));
        for (auto& problem: problems) {
            if (!problem.empty()) {
                return std::move(problem);
            }
        }

        bool hasMapIni = false;
        bool hasSoloIni = false;
        for (const auto& mapIniRow: mapContent.mapIni) {
            auto& seen = mapIniRow.name == MapFileNames::mapIni ? hasMapIni : hasSoloIni;
            if ((mapIniRow.name != MapFileNames::mapIni && mapIniRow.name != MapFileNames::soloIni) || seen) {
                return "map_ini: unknown or repeated file name";
            }
            seen = true;
        }

        const std::array<std::string_view, 3> fileNames{MapFileNames::assetUsage,
                                                        MapFileNames::preview,
                                                        MapFileNames::readme};
        const std::string* previousName = nullptr;
        // The audio events of the map's audio files, lowercase: one name is one event, in any case and of any kind.
        std::set<std::string> audioEventNames;
        for (const auto& mapFileRow: mapContent.mapFiles) {
            // Or one of the map's animation clips, checked to be one.
            const MapAssetFileName mapAssetFileName;
            const MapAudioFileName mapAudioFileName;
            if (mapAssetFileName.isAnimationFileName(mapFileRow.name)) {
                const W3dAnimationFileChecker w3dAnimationFileChecker;
                if (auto problem =
                        w3dAnimationFileChecker.check(mapAssetFileName.clipName(mapFileRow.name), mapFileRow.bytes)) {
                    return "map_files: " + mapFileRow.name + ": " + *problem;
                }
            } else if (const std::optional<MapAudioKind> mapAudioKind = mapAudioFileName.kind(mapFileRow.name)) {
                // Or one of the map's audio files, checked to be one the game's audio players all play.
                const MapAudioFileChecker mapAudioFileChecker;
                if (auto problem = mapAudioFileChecker.check(*mapAudioKind,
                                                             mapAudioFileName.extension(mapFileRow.name),
                                                             mapFileRow.bytes)) {
                    return "map_files: " + mapFileRow.name + ": " + *problem;
                }
                std::string eventName(mapAudioFileName.eventName(mapFileRow.name));
                std::transform(eventName.begin(), eventName.end(), eventName.begin(), [](char character) {
                    if (character >= 'A' && character <= 'Z') {
                        return char(character - 'A' + 'a');
                    }
                    return character;
                });
                if (!audioEventNames.insert(eventName).second) {
                    return "map_files: " + mapFileRow.name + ": another audio file of the map has its event name";
                }
            } else if (std::find(fileNames.begin(), fileNames.end(), mapFileRow.name) == fileNames.end()) {
                return "map_files: unknown file name";
            }
            if (previousName && !(*previousName < mapFileRow.name)) {
                return "map_files: names not strictly increasing";
            }
            previousName = &mapFileRow.name;
        }

        for (const auto& mapStringRow: mapContent.mapStrings) {
            if (mapStringRow.label.empty()) {
                return "map_strings: an empty label";
            }
            for (auto problem: {textProblem("map_strings", "label", mapStringRow.label),
                                textProblem("map_strings", "text", mapStringRow.text)}) {
                if (!problem.empty()) {
                    return problem;
                }
            }
        }
        for (const auto& triggerCategoryRow: mapContent.triggerCategories) {
            if (auto problem = textProblem("trigger_categories", "name", triggerCategoryRow.name); !problem.empty()) {
                return problem;
            }
        }
        for (const auto& triggerVariableRow: mapContent.triggerVariables) {
            for (auto problem: {textProblem("trigger_variables", "name", triggerVariableRow.name),
                                textProblem("trigger_variables", "type", triggerVariableRow.type),
                                textProblem("trigger_variables", "initial_value", triggerVariableRow.initialValue)}) {
                if (!problem.empty()) {
                    return problem;
                }
            }
        }
        for (const auto& triggerRow: mapContent.triggers) {
            for (auto problem: {textProblem("triggers", "name", triggerRow.name),
                                textProblem("triggers", "category", triggerRow.category),
                                textProblem("triggers", "text", triggerRow.text)}) {
                if (!problem.empty()) {
                    return problem;
                }
            }
        }
        for (const auto& predefinedInitialRow: mapContent.predefinedInitials) {
            for (auto problem: {textProblem("predefined_initials", "variable", predefinedInitialRow.variable),
                                textProblem("predefined_initials", "value", predefinedInitialRow.value)}) {
                if (!problem.empty()) {
                    return problem;
                }
            }
        }
        const SlotRulesChecker slotRulesChecker;
        return slotRulesChecker.check(mapContent);
    }
}
