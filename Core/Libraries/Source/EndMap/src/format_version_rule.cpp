#include "end_map/format_version_rule.h"

#include "end_map/format.h"
#include "end_map/map_asset_file_name.h"
#include "end_map/map_audio_file_name.h"
#include "end_map/map_rule_names.h"

#include <algorithm>

namespace end_map {

    std::int64_t FormatVersionRule::requiredVersion(const MapContent& mapContent) const {
        if (this->hasAudioFiles(mapContent)) {
            return mapAudioVersion;
        }
        if (this->usesRadar(mapContent)) {
            return radarVersion;
        }
        if (this->usesStartingMoneyOrGeneralPowers(mapContent)) {
            return startingMoneyAndGeneralPowersVersion;
        }
        if (!mapContent.mapSlots.empty() || !mapContent.mapRules.empty()) {
            return slotRulesVersion;
        }
        if (this->hasAnimationFiles(mapContent)) {
            return mapAnimationsVersion;
        }
        for (const auto& mapIniRow: mapContent.mapIni) {
            if (this->usesExtendModule(std::string_view(mapIniRow.text.data(), mapIniRow.text.size()))) {
                return mapAnimationsVersion;
            }
        }
        return Format::firstVersion;
    }

    void FormatVersionRule::applyTo(MapContent& mapContent) const {
        mapContent.mapInfo.formatVersion = this->requiredVersion(mapContent);
        mapContent.mapInfo.minimumEndVersion = std::string(this->minimumEndVersion(mapContent.mapInfo.formatVersion));
    }

    std::string_view FormatVersionRule::minimumEndVersion(std::int64_t formatVersion) const {
        if (formatVersion == mapAnimationsVersion) {
            return "0.1.6";
        }
        if (formatVersion >= slotRulesVersion && formatVersion <= mapAudioVersion) {
            return "0.1.7";
        }
        return {};
    }

    bool FormatVersionRule::usesStartingMoneyOrGeneralPowers(const MapContent& mapContent) const {
        const bool slotStartingMoney =
            std::any_of(mapContent.mapSlots.begin(), mapContent.mapSlots.end(), [](const MapSlotRow& mapSlotRow) {
                return !mapSlotRow.startingMoney.empty();
            });
        return slotStartingMoney ||
               std::any_of(mapContent.mapRules.begin(), mapContent.mapRules.end(), [](const MapRuleRow& mapRuleRow) {
                   return mapRuleRow.key == MapRuleNames::generalPowers;
               });
    }

    bool FormatVersionRule::usesRadar(const MapContent& mapContent) const {
        return std::any_of(mapContent.mapRules.begin(), mapContent.mapRules.end(), [](const MapRuleRow& mapRuleRow) {
            return mapRuleRow.key == MapRuleNames::radar;
        });
    }

    bool FormatVersionRule::hasAnimationFiles(const MapContent& mapContent) const {
        const MapAssetFileName mapAssetFileName;
        for (const auto& mapFileRow: mapContent.mapFiles) {
            if (mapAssetFileName.isAnimationFileName(mapFileRow.name)) {
                return true;
            }
        }
        return false;
    }

    bool FormatVersionRule::hasAudioFiles(const MapContent& mapContent) const {
        const MapAudioFileName mapAudioFileName;
        return std::any_of(mapContent.mapFiles.begin(), mapContent.mapFiles.end(), [&](const MapFileRow& mapFileRow) {
            return mapAudioFileName.isAudioFileName(mapFileRow.name);
        });
    }

    bool FormatVersionRule::usesExtendModule(std::string_view iniText) const {
        constexpr std::string_view keyword = "extendmodule";
        std::size_t lineStart = 0;
        while (lineStart < iniText.size()) {
            std::size_t lineEnd = iniText.find('\n', lineStart);
            if (lineEnd == std::string_view::npos) {
                lineEnd = iniText.size();
            }
            std::size_t position = lineStart;
            while (position < lineEnd && (iniText.at(position) == ' ' || iniText.at(position) == '\t')) {
                ++position;
            }
            std::size_t matched = 0;
            while (matched < keyword.size() && position + matched < lineEnd) {
                char character = iniText.at(position + matched);
                if (character >= 'A' && character <= 'Z') {
                    character = char(character - 'A' + 'a');
                }
                if (character != keyword.at(matched)) {
                    break;
                }
                ++matched;
            }
            if (matched == keyword.size()) {
                const std::size_t after = position + matched;
                if (after == lineEnd) {
                    return true;
                }
                const char next = iniText.at(after);
                if (next == ' ' || next == '\t' || next == '\r' || next == '=' || next == ';') {
                    return true;
                }
            }
            lineStart = lineEnd + 1;
        }
        return false;
    }
}
