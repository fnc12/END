#include "scripts_importer.h"

#include "map_document.h"
#include "script_chunk_translator.h"
#include "scripts_file_reader.h"
#include "sides_list_splicer.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>

namespace end_editor {

    namespace {
        ScriptsImportOutcome refusal(std::string note) {
            return ScriptsImportOutcome{false, true, std::move(note)};
        }

        std::string plural(std::size_t count, std::string_view word) {
            return std::to_string(count) + " " + std::string(word) + (count == 1 ? "" : "s");
        }

        // The index of the side of that playerName, or the side count when none.
        std::size_t sideIndex(const MapFile& map, std::string_view player) {
            for (std::size_t i = 0; i < map.sides.size(); ++i) {
                const auto* name = findDictValue(map.sides.at(i).player, "playerName");
                if (name && name->text() == player) {
                    return i;
                }
            }
            return map.sides.size();
        }
    }

    ScriptsImportOutcome ScriptsImporter::run(const ImportScripts& importScripts, MapDocument& document) const {
        std::ifstream stream(std::filesystem::path(importScripts.path), std::ios::binary);
        if (!stream) {
            return refusal("scripts.import: cannot read " + importScripts.path);
        }
        const std::string bytes{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
        try {
            const ScriptsFileReader scriptsFileReader;
            return this->importFile(scriptsFileReader.read(bytes), importScripts.player, document);
        } catch (const ChunkError& error) {
            return refusal("scripts.import: " + importScripts.path + " is not a script file that can be read (" +
                           error.what() + ")");
        }
    }

    ScriptsImportOutcome
    ScriptsImporter::importFile(const ScriptsFile& scriptsFile, std::string_view player, MapDocument& document) const {
        if (scriptsFile.objectCount != 0 || scriptsFile.polygonTriggerCount != 0 ||
            scriptsFile.waypointLinkCount != 0) {
            return refusal("scripts.import: the file has " + plural(scriptsFile.objectCount, "object") + ", " +
                           plural(scriptsFile.polygonTriggerCount, "polygon trigger") + " and " +
                           plural(scriptsFile.waypointLinkCount, "waypoint link") +
                           " exported with its scripts; importing those is not supported yet");
        }
        if (document.sidesListVersion() == 0) {
            return refusal("scripts.import: the map has no players (no SidesList)");
        }
        const auto& map = document.map();
        if (scriptsFile.lists.size() > scriptsFile.playerNames.size()) {
            return refusal("scripts.import: the file has " + plural(scriptsFile.lists.size(), "script list") +
                           " but names " + plural(scriptsFile.playerNames.size(), "player"));
        }
        // Which side each list goes to (WorldBuilder skips the empty ones).
        std::vector<std::pair<std::size_t, const ScriptsFileList*>> targets;
        for (std::size_t i = 0; i < scriptsFile.lists.size(); ++i) {
            const auto& list = scriptsFile.lists.at(i);
            if (list.scripts.empty() && list.groups.empty()) {
                continue;
            }
            std::string_view name = scriptsFile.playerNames.at(i);
            if (scriptsFile.lists.size() == 1 && !player.empty()) {
                name = player;
            } else if (name == "**SELECTION**") {
                return refusal("scripts.import: the file holds a selection of scripts; name the player to give "
                               "them to (scripts.import\t<file>\t<player>)");
            }
            const auto side = sideIndex(map, name);
            if (side == map.sides.size()) {
                return refusal("scripts.import: the map has no player \"" + std::string(name) +
                               "\" for the file's scripts");
            }
            targets.emplace_back(side, &list);
        }
        // The teams: one of a name the map (or the file before it) has is skipped, as WorldBuilder does.
        std::set<std::string, std::less<>> teamNames;
        for (const auto& team: map.teams) {
            if (const auto* name = findDictValue(team, "teamName")) {
                teamNames.insert(std::string(name->text()));
            }
        }
        std::vector<const Dict*> teams;
        std::size_t skipped = 0;
        for (const auto& team: scriptsFile.teams) {
            const auto* name = findDictValue(team, "teamName");
            const auto teamName = name ? std::string(name->text()) : std::string();
            if (teamNames.count(teamName) != 0) {
                ++skipped;
                continue;
            }
            const auto* owner = findDictValue(team, "teamOwner");
            const auto ownerName = owner ? owner->text() : std::string_view();
            if (sideIndex(map, ownerName) == map.sides.size()) {
                return refusal("scripts.import: the team \"" + teamName + "\" belongs to the player \"" +
                               std::string(ownerName) + "\", which the map does not have");
            }
            teamNames.insert(teamName);
            teams.push_back(&team);
        }
        if (targets.empty() && teams.empty()) {
            return ScriptsImportOutcome{
                false,
                false,
                "scripts.import: nothing to import" +
                    (skipped != 0 ? " (" + plural(skipped, "team") + " the map has already)" : std::string())};
        }

        SidesListInsertion sidesListInsertion;
        std::size_t scriptCount = 0;
        std::size_t groupCount = 0;
        std::set<std::size_t> sides;
        try {
            const ScriptChunkTranslator scriptChunkTranslator(scriptsFile.names, [&](const std::string& name) {
                return document.sidesListNameId(name);
            });
            for (const auto& [side, list]: targets) {
                auto found = std::find_if(sidesListInsertion.sideScripts.begin(),
                                          sidesListInsertion.sideScripts.end(),
                                          [side = side](const SideScriptsInsertion& known) {
                                              return known.side == side;
                                          });
                if (found == sidesListInsertion.sideScripts.end()) {
                    sidesListInsertion.sideScripts.push_back(SideScriptsInsertion{side, {}, {}});
                    found = std::prev(sidesListInsertion.sideScripts.end());
                }
                for (const auto& script: list->scripts) {
                    found->scripts += scriptChunkTranslator.translate(script);
                }
                for (const auto& group: list->groups) {
                    found->groups += scriptChunkTranslator.translate(group);
                }
                scriptCount += list->scripts.size();
                groupCount += list->groups.size();
                sides.insert(side);
            }
            for (const auto* team: teams) {
                sidesListInsertion.teams += document.encodeSidesListDict(*team);
            }
            sidesListInsertion.teamCount = std::int32_t(teams.size());
            const SidesListSplicer sidesListSplicer;
            document.changeSidesList(sidesListSplicer.insert(document.sidesListData(),
                                                             document.sidesListVersion(),
                                                             document.names(),
                                                             sidesListInsertion));
        } catch (const ChunkError& error) {
            return refusal(std::string("scripts.import: ") + error.what());
        }
        auto note = "Imported " + plural(scriptCount, "script") + " and " + plural(groupCount, "script group") +
                    " for " + plural(sides.size(), "player") + ", " + plural(teams.size(), "team");
        if (skipped != 0) {
            note += " (" + plural(skipped, "team") + " skipped: the map has them already)";
        }
        return ScriptsImportOutcome{true, false, note};
    }
}
