// The END map file in the editor (END-TRIGGERS-DESIGN.md 7.10): an .endmap opened into the same
// model as an EA map, and "Save as END map" through the EA map converter of the EndMap library. Its slot rules
// (map_slots, map_rules), animation clips and audio files are kept through open and save.
#include "editor_core.h"

#include "game_launch.h"
#include "map_preview.h"
#include "slot_rules/slot_rules_check.h"

#include "end_map/ea_map_converter.h"
#include "end_map/end_map_reader.h"
#include "end_map/end_map_writer.h"
#include "end_map/format_version_rule.h"
#include "end_map/map_animation_files.h"
#include "end_map/map_asset_file_name.h"
#include "end_map/map_audio_file_name.h"
#include "end_map/map_audio_files.h"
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
                                       std::string& triggersText,
                                       MapSlotRules& mapSlotRules) const {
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
        mapSlotRules.mapSlots = std::move(mapContent.mapSlots);
        mapSlotRules.mapRules = std::move(mapContent.mapRules);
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
            } else if (end_map::MapAudioFileName{}.isAudioFileName(mapFileRow.name)) {
                mapSideFiles.audioFiles.insert_or_assign(mapFileRow.name, toString(mapFileRow.bytes));
            }
        }
        return "";
    }

    std::string EditorCore::writeEndMapFile(const std::filesystem::path& target) {
        // The game refuses slot rules it cannot play (the END map's checker refuses to write them): say so in words
        // the user can act on, and write nothing.
        const auto& mapSlotRules = this->layer.state().mapSlotRules;
        const SlotRulesCheck slotRulesCheck;
        if (const auto problem = slotRulesCheck.problem(mapSlotRules, this->openMapStartPositions());
            !problem.empty()) {
            return "error: not saved, the slot rules cannot be played: " + problem;
        }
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
        // The map's animation clips as they were opened.
        const end_map::MapAnimationFiles mapAnimationFiles;
        mapAnimationFiles.addTo(mapContent, this->sideFiles.animationFiles);
        // And its own audio files (map.audio.add, or as they were opened).
        const end_map::MapAudioFiles mapAudioFiles;
        mapAudioFiles.addTo(mapContent, this->sideFiles.audioFiles);
        mapContent.mapSlots = mapSlotRules.mapSlots;
        mapContent.mapRules = mapSlotRules.mapRules;
        // The format version all of it needs (the slot rules need version 3).
        const end_map::FormatVersionRule formatVersionRule;
        formatVersionRule.applyTo(mapContent);
        if (const auto writeError = endMapWriter.writeFile(mapContent, target)) {
            return "error: " + writeError->message;
        }
        return "";
    }
}
