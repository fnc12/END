#include "agent/readers/store_script_reader.h"

namespace end_editor::agent {

    namespace {
        // What the store's search_text is compared with: ASCII letters in lower case.
        std::string asciiLower(std::string_view text) {
            std::string result;
            result.reserve(text.size());
            for (const char character: text) {
                result.push_back(character >= 'A' && character <= 'Z' ? char(character - 'A' + 'a') : character);
            }
            return result;
        }

        ScriptEntry scriptEntryOf(const MapScriptRow& mapScriptRow) {
            ScriptEntry scriptEntry;
            scriptEntry.id = mapScriptRow.id;
            scriptEntry.kind = mapScriptRow.kind;
            scriptEntry.name = mapScriptRow.name;
            scriptEntry.label = mapScriptRow.label;
            scriptEntry.active = mapScriptRow.active;
            scriptEntry.subroutine = mapScriptRow.subroutine;
            if (mapScriptRow.kind == "script") {
                scriptEntry.scriptSummary = ScriptSummary{mapScriptRow.oneShot,
                                                          mapScriptRow.easy,
                                                          mapScriptRow.normal,
                                                          mapScriptRow.hard,
                                                          mapScriptRow.delaySeconds,
                                                          mapScriptRow.conditionCount,
                                                          mapScriptRow.orCount,
                                                          mapScriptRow.actionCount,
                                                          mapScriptRow.falseActionCount};
            }
            scriptEntry.problems = mapScriptRow.problemCount;
            return scriptEntry;
        }
    }

    StoreScriptReader::StoreScriptReader(Storage& storage) : storage(storage) {}

    std::vector<ScriptHint> StoreScriptReader::scriptHints(std::int64_t playerId, std::int64_t scriptId) const {
        using namespace sqlite_orm;
        std::vector<ScriptHint> scriptHints;
        for (auto& mapScriptHintRow: this->storage.iterate<MapScriptHintRow>(
                 where(c(&MapScriptHintRow::playerId) == playerId && c(&MapScriptHintRow::scriptId) == scriptId),
                 order_by(&MapScriptHintRow::id))) {
            scriptHints.push_back(ScriptHint{std::move(mapScriptHintRow.topic),
                                             std::move(mapScriptHintRow.text),
                                             std::move(mapScriptHintRow.source)});
        }
        return scriptHints;
    }

    ScriptTree StoreScriptReader::scriptTree(std::string_view search) const {
        using namespace sqlite_orm;
        const auto needle = asciiLower(search);
        const auto matches = [&needle](const MapScriptRow& mapScriptRow) {
            return needle.empty() || mapScriptRow.searchText.find(needle) != std::string::npos;
        };
        ScriptTree scriptTree;
        scriptTree.scriptHints = this->scriptHints(0, 0);
        for (auto& mapScriptPlayerRow: this->storage.iterate<MapScriptPlayerRow>(order_by(&MapScriptPlayerRow::id))) {
            ScriptPlayer scriptPlayer;
            scriptPlayer.id = mapScriptPlayerRow.id;
            scriptPlayer.side = mapScriptPlayerRow.side;
            scriptPlayer.name = std::move(mapScriptPlayerRow.name);
            scriptPlayer.label = std::move(mapScriptPlayerRow.label);
            scriptPlayer.displayName = std::move(mapScriptPlayerRow.displayName);
            scriptPlayer.faction = std::move(mapScriptPlayerRow.faction);
            scriptPlayer.factionSide = std::move(mapScriptPlayerRow.factionSide);
            scriptPlayer.human = mapScriptPlayerRow.human;
            scriptPlayer.role = std::move(mapScriptPlayerRow.role);
            scriptPlayer.hint = std::move(mapScriptPlayerRow.hint);
            scriptPlayer.hintSource = std::move(mapScriptPlayerRow.hintSource);
            scriptPlayer.groups = mapScriptPlayerRow.groupCount;
            scriptPlayer.scripts = mapScriptPlayerRow.scriptCount;
            scriptPlayer.problems = mapScriptPlayerRow.problemCount;
            for (const auto& mapScriptRow: this->storage.iterate<MapScriptRow>(
                     where(c(&MapScriptRow::playerId) == scriptPlayer.id && c(&MapScriptRow::groupId) == 0),
                     order_by(&MapScriptRow::position))) {
                if (mapScriptRow.kind != "group") {
                    if (matches(mapScriptRow)) {
                        scriptPlayer.scriptItems.emplace_back(scriptEntryOf(mapScriptRow));
                    }
                    continue;
                }
                // A group is listed when it matches or one of its scripts does, with the scripts
                // that match.
                const bool groupMatches = matches(mapScriptRow);
                ScriptGroup scriptGroup{scriptEntryOf(mapScriptRow), {}};
                for (const auto& groupedScriptRow:
                     this->storage.iterate<MapScriptRow>(where(c(&MapScriptRow::groupId) == mapScriptRow.id),
                                                         order_by(&MapScriptRow::position))) {
                    if (matches(groupedScriptRow)) {
                        scriptGroup.scriptEntries.push_back(scriptEntryOf(groupedScriptRow));
                    }
                }
                if (groupMatches || !scriptGroup.scriptEntries.empty()) {
                    scriptPlayer.scriptItems.emplace_back(std::move(scriptGroup));
                }
            }
            scriptTree.scriptPlayers.push_back(std::move(scriptPlayer));
        }
        return scriptTree;
    }

    ScriptLine StoreScriptReader::scriptLine(MapScriptLineRow& mapScriptLineRow) const {
        using namespace sqlite_orm;
        ScriptLine scriptLine;
        scriptLine.type = mapScriptLineRow.type;
        scriptLine.internalName = std::move(mapScriptLineRow.internalName);
        scriptLine.templateName = std::move(mapScriptLineRow.templateName);
        scriptLine.status = std::move(mapScriptLineRow.status);
        scriptLine.note = std::move(mapScriptLineRow.note);
        scriptLine.text = std::move(mapScriptLineRow.text);
        for (auto& mapScriptPartRow:
             this->storage.iterate<MapScriptPartRow>(where(c(&MapScriptPartRow::lineId) == mapScriptLineRow.id),
                                                     order_by(&MapScriptPartRow::position))) {
            ScriptPart scriptPart;
            scriptPart.text = std::move(mapScriptPartRow.text);
            scriptPart.value = mapScriptPartRow.value;
            if (mapScriptPartRow.value) {
                scriptPart.parameterType = std::move(mapScriptPartRow.parameterType);
                scriptPart.raw = std::move(mapScriptPartRow.raw);
            }
            scriptLine.scriptParts.push_back(std::move(scriptPart));
        }
        return scriptLine;
    }

    std::vector<ScriptLine> StoreScriptReader::scriptLines(std::int64_t scriptId, std::string_view section) const {
        using namespace sqlite_orm;
        std::vector<ScriptLine> scriptLines;
        for (auto& mapScriptLineRow: this->storage.iterate<MapScriptLineRow>(
                 where(c(&MapScriptLineRow::scriptId) == scriptId &&
                       c(&MapScriptLineRow::section) == std::string(section)),
                 multi_order_by(order_by(&MapScriptLineRow::clause), order_by(&MapScriptLineRow::position)))) {
            scriptLines.push_back(this->scriptLine(mapScriptLineRow));
        }
        return scriptLines;
    }

    std::vector<std::vector<ScriptLine>> StoreScriptReader::conditionBlocks(std::int64_t scriptId) const {
        using namespace sqlite_orm;
        std::vector<std::vector<ScriptLine>> conditionBlocks;
        int clause = -1;
        for (auto& mapScriptLineRow: this->storage.iterate<MapScriptLineRow>(
                 where(c(&MapScriptLineRow::scriptId) == scriptId && c(&MapScriptLineRow::section) == "if"),
                 multi_order_by(order_by(&MapScriptLineRow::clause), order_by(&MapScriptLineRow::position)))) {
            // An OR block: its conditions are AND-ed.
            if (mapScriptLineRow.clause != clause) {
                conditionBlocks.emplace_back();
                clause = mapScriptLineRow.clause;
            }
            conditionBlocks.back().push_back(this->scriptLine(mapScriptLineRow));
        }
        return conditionBlocks;
    }

    std::optional<ScriptDetail> StoreScriptReader::scriptDetail(std::int64_t id) const {
        using namespace sqlite_orm;
        const auto mapScriptRow = this->storage.get_pointer<MapScriptRow>(id);
        if (!mapScriptRow) {
            return std::nullopt;
        }
        ScriptDetail scriptDetail;
        scriptDetail.id = mapScriptRow->id;
        scriptDetail.playerId = mapScriptRow->playerId;
        scriptDetail.groupId = mapScriptRow->groupId;
        scriptDetail.kind = mapScriptRow->kind;
        scriptDetail.name = mapScriptRow->name;
        scriptDetail.label = mapScriptRow->label;
        scriptDetail.comment = mapScriptRow->comment;
        scriptDetail.conditionComment = mapScriptRow->conditionComment;
        scriptDetail.actionComment = mapScriptRow->actionComment;
        scriptDetail.active = mapScriptRow->active;
        scriptDetail.oneShot = mapScriptRow->oneShot;
        scriptDetail.easy = mapScriptRow->easy;
        scriptDetail.normal = mapScriptRow->normal;
        scriptDetail.hard = mapScriptRow->hard;
        scriptDetail.subroutine = mapScriptRow->subroutine;
        scriptDetail.delaySeconds = mapScriptRow->delaySeconds;
        scriptDetail.problem = mapScriptRow->problem;
        for (auto& mapScriptHintRow:
             this->storage.iterate<MapScriptHintRow>(where(c(&MapScriptHintRow::scriptId) == id),
                                                     order_by(&MapScriptHintRow::id))) {
            scriptDetail.scriptHints.push_back(ScriptHint{std::move(mapScriptHintRow.topic),
                                                          std::move(mapScriptHintRow.text),
                                                          std::move(mapScriptHintRow.source)});
        }
        if (mapScriptRow->kind == "script") {
            scriptDetail.content =
                ScriptSections{this->conditionBlocks(id), this->scriptLines(id, "then"), this->scriptLines(id, "else")};
        } else {
            GroupMembers groupMembers;
            for (auto& groupedScriptRow: this->storage.iterate<MapScriptRow>(where(c(&MapScriptRow::groupId) == id),
                                                                             order_by(&MapScriptRow::position))) {
                groupMembers.scriptReferences.push_back(ScriptReference{groupedScriptRow.id,
                                                                        std::move(groupedScriptRow.name),
                                                                        std::move(groupedScriptRow.label)});
            }
            scriptDetail.content = std::move(groupMembers);
        }
        return scriptDetail;
    }
}
