// The open map's scripts in the store (storage.h: map_script_players, map_scripts,
// map_script_lines, map_script_parts, map_script_hints), written a step per top-level entry while
// the map opens, and the hints: what the original does with them, checked in its code
// (SidesList::prepareForMP_or_Skirmish, Player::initFromDict, ScriptEngine::update, executeScript,
// callSubroutine, getPlayerFromAsciiString, getTeamNamed, getUnitNamed).

#include "editor_core.h"
#include "map_scripts.h"

#include <algorithm>

namespace end_editor {

    namespace {
        using namespace sqlite_orm;

        // ScriptDialog.cpp's formatScriptLabel.
        std::string scriptLabel(const Script& script) {
            std::string label = script.subroutine ? "[S " : "[ns ";
            label += script.active ? "A " : "na ";
            label += script.oneShot ? "D] [" : "nd] [";
            label += script.easy ? "E " : "";
            label += script.normal ? "N " : "";
            label += script.hard ? "H]" : "]";
            return label + scriptTextToUtf8(script.name);
        }
        std::string groupLabel(const ScriptGroup& group) {
            std::string label = group.subroutine ? "[S " : "[ns ";
            label += group.active ? "A]" : "na]";
            return label + scriptTextToUtf8(group.name);
        }

        const char* statusName(ScriptLineStatus status) {
            switch (status) {
                case ScriptLineStatus::known:
                    return "known";
                case ScriptLineStatus::matchedByName:
                    return "matched_by_name";
                case ScriptLineStatus::unknown:
                    return "unknown";
                case ScriptLineStatus::parameterCount:
                    return "parameter_count";
            }
            return "unknown";
        }

        bool isProblem(const ScriptLine& line) {  // what the game cannot read as the map means it
            return line.status == ScriptLineStatus::unknown || line.status == ScriptLineStatus::parameterCount ||
                   !line.problem.empty();
        }

        int problemsOf(const Script& script) {
            int problems = int(!script.problem.empty()) + int(script.unknown.size());
            for (const auto& clause: script.conditions) {
                problems += int(clause.unknown.size());
                for (const auto& condition: clause.conditions) {
                    problems += isProblem(condition);
                }
            }
            for (const auto* lines: {&script.actions, &script.falseActions}) {
                for (const auto& action: *lines) {
                    problems += isProblem(action);
                }
            }
            return problems;
        }

        void appendLower(std::string& out, std::string_view text) {
            for (const char c: text) {
                out.push_back(c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c);
            }
        }

        std::string dictText(const Dict& dict, std::string_view key) {
            const auto* value = findDictValue(dict, key);
            return value ? std::string(value->text()) : std::string();
        }
        bool dictBool(const Dict& dict, std::string_view key) {
            const auto* value = findDictValue(dict, key);
            const auto* flag = value ? std::get_if<bool>(&value->data) : nullptr;
            return flag && *flag;
        }

        // The special names the engine gives a meaning (Scripts.h, ScriptEngine.cpp).
        struct SpecialName {
            const char* name;
            const char* text;
        };
        constexpr SpecialName specialNames[] = {
            {"<This Player>",
             "<This Player>: the player whose scripts are running, the one this script belongs to "
             "(ScriptEngine::getPlayerFromAsciiString)."},
            {"<Local Player>",
             "<Local Player>: the player at this computer; in a multiplayer game each computer its own."},
            {"<This Player's Enemy>",
             "<This Player's Enemy>: the enemy this player's AI has chosen; when it has none, the first human "
             "player."},
            {"<This Team>",
             "<This Team>: the team the script runs for, when a team's own script (On Create, On Idle, ...) "
             "runs it; otherwise the team a condition names: when that team can exist several times, the "
             "script runs once for each of them, and <This Team> is the one being checked."},
            {"<This Object>",
             "<This Object>: the object the script runs for (a building of an AI's build list that names "
             "it, or the object of a sequential script)."},
            {"ThePlayer",
             "ThePlayer (teamThePlayer): on a Generals' Challenge map the local player (and its team); on "
             "other maps a player of that name."},
            {"teamThePlayer",
             "ThePlayer (teamThePlayer): on a Generals' Challenge map the local player (and its team); on "
             "other maps a player of that name."},
        };

        std::string difficulties(const Script& script) {
            std::string list;
            for (const auto& [on, name]:
                 {std::pair{script.easy, "Easy"}, std::pair{script.normal, "Normal"}, std::pair{script.hard, "Hard"}}) {
                if (on) {
                    list += list.empty() ? name : std::string(", ") + name;
                }
            }
            return list;
        }
    }

    void EditorCore::loadScriptNames(const std::vector<Faction>& factions) {
        this->scriptConditionNames.clear();
        this->scriptActionNames.clear();
        this->factionSides.clear();
        for (const auto& faction: factions) {
            this->factionSides.emplace(faction.name, faction.side);
        }
        // WorldBuilder reads Data\Scripts\Scripts.ini after the engine's templates: its names win.
        this->files.readEach("data/scripts/scripts.ini", [&](const std::string& text) {
            for (auto& name: parseScriptNames(text)) {
                auto& names = name.action ? this->scriptActionNames : this->scriptConditionNames;
                names.insert_or_assign(std::move(name.internalName), std::move(name.uiName));
            }
        });
    }

    void EditorCore::beginMapScripts() {
        auto& opened = *this->opening;
        const auto& map = this->document->map();
        const bool multiplayer = opened.startPositions >= 2;
        opened.scriptPlayers.clear();

        // Map-level hints.
        this->storage->insert(MapScriptHintRow{
            0,
            0,
            0,
            "order",
            "Every frame the game runs each player's scripts: first those outside a group, then those of "
            "each active group that is not a subroutine (ScriptEngine::update). A script runs its actions "
            "(Then) when one OR block of its conditions is true, that is every condition of that block, "
            "and its false actions (Else) when none is."});
        bool othersHaveScripts = false;
        for (std::size_t i = 0; i < map.sides.size() && i < map.scripts.lists.size(); ++i) {
            if (dictText(map.sides[i].player, "playerFaction") != "FactionCivilian" &&
                !map.scripts.lists[i].entries.empty()) {
                othersHaveScripts = true;
            }
        }
        for (const auto& problem: map.scripts.problems) {
            this->storage->insert(MapScriptHintRow{0, 0, 0, "problem", "Could not be read: " + problem + "."});
        }
        for (const auto& unknown: map.scripts.unknown) {
            this->storage->insert(
                MapScriptHintRow{0,
                                 0,
                                 0,
                                 "problem",
                                 "SidesList has a chunk \"" + unknown.name + "\" the engine does not read there."});
        }
        if (map.scripts.lists.size() > map.sides.size()) {
            this->storage->insert(MapScriptHintRow{0,
                                                   0,
                                                   0,
                                                   "problem",
                                                   "The file has " + std::to_string(map.scripts.lists.size()) +
                                                       " script lists for " + std::to_string(map.sides.size()) +
                                                       " players: the game drops the lists past the last player."});
        }
        if (multiplayer) {
            std::string text =
                "In a multiplayer or skirmish game (this map has " + std::to_string(opened.startPositions) +
                " start positions) the game keeps only the players of faction FactionCivilian, with their "
                "scripts, and adds the players of the game (SidesList::prepareForMP_or_Skirmish). Each AI "
                "player gets a copy of the scripts of the first player here whose faction has the AI's side, "
                "its teams, scripts, counters and flags renamed with its start position at the end; the first "
                "human player gets a copy of the FactionCivilian player's scripts (Player::initFromDict). With "
                "two or more teams the game also adds its own victory and defeat scripts "
                "(Data\\Scripts\\MultiplayerScripts.scb).";
            if (!othersHaveScripts) {
                text += " No player here but FactionCivilian ones has scripts, so the AI players get the "
                        "game's standard ones (Data\\Scripts\\SkirmishScripts.scb).";
            }
            this->storage->insert(MapScriptHintRow{0, 0, 0, "multiplayer", text});
        } else {
            this->storage->insert(MapScriptHintRow{
                0,
                0,
                0,
                "mission",
                "This map has no two start positions, so it is played as a mission (a campaign or single "
                "player map): every player keeps its scripts and they run as that player."});
        }

        // The players, with what the game does with their scripts.
        std::set<std::string> sidesTaken;
        for (std::size_t i = 0; i < map.sides.size(); ++i) {
            const auto& player = map.sides[i].player;
            MapScriptPlayerRow row;
            row.side = int(i);
            row.name = dictText(player, "playerName");
            row.label = row.name.empty() ? "(neutral)" : row.name;
            row.displayName = dictText(player, "playerDisplayName");
            row.faction = dictText(player, "playerFaction");
            if (const auto side = this->factionSides.find(row.faction); side != this->factionSides.end()) {
                row.factionSide = side->second;
            }
            row.human = dictBool(player, "playerIsHuman");
            if (i < map.scripts.lists.size()) {
                for (const auto& entry: map.scripts.lists[i].entries) {
                    if (const auto* script = std::get_if<Script>(&entry)) {
                        ++row.scriptCount;
                        row.problemCount += problemsOf(*script);
                    } else if (const auto* group = std::get_if<ScriptGroup>(&entry)) {
                        ++row.groupCount;
                        row.scriptCount += int(group->scripts.size());
                        row.problemCount += int(!group->problem.empty()) + int(group->unknown.size());
                        for (const auto& script: group->scripts) {
                            row.problemCount += problemsOf(script);
                        }
                    } else {
                        ++row.problemCount;
                    }
                }
                row.problemCount += int(!map.scripts.lists[i].problem.empty());
            }
            if (row.name.empty()) {
                row.role = "neutral";
                row.hint = "The neutral player: stored with the name \"\" (WorldBuilder shows \"(neutral)\"); it "
                           "owns what no other player owns.";
                row.hint += multiplayer ? " In a multiplayer or skirmish game the game removes it with its scripts."
                                        : " In a mission its scripts run as the neutral player.";
            } else if (!multiplayer) {
                row.role = "player";
                row.hint = "In a mission its scripts run as this player (<This Player>)";
                row.hint += row.human ? "; it is a human player: the one at the computer." : ".";
            } else if (row.faction == "FactionCivilian") {
                row.role = "civilian";
                row.hint = "Faction FactionCivilian: in a multiplayer or skirmish game the game keeps this player "
                           "with its scripts, and the first human player gets a copy of them: these are the map's "
                           "own rules there.";
            } else if (!row.factionSide.empty() && sidesTaken.insert(row.factionSide).second) {
                row.role = "skirmish";
                row.hint = "In a multiplayer or skirmish game the game removes this player; its scripts are the "
                           "template of every AI player of side " +
                           row.factionSide + ": each gets a copy of them.";
            } else {
                row.role = "unused";
                row.hint = row.factionSide.empty()
                               ? "In a multiplayer or skirmish game the game removes this player; an AI gets "
                                 "these scripts only when this player's faction (\"" +
                                     row.faction + "\") has the AI's side, and it has none the game lets a player play."
                               : "In a multiplayer or skirmish game the game removes this player; the AI players of "
                                 "side " +
                                     row.factionSide +
                                     " get the scripts of the first player of that side above, not these.";
            }
            opened.scriptPlayers.push_back(this->storage->insert(row));
        }
        opened.scriptsBegun = true;
    }

    std::size_t EditorCore::writeMapScriptStep() {
        auto& opened = *this->opening;
        const auto& map = this->document->map();
        if (!opened.scriptsBegun) {
            this->beginMapScripts();
            return 1024;
        }
        // The next list that has an entry left (the store has a player row for each of the first
        // map.sides.size() lists; a list past them belongs to no player, like in the engine).
        const auto lists = std::min(map.scripts.lists.size(), map.sides.size());
        while (opened.nextScriptList < lists &&
               opened.nextScriptEntry >= map.scripts.lists[opened.nextScriptList].entries.size()) {
            ++opened.nextScriptList;
            opened.nextScriptEntry = 0;
            opened.nextGroupPosition = 0;
        }
        if (opened.nextScriptList >= lists) {
            opened.scriptsWritten = true;
            return 0;
        }
        const auto& list = map.scripts.lists[opened.nextScriptList];
        const auto playerId = opened.scriptPlayers[opened.nextScriptList];
        if (opened.nextScriptEntry == 0) {
            // Groups first, then scripts: the scripts' positions start after the groups.
            opened.nextGroupPosition = 0;
            opened.nextScriptPosition = int(std::count_if(list.entries.begin(), list.entries.end(), [](const auto& e) {
                return std::holds_alternative<ScriptGroup>(e);
            }));
        }
        const auto& entry = list.entries[opened.nextScriptEntry++];
        std::size_t bytes = 0;
        if (const auto* script = std::get_if<Script>(&entry)) {
            bytes += this->writeMapScript(*script, playerId, 0, opened.nextScriptPosition++);
        } else if (const auto* group = std::get_if<ScriptGroup>(&entry)) {
            MapScriptRow row;
            row.playerId = playerId;
            row.kind = "group";
            row.position = opened.nextGroupPosition++;
            row.name = scriptTextToUtf8(group->name);
            row.label = groupLabel(*group);
            row.active = group->active;
            row.subroutine = group->subroutine;
            row.scriptCount = int(group->scripts.size());
            row.problemCount = int(!group->problem.empty()) + int(group->unknown.size());
            row.problem = group->problem;
            for (const auto& unknown: group->unknown) {
                row.problem += (row.problem.empty() ? "" : "; ") + std::string("a chunk \"") + unknown.name +
                               "\" the engine does not read";
            }
            appendLower(row.searchText, row.name);
            const auto groupId = this->storage->insert(row);
            if (!group->active) {
                this->storage->insert(MapScriptHintRow{
                    0,
                    0,
                    groupId,
                    "inactive",
                    "Inactive group: none of its scripts run, also not when a Run subroutine script action calls "
                    "the group."});
            }
            if (group->subroutine) {
                this->storage->insert(MapScriptHintRow{
                    0,
                    0,
                    groupId,
                    "subroutine",
                    "Subroutine group: its scripts do not run every frame, only when a Run subroutine script action "
                    "names the group (ScriptEngine::callSubroutine); then those of them that are not subroutines "
                    "themselves run."});
            }
            int position = 0;
            for (const auto& script: group->scripts) {
                bytes += this->writeMapScript(script, playerId, groupId, position++);
            }
        } else {
            const auto& unknown = std::get<UnknownScriptChunk>(entry);
            MapScriptRow row;
            row.playerId = playerId;
            row.kind = "script";
            row.position = opened.nextScriptPosition++;
            row.name = "(" + unknown.name + ")";
            row.label = row.name;
            row.problemCount = 1;
            row.problem = "a chunk \"" + unknown.name + "\" (version " + std::to_string(unknown.version) + ", " +
                          std::to_string(unknown.bytes) + " bytes) the engine does not read in a ScriptList";
            this->storage->insert(row);
        }
        return bytes + 256;
    }

    std::size_t
    EditorCore::writeMapScript(const Script& script, std::int64_t playerId, std::int64_t groupId, int position) {
        MapScriptRow row;
        row.playerId = playerId;
        row.groupId = groupId;
        row.kind = "script";
        row.position = position;
        row.name = scriptTextToUtf8(script.name);
        row.label = scriptLabel(script);
        row.comment = scriptTextToUtf8(script.comment);
        row.conditionComment = scriptTextToUtf8(script.conditionComment);
        row.actionComment = scriptTextToUtf8(script.actionComment);
        row.active = script.active;
        row.oneShot = script.oneShot;
        row.easy = script.easy;
        row.normal = script.normal;
        row.hard = script.hard;
        row.subroutine = script.subroutine;
        row.delaySeconds = script.delaySeconds;
        row.orCount = int(script.conditions.size());
        for (const auto& clause: script.conditions) {
            row.conditionCount += int(clause.conditions.size());
        }
        row.actionCount = int(script.actions.size());
        row.falseActionCount = int(script.falseActions.size());
        row.problemCount = problemsOf(script);
        row.problem = script.problem;
        for (const auto& unknown: script.unknown) {
            row.problem += (row.problem.empty() ? "" : "; ") + std::string("a chunk \"") + unknown.name +
                           "\" the engine does not read in a Script";
        }
        appendLower(row.searchText, row.name);
        row.searchText += '\n';
        appendLower(row.searchText, row.comment);
        const auto scriptId = this->storage->insert(row);
        std::size_t bytes = row.name.size() + row.comment.size() + 200;

        // The lines and their parts; one statement for the parts.
        auto insertPart = this->storage->prepare(
            insert(into<MapScriptPartRow>(),
                   columns(&MapScriptPartRow::lineId,
                           &MapScriptPartRow::position,
                           &MapScriptPartRow::value,
                           &MapScriptPartRow::text,
                           &MapScriptPartRow::parameterType,
                           &MapScriptPartRow::raw),
                   values(std::make_tuple(std::int64_t(0), 0, false, std::string(), std::string(), std::string()))));
        std::set<std::string_view> specialTexts;  // the hints for the special names it uses, once each
        const auto writeLine =
            [&](const ScriptLine& line, ScriptLineKind kind, const char* section, int clause, int at) {
                MapScriptLineRow lineRow;
                lineRow.scriptId = scriptId;
                lineRow.section = section;
                lineRow.clause = clause;
                lineRow.position = at;
                lineRow.type = line.type;
                const auto* t = line.scriptTemplate(kind);
                lineRow.internalName = t ? std::string(t->internalName) : scriptTextToUtf8(line.storedName);
                if (t) {
                    const auto& names =
                        kind == ScriptLineKind::condition ? this->scriptConditionNames : this->scriptActionNames;
                    const auto name = names.find(t->internalName);
                    lineRow.templateName = name != names.end() ? name->second : std::string(t->uiName);
                }
                lineRow.status = statusName(line.status);
                switch (line.status) {
                    case ScriptLineStatus::known:
                        break;
                    case ScriptLineStatus::matchedByName:
                        lineRow.note = "Stored as type " + std::to_string(line.type) + " with the name " +
                                       line.storedName + ": the game uses the template of that name (type " +
                                       std::to_string(line.templateIndex) + "), like here.";
                        break;
                    case ScriptLineStatus::unknown:
                        lineRow.note =
                            kind == ScriptLineKind::condition
                                ? "No template has this type or name: the game reads this condition as False."
                                : "No template has this type or name: the game reads this action as a Null "
                                  "operation.";
                        break;
                    case ScriptLineStatus::parameterCount:
                        lineRow.note =
                            "It has " + std::to_string(line.parameters.size()) + " parameters, the template " +
                            std::to_string(t ? t->parameterCount : 0) + ": the game reads this " +
                            (kind == ScriptLineKind::condition ? "condition as False." : "action as a Null operation.");
                        break;
                }
                if (!line.repair.empty()) {
                    lineRow.note = line.repair + (lineRow.note.empty() ? "" : " ") + lineRow.note;
                }
                if (!line.problem.empty()) {
                    lineRow.note += (lineRow.note.empty() ? "" : " ") + std::string("Could not be read to its end: ") +
                                    line.problem + ".";
                }
                lineRow.text = scriptLineText(line, kind);
                const auto lineId = this->storage->insert(lineRow);
                bytes += lineRow.text.size() * 3 + 100;
                row.searchText += '\n';
                appendLower(row.searchText, lineRow.text);
                int part = 0;
                forEachScriptTextPart(line, kind, [&](std::string_view text, const ScriptParameter* parameter) {
                    get<0>(insertPart) = lineId;
                    get<1>(insertPart) = part++;
                    get<2>(insertPart) = parameter != nullptr;
                    get<3>(insertPart) = std::string(text);
                    if (parameter) {
                        const auto typeName = scriptParameterTypeName(parameter->type);
                        get<4>(insertPart) = typeName.empty() ? std::to_string(parameter->type) : std::string(typeName);
                        if (const auto* plain = std::get_if<ScriptParameter::Plain>(&parameter->value)) {
                            get<5>(insertPart) =
                                plain->text.empty() ? std::to_string(plain->integer) : scriptTextToUtf8(plain->text);
                            for (const auto& special: specialNames) {
                                if (plain->text == special.name) {
                                    specialTexts.insert(special.text);
                                }
                            }
                        } else {
                            get<5>(insertPart) = std::string(text);
                        }
                    } else {
                        get<4>(insertPart) = std::string();
                        get<5>(insertPart) = std::string();
                    }
                    this->storage->execute(insertPart);
                });
            };
        int clause = 0;
        for (const auto& orClause: script.conditions) {
            int at = 0;
            for (const auto& condition: orClause.conditions) {
                writeLine(condition, ScriptLineKind::condition, "if", clause, at++);
            }
            ++clause;
        }
        int at = 0;
        for (const auto& action: script.actions) {
            writeLine(action, ScriptLineKind::action, "then", 0, at++);
        }
        at = 0;
        for (const auto& action: script.falseActions) {
            writeLine(action, ScriptLineKind::action, "else", 0, at++);
        }
        this->storage->update_all(set(c(&MapScriptRow::searchText) = row.searchText),
                                  where(c(&MapScriptRow::id) == scriptId));

        // What its flags mean.
        const auto hint = [&](const char* topic, std::string text) {
            this->storage->insert(MapScriptHintRow{0, 0, scriptId, topic, std::move(text)});
        };
        if (!script.active) {
            hint("inactive", "Inactive: it does not run until an Enable Script action enables it.");
        }
        if (script.subroutine) {
            hint("subroutine",
                 "Subroutine: it does not run every frame, only when a Run subroutine script action calls it "
                 "(ScriptEngine::callSubroutine).");
        }
        if (script.oneShot) {
            hint("one_shot",
                 "Deactivate upon success: once its conditions are true (and its actions have run), it becomes "
                 "inactive.");
        }
        if (script.delaySeconds > 0) {
            hint("delay",
                 "Evaluate every " + std::to_string(script.delaySeconds) +
                     " seconds: its conditions are checked that often (the first time within 2 seconds of the "
                     "start), not every frame.");
        }
        if (!(script.easy && script.normal && script.hard)) {
            const auto list = difficulties(script);
            hint("difficulty",
                 list.empty() ? std::string("No difficulty is checked: the game never runs it.")
                              : "Runs only at " + list +
                                    ": the game's difficulty in a mission, an AI player's own in a skirmish "
                                    "(ScriptEngine::executeScript).");
        }
        if (row.conditionCount == 0) {
            hint("no_conditions",
                 "No conditions: the game takes that as false (ScriptEngine::evaluateConditions): its actions "
                 "(Then) never run, its false actions (Else) run whenever it is evaluated.");
        }
        for (const auto text: specialTexts) {
            hint("special", std::string(text));
        }
        return bytes + row.searchText.size();
    }

    // GET /map/scripts: the tree without the lines.
    void EditorCore::writeScripts(JsonWriter& json, const std::string& search) {
        std::string needle;
        appendLower(needle, search);
        const auto writeHints = [&](std::int64_t playerId, std::int64_t scriptId) {
            json.key("hints").beginArray();
            for (const auto& hint: this->storage->iterate<MapScriptHintRow>(
                     where(c(&MapScriptHintRow::playerId) == playerId && c(&MapScriptHintRow::scriptId) == scriptId),
                     order_by(&MapScriptHintRow::id))) {
                json.beginObject().field("topic", hint.topic).field("text", hint.text).endObject();
            }
            json.endArray();
        };
        const auto writeScript = [&](const MapScriptRow& row) {
            json.beginObject()
                .field("id", row.id)
                .field("kind", row.kind)
                .field("name", row.name)
                .field("label", row.label)
                .field("active", row.active)
                .field("subroutine", row.subroutine);
            if (row.kind == "script") {
                json.field("one_shot", row.oneShot)
                    .field("easy", row.easy)
                    .field("normal", row.normal)
                    .field("hard", row.hard)
                    .field("delay_seconds", row.delaySeconds)
                    .field("conditions", row.conditionCount)
                    .field("or_blocks", row.orCount)
                    .field("actions", row.actionCount)
                    .field("false_actions", row.falseActionCount);
            }
            json.field("problems", row.problemCount);
        };
        const auto matches = [&](const MapScriptRow& row) {
            return needle.empty() || row.searchText.find(needle) != std::string::npos;
        };
        json.beginObject();
        writeHints(0, 0);
        json.key("players").beginArray();
        for (const auto& player: this->storage->iterate<MapScriptPlayerRow>(order_by(&MapScriptPlayerRow::id))) {
            json.beginObject()
                .field("id", player.id)
                .field("side", player.side)
                .field("name", player.name)
                .field("label", player.label)
                .field("display_name", player.displayName)
                .field("faction", player.faction)
                .field("faction_side", player.factionSide)
                .field("human", player.human)
                .field("role", player.role)
                .field("hint", player.hint)
                .field("groups", player.groupCount)
                .field("scripts", player.scriptCount)
                .field("problems", player.problemCount);
            json.key("items").beginArray();
            for (const auto& row: this->storage->iterate<MapScriptRow>(
                     where(c(&MapScriptRow::playerId) == player.id && c(&MapScriptRow::groupId) == 0),
                     order_by(&MapScriptRow::position))) {
                if (row.kind != "group") {
                    if (matches(row)) {
                        writeScript(row);
                        json.endObject();
                    }
                    continue;
                }
                bool open = false;
                if (matches(row)) {
                    writeScript(row);
                    json.key("scripts").beginArray();
                    open = true;
                }
                for (const auto& script:
                     this->storage->iterate<MapScriptRow>(where(c(&MapScriptRow::groupId) == row.id),
                                                          order_by(&MapScriptRow::position))) {
                    if (!matches(script) && !(open && needle.empty())) {
                        continue;
                    }
                    if (!open) {
                        writeScript(row);
                        json.key("scripts").beginArray();
                        open = true;
                    }
                    writeScript(script);
                    json.endObject();
                }
                if (open) {
                    json.endArray().endObject();
                }
            }
            json.endArray().endObject();
        }
        json.endArray().endObject();
    }

    // GET /map/scripts/<id>: one script (or group) with its sentences.
    bool EditorCore::writeScriptDetail(JsonWriter& json, std::int64_t id) {
        const auto row = this->storage->get_pointer<MapScriptRow>(id);
        if (!row) {
            return false;
        }
        json.beginObject()
            .field("id", row->id)
            .field("player_id", row->playerId)
            .field("group_id", row->groupId)
            .field("kind", row->kind)
            .field("name", row->name)
            .field("label", row->label)
            .field("comment", row->comment)
            .field("condition_comment", row->conditionComment)
            .field("action_comment", row->actionComment)
            .field("active", row->active)
            .field("one_shot", row->oneShot)
            .field("easy", row->easy)
            .field("normal", row->normal)
            .field("hard", row->hard)
            .field("subroutine", row->subroutine)
            .field("delay_seconds", row->delaySeconds)
            .field("problem", row->problem);
        json.key("hints").beginArray();
        for (const auto& hint: this->storage->iterate<MapScriptHintRow>(where(c(&MapScriptHintRow::scriptId) == id),
                                                                        order_by(&MapScriptHintRow::id))) {
            json.beginObject().field("topic", hint.topic).field("text", hint.text).endObject();
        }
        json.endArray();
        const auto writeLines = [&](const char* section) {
            int clause = -1;
            for (const auto& line: this->storage->iterate<MapScriptLineRow>(
                     where(c(&MapScriptLineRow::scriptId) == id && c(&MapScriptLineRow::section) == section),
                     multi_order_by(order_by(&MapScriptLineRow::clause), order_by(&MapScriptLineRow::position)))) {
                if (std::string_view(section) == "if" && line.clause != clause) {
                    if (clause >= 0) {
                        json.endArray();
                    }
                    json.beginArray();  // an OR block: its conditions are AND-ed
                    clause = line.clause;
                }
                json.beginObject()
                    .field("type", line.type)
                    .field("internal_name", line.internalName)
                    .field("template_name", line.templateName)
                    .field("status", line.status)
                    .field("note", line.note)
                    .field("text", line.text);
                json.key("parts").beginArray();
                for (const auto& part:
                     this->storage->iterate<MapScriptPartRow>(where(c(&MapScriptPartRow::lineId) == line.id),
                                                              order_by(&MapScriptPartRow::position))) {
                    json.beginObject().field("text", part.text).field("value", part.value);
                    if (part.value) {
                        json.field("parameter_type", part.parameterType).field("raw", part.raw);
                    }
                    json.endObject();
                }
                json.endArray().endObject();
            }
            if (clause >= 0) {
                json.endArray();
            }
        };
        if (row->kind == "script") {
            json.key("if").beginArray();
            writeLines("if");
            json.endArray().key("then").beginArray();
            writeLines("then");
            json.endArray().key("else").beginArray();
            writeLines("else");
            json.endArray();
        } else {
            json.key("scripts").beginArray();
            for (const auto& script: this->storage->iterate<MapScriptRow>(where(c(&MapScriptRow::groupId) == id),
                                                                          order_by(&MapScriptRow::position))) {
                json.beginObject()
                    .field("id", script.id)
                    .field("name", script.name)
                    .field("label", script.label)
                    .endObject();
            }
            json.endArray();
        }
        json.endObject();
        return true;
    }
}
