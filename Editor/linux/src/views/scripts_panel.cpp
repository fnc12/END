#include "views/scripts_panel.h"

#include <glibmm/markup.h>
#include <gtkmm/button.h>
#include <gtkmm/flowbox.h>
#include <gtkmm/listboxrow.h>

#include <algorithm>
#include <cctype>

namespace end_editor::client {

    namespace {
        std::string lower(std::string_view text) {
            std::string result(text);
            std::transform(result.begin(), result.end(), result.begin(), [](unsigned char character) {
                return char(std::tolower(character));
            });
            return result;
        }

        std::string roleTitle(std::string_view role) {
            if (role == "neutral") {
                return "neutral";
            }
            if (role == "civilian") {
                return "map rules";
            }
            if (role == "skirmish") {
                return "AI template";
            }
            if (role == "unused") {
                return "not used in MP";
            }
            return "";
        }

        // "No scripts", "scripts: 3", "scripts: 12, groups: 2" (the same as the other clients).
        std::string countText(int scripts, int groups) {
            if (scripts == 0 && groups == 0) {
                return "No scripts";
            }
            const std::string count = "scripts: " + std::to_string(scripts);
            return groups == 0 ? count : count + ", groups: " + std::to_string(groups);
        }

        Gtk::Label& badge(std::string_view text, std::string_view tooltip = {}) {
            auto* label = Gtk::make_managed<Gtk::Label>(std::string(text));
            label->add_css_class("script-badge");
            label->set_valign(Gtk::Align::CENTER);
            if (!tooltip.empty()) {
                label->set_tooltip_text(std::string(tooltip));
            }
            return *label;
        }

        Gtk::Label& chip(std::string_view text) {
            auto* label = Gtk::make_managed<Gtk::Label>(std::string(text));
            label->add_css_class("script-chip");
            return *label;
        }
    }

    ScriptsPanel::ScriptsPanel(EditorModel& editorModel) :
        Gtk::Paned(Gtk::Orientation::HORIZONTAL), editorModel(editorModel) {
        this->set_name("scripts");
        this->left.set_margin(6);
        // A map without scripts: "This map has no scripts." and what that means in play, where the search field
        // would be (nothing to search).
        this->empty.add_css_class("script-hints");
        this->empty.set_name("scripts.empty");
        this->left.append(this->empty);
        this->searchEntry.set_placeholder_text("Search scripts: names, comments, conditions, actions");
        this->searchEntry.set_tooltip_text("Search scripts: names, comments, conditions, actions");
        this->searchEntry.set_name("scripts.search");
        this->searchEntry.signal_search_changed().connect(sigc::mem_fun(*this, &ScriptsPanel::fillTree));
        this->left.append(this->searchEntry);
        this->found.set_name("scripts.found");
        this->found.set_xalign(0);
        this->found.add_css_class("dim-label");
        this->found.add_css_class("caption");
        this->left.append(this->found);
        this->rows.set_name("scripts.tree");
        this->rows.signal_row_selected().connect([this](Gtk::ListBoxRow* row) {
            if (this->filling) {
                return;
            }
            this->selected = row ? std::string(row->get_name()) : "";
            this->showSelection();
        });
        this->rows.signal_row_activated().connect([this](Gtk::ListBoxRow* row) {
            // Enter or a double click opens or closes a player or a group.
            const std::string name = row->get_name();
            const auto key = name.substr(std::string("scripts.").size());
            if (!this->expanded.erase(key)) {
                this->expanded.insert(key);
            }
            this->fillTree();
        });
        this->treeScroll.set_child(this->rows);
        this->treeScroll.set_vexpand(true);
        this->left.append(this->treeScroll);
        this->left.set_size_request(300, -1);
        this->set_start_child(this->left);
        this->set_resize_start_child(false);
        this->set_shrink_start_child(false);
        this->set_position(380);
        this->detail.set_margin(16);
        this->detailScroll.set_child(this->detail);
        this->detailScroll.set_name("scripts.detail");
        this->detailScroll.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
        this->set_end_child(this->detailScroll);
        this->set_shrink_end_child(false);
        this->refresh(ChangeSet{Change::map});
    }

    Gtk::SearchEntry& ScriptsPanel::search() {
        return this->searchEntry;
    }

    Gtk::ListBox& ScriptsPanel::tree() {
        return this->rows;
    }

    std::string ScriptsPanel::paneNote() const {
        if (this->editorModel.mapState != "ready") {
            return "";
        }
        return "scripts: " + std::to_string(this->editorModel.mapScripts.scriptCount()) + ", read-only";
    }

    std::string ScriptsPanel::needle() const {
        std::string text = this->searchEntry.get_text();
        const auto first = text.find_first_not_of(' ');
        const auto last = text.find_last_not_of(' ');
        return first == std::string::npos ? "" : lower(text.substr(first, last - first + 1));
    }

    void ScriptsPanel::refresh(const ChangeSet& changeSet) {
        if (!changeSet.has(Change::map) || this->shownMapKey == this->editorModel.mapScene.key) {
            return;
        }
        this->shownMapKey = this->editorModel.mapScene.key;
        this->expanded.clear();
        this->selected.clear();
        const auto& scripts = this->editorModel.mapScripts;
        while (auto* child = this->empty.get_first_child()) {
            this->empty.remove(*child);
        }
        for (const auto& hint: scripts.hints) {
            if (hint.topic != "empty" && hint.topic != "empty_play") {
                continue;
            }
            const bool headline = hint.topic == "empty";
            auto* text = Gtk::make_managed<Gtk::Label>(hint.text);
            text->set_wrap(true);
            text->set_xalign(0);
            text->add_css_class(headline ? "title-4" : "dim-label");
            if (!hint.source.empty()) {
                text->set_tooltip_text("In the game's code: " + hint.source);
            }
            text->set_name(headline ? "scripts.empty.headline" : "scripts.empty.meaning");
            this->empty.append(*text);
        }
        this->empty.set_visible(scripts.isEmpty());
        // Without scripts there is nothing to search.
        if (scripts.isEmpty()) {
            this->searchEntry.set_text("");
        }
        this->searchEntry.set_visible(!scripts.isEmpty());
        this->fillTree();
    }

    void ScriptsPanel::fillTree() {
        const auto& scripts = this->editorModel.mapScripts;
        const auto needle = this->needle();
        const bool searching = !needle.empty();
        std::set<std::int64_t> hits;
        if (searching) {
            for (const auto& node: scripts.nodes) {
                if (node.kind != "group" && node.searchText.find(needle) != std::string::npos) {
                    hits.insert(node.id);
                }
            }
        }
        const auto shown = [&](const MapScriptRow& node) {
            if (!searching) {
                return true;
            }
            if (hits.contains(node.id)) {
                return true;
            }
            return node.kind == "group" &&
                   std::any_of(scripts.nodes.begin(), scripts.nodes.end(), [&](const MapScriptRow& other) {
                       return other.groupId == node.id && hits.contains(other.id);
                   });
        };
        this->found.set_text(searching ? "scripts found: " + std::to_string(hits.size()) : "");
        this->found.set_visible(searching);
        this->filling = true;
        while (auto* child = this->rows.get_first_child()) {
            this->rows.remove(*child);
        }
        Gtk::ListBoxRow* selectedRow = nullptr;
        const auto addRow = [&](Gtk::Widget& content,
                                const std::string& key,
                                int depth,
                                bool expandable,
                                bool open,
                                std::string_view tooltip) {
            auto* box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
            box->set_margin_start(depth * 18);
            box->set_margin_top(2);
            box->set_margin_bottom(2);
            if (expandable) {
                auto* toggle = Gtk::make_managed<Gtk::Button>(open ? "▾" : "▸");
                toggle->add_css_class("flat");
                toggle->set_valign(Gtk::Align::CENTER);
                toggle->signal_clicked().connect([this, key] {
                    if (!this->expanded.erase(key)) {
                        this->expanded.insert(key);
                    }
                    this->fillTree();
                });
                box->append(*toggle);
            } else {
                auto* spacer = Gtk::make_managed<Gtk::Box>();
                spacer->set_size_request(30, -1);
                box->append(*spacer);
            }
            box->append(content);
            auto* row = Gtk::make_managed<Gtk::ListBoxRow>();
            row->set_child(*box);
            row->set_name("scripts." + key);
            if (!tooltip.empty()) {
                row->set_tooltip_text(std::string(tooltip));
            }
            this->rows.append(*row);
            if ("scripts." + key == this->selected) {
                selectedRow = row;
            }
        };
        for (const auto& player: scripts.players) {
            std::vector<const MapScriptRow*> mine;
            for (const auto& node: scripts.nodes) {
                if (node.playerId == player.id && shown(node)) {
                    mine.push_back(&node);
                }
            }
            if (searching && mine.empty()) {
                continue;
            }
            const std::string playerKey = "player." + std::to_string(player.id);
            const bool playerOpen = searching || this->expanded.contains(playerKey);
            // The player: its label, faction and counts, its role, its problems.
            auto* header = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
            auto* text = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
            auto* name = Gtk::make_managed<Gtk::Label>(player.label);
            name->add_css_class("heading");
            name->set_xalign(0);
            text->append(*name);
            std::string summary = player.faction.empty() ? "" : player.faction + " · ";
            summary += player.scriptCount == 0 ? "no scripts" : "scripts: " + std::to_string(player.scriptCount);
            if (player.groupCount > 0) {
                summary += " · groups: " + std::to_string(player.groupCount);
            }
            auto* counts = Gtk::make_managed<Gtk::Label>(summary);
            counts->set_xalign(0);
            counts->add_css_class("caption");
            counts->add_css_class("dim-label");
            text->append(*counts);
            header->append(*text);
            if (const auto role = roleTitle(player.role); !role.empty()) {
                header->append(badge(role));
            }
            if (player.problemCount > 0) {
                header->append(badge("⚠ " + std::to_string(player.problemCount)));
            }
            addRow(*header, playerKey, 0, !mine.empty(), playerOpen, player.hint);
            if (!playerOpen) {
                continue;
            }
            for (const auto* node: mine) {
                if (node->groupId != 0) {
                    continue;
                }
                const std::string nodeKey = "node." + std::to_string(node->id);
                const bool group = node->kind == "group";
                const bool groupOpen = searching || this->expanded.contains(nodeKey);
                const bool hasScripts =
                    group && std::any_of(mine.begin(), mine.end(), [node](const MapScriptRow* other) {
                        return other->groupId == node->id;
                    });
                addRow(this->nodeHeader(*node), nodeKey, 1, hasScripts, groupOpen, node->label);
                if (!group || !groupOpen) {
                    continue;
                }
                for (const auto* script: mine) {
                    if (script->groupId == node->id) {
                        addRow(this->nodeHeader(*script),
                               "node." + std::to_string(script->id),
                               2,
                               false,
                               false,
                               script->label);
                    }
                }
            }
        }
        if (selectedRow) {
            this->rows.select_row(*selectedRow);
        } else {
            this->selected.clear();
        }
        this->filling = false;
        this->showSelection();
    }

    bool ScriptsPanel::selectScript(std::string_view name) {
        const auto wanted = lower(name);
        for (const auto& node: this->editorModel.mapScripts.nodes) {
            if (node.kind == "group" || lower(node.name).find(wanted) == std::string::npos) {
                continue;
            }
            this->expanded.insert("player." + std::to_string(node.playerId));
            if (node.groupId != 0) {
                this->expanded.insert("node." + std::to_string(node.groupId));
            }
            this->selected = "scripts.node." + std::to_string(node.id);
            this->fillTree();
            return true;
        }
        return false;
    }

    Gtk::Widget& ScriptsPanel::nodeHeader(const MapScriptRow& node) {
        auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        const bool group = node.kind == "group";
        auto* name = Gtk::make_managed<Gtk::Label>();
        const std::string text = (group ? "▤ " : "") + (node.name.empty() ? std::string("(no name)") : node.name);
        if (node.active) {
            name->set_text(text);
        } else {
            name->set_markup("<s>" + Glib::Markup::escape_text(text) + "</s>");
            name->add_css_class("dim-label");
        }
        name->set_xalign(0);
        name->set_ellipsize(Pango::EllipsizeMode::END);
        row->append(*name);
        if (node.subroutine) {
            row->append(badge("S", "Subroutine: runs only when called"));
        }
        if (group) {
            row->append(badge(std::to_string(node.scriptCount)));
        } else {
            if (node.oneShot) {
                row->append(badge("D", "Deactivate upon success"));
            }
            if (!(node.easy && node.normal && node.hard)) {
                row->append(badge(std::string(node.easy ? "E" : "") + (node.normal ? "N" : "") + (node.hard ? "H" : ""),
                                  "Runs only at these difficulties"));
            }
            if (node.delaySeconds > 0) {
                row->append(badge(std::to_string(node.delaySeconds) + "s",
                                  "Evaluated every " + std::to_string(node.delaySeconds) + " seconds"));
            }
        }
        if (node.problemCount > 0) {
            row->append(badge("⚠ " + std::to_string(node.problemCount)));
        }
        return *row;
    }

    Gtk::Label& ScriptsPanel::wrapped(std::string_view text, std::string_view cssClass) {
        auto* label = Gtk::make_managed<Gtk::Label>(std::string(text));
        label->set_wrap(true);
        label->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
        label->set_xalign(0);
        label->set_selectable(true);
        if (!cssClass.empty()) {
            label->add_css_class(std::string(cssClass));
        }
        this->detail.append(*label);
        return *label;
    }

    void ScriptsPanel::showSelection() {
        while (auto* child = this->detail.get_first_child()) {
            this->detail.remove(*child);
        }
        const auto& scripts = this->editorModel.mapScripts;
        if (this->selected.starts_with("scripts.player.")) {
            const auto id = std::stoll(this->selected.substr(std::string("scripts.player.").size()));
            for (const auto& player: scripts.players) {
                if (player.id == id) {
                    this->showPlayer(player);
                    return;
                }
            }
        } else if (this->selected.starts_with("scripts.node.")) {
            const auto id = std::stoll(this->selected.substr(std::string("scripts.node.").size()));
            for (const auto& node: scripts.nodes) {
                if (node.id == id) {
                    const auto scriptDetail = this->editorModel.scriptDetail(id);
                    if (node.kind == "group") {
                        this->showGroup(node, scriptDetail);
                    } else {
                        this->showScript(node, scriptDetail);
                    }
                    return;
                }
            }
        }
        this->showOverview();
    }

    void ScriptsPanel::showOverview() {
        const auto& scripts = this->editorModel.mapScripts;
        auto& title = this->wrapped("Scripts", "title-2");
        title.set_name("scripts.detail.name");
        const auto groups = int(scripts.nodes.size()) - scripts.scriptCount();
        const auto withScripts =
            std::count_if(scripts.players.begin(), scripts.players.end(), [](const MapScriptPlayerRow& player) {
                return player.scriptCount > 0;
            });
        if (scripts.isEmpty()) {
            this->wrapped("Select a player to see what the game does with it.", "dim-label");
        } else {
            this->wrapped("scripts: " + std::to_string(scripts.scriptCount()) + ", groups: " + std::to_string(groups) +
                              ", players with scripts: " + std::to_string(withScripts) + " of " +
                              std::to_string(scripts.players.size()) + ". Select a player, a group or a script.",
                          "dim-label");
        }
        this->addHints(scripts.hints);
    }

    void ScriptsPanel::addHints(const std::vector<MapScriptHintRow>& hints) {
        auto* box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
        box->add_css_class("script-hints");
        box->set_name("scripts.hints");
        bool any = false;
        for (const auto& hint: hints) {
            if (hint.text.empty() || hint.topic == "empty" || hint.topic == "empty_play") {
                continue;
            }
            any = true;
            auto* text = Gtk::make_managed<Gtk::Label>((hint.topic == "problem" ? "⚠ " : "ℹ ") + hint.text);
            text->set_wrap(true);
            text->set_xalign(0);
            text->set_selectable(true);
            if (!hint.source.empty()) {
                text->set_tooltip_text("In the game's code: " + hint.source);
            }
            box->append(*text);
        }
        if (any) {
            this->detail.append(*box);
        }
    }

    void ScriptsPanel::showPlayer(const MapScriptPlayerRow& player) {
        auto& title = this->wrapped(player.label, "title-2");
        title.set_name("scripts.detail.name");
        const auto field = [this](std::string_view label, std::string_view value) {
            auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
            auto* name = Gtk::make_managed<Gtk::Label>(std::string(label));
            name->set_size_request(140, -1);
            name->set_xalign(0);
            name->add_css_class("dim-label");
            row->append(*name);
            auto* text = Gtk::make_managed<Gtk::Label>(std::string(value));
            text->set_xalign(0);
            text->set_selectable(true);
            row->append(*text);
            this->detail.append(*row);
            return text;
        };
        field("Name in the file", player.name.empty() ? "\"\"" : player.name);
        field("Display name", player.displayName);
        field("Faction",
              player.faction.empty()
                  ? "-"
                  : player.faction + (player.factionSide.empty() ? "" : " (side " + player.factionSide + ")"));
        field("Human", player.human ? "yes" : "no");
        field("Scripts", countText(player.scriptCount, player.groupCount))->set_name("scripts.detail.count");
        this->addHints({MapScriptHintRow{0, player.id, 0, player.role, player.hint, player.hintSource}});
    }

    void ScriptsPanel::showGroup(const MapScriptRow& group, const ScriptDetail& scriptDetail) {
        auto& title = this->wrapped(group.name, "title-2");
        title.set_name("scripts.detail.name");
        this->wrapped("WorldBuilder: " + group.label, "dim-label");
        auto* flags = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        flags->append(chip(group.active ? "Active" : "Inactive"));
        if (group.subroutine) {
            flags->append(chip("Subroutine"));
        }
        std::vector<const MapScriptRow*> scripts;
        for (const auto& node: this->editorModel.mapScripts.nodes) {
            if (node.groupId == group.id) {
                scripts.push_back(&node);
            }
        }
        auto* count = Gtk::make_managed<Gtk::Label>("scripts: " + std::to_string(scripts.size()));
        count->add_css_class("dim-label");
        flags->append(*count);
        this->detail.append(*flags);
        if (!group.problem.empty()) {
            this->wrapped(group.problem, "warning");
        }
        this->addHints(scriptDetail.hints);
        for (const auto* script: scripts) {
            this->detail.append(this->nodeHeader(*script));
        }
    }

    void ScriptsPanel::section(std::string_view title, std::string_view comment) {
        auto& heading = this->wrapped(title, "title-4");
        heading.set_margin_top(10);
        heading.set_name("scripts.section." + lower(title));
        if (!comment.empty()) {
            this->wrapped(comment, "dim-label");
        }
    }

    Gtk::Widget& ScriptsPanel::line(const ScriptLine& scriptLine, std::string_view joiner) {
        const auto needle = this->needle();
        // The sentence: the parameters' values in the accent color, what the search finds marked.
        std::string markup;
        for (const auto& part: scriptLine.parts) {
            auto escaped = Glib::Markup::escape_text(part.text);
            const bool hit = !needle.empty() && lower(part.text).find(needle) != std::string::npos;
            if (part.value) {
                escaped = "<span foreground=\"#3584e4\" weight=\"bold\">" + escaped + "</span>";
            }
            if (hit) {
                escaped = "<span background=\"#ffe00060\">" + escaped + "</span>";
            }
            markup += escaped;
        }
        if (scriptLine.parts.empty()) {
            markup = Glib::Markup::escape_text(scriptLine.mapScriptLineRow.text);
        }
        auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        row->set_margin_top(2);
        row->set_margin_bottom(4);
        if (!joiner.empty()) {
            auto* joinerLabel = Gtk::make_managed<Gtk::Label>(std::string(joiner));
            joinerLabel->add_css_class("script-joiner");
            joinerLabel->set_size_request(34, -1);
            joinerLabel->set_valign(Gtk::Align::START);
            row->append(*joinerLabel);
        }
        auto* text = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 1);
        auto* sentence = Gtk::make_managed<Gtk::Label>();
        sentence->set_markup(markup);
        sentence->set_wrap(true);
        sentence->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
        sentence->set_xalign(0);
        sentence->set_selectable(true);
        sentence->set_name("scripts.line." + std::to_string(scriptLine.mapScriptLineRow.id));
        text->append(*sentence);
        const auto& lineRow = scriptLine.mapScriptLineRow;
        auto* source = Gtk::make_managed<Gtk::Label>(lineRow.templateName.empty()
                                                         ? lineRow.internalName
                                                         : lineRow.templateName + "  ·  " + lineRow.internalName);
        source->set_xalign(0);
        source->add_css_class("caption");
        source->add_css_class("dim-label");
        text->append(*source);
        if (!lineRow.note.empty()) {
            const bool fine = lineRow.status == "known" || lineRow.status == "matched_by_name";
            auto* note = Gtk::make_managed<Gtk::Label>((fine ? "ℹ " : "⚠ ") + lineRow.note);
            note->set_wrap(true);
            note->set_xalign(0);
            note->add_css_class("caption");
            note->add_css_class(fine ? "dim-label" : "warning");
            text->append(*note);
        }
        text->set_hexpand(true);
        row->append(*text);
        return *row;
    }

    void ScriptsPanel::showScript(const MapScriptRow& script, const ScriptDetail& scriptDetail) {
        auto& title = this->wrapped(script.name.empty() ? "(no name)" : script.name, "title-2");
        title.set_name("scripts.detail.name");
        this->wrapped("WorldBuilder: " + script.label, "dim-label");
        if (!script.comment.empty()) {
            this->wrapped(script.comment).set_name("scripts.detail.comment");
        }
        auto* flags = Gtk::make_managed<Gtk::FlowBox>();
        flags->set_selection_mode(Gtk::SelectionMode::NONE);
        flags->set_max_children_per_line(8);
        flags->set_name("scripts.detail.flags");
        flags->append(chip(script.active ? "Active" : "Inactive"));
        if (script.subroutine) {
            flags->append(chip("Subroutine"));
        }
        if (script.oneShot) {
            flags->append(chip("Deactivate upon success"));
        }
        flags->append(chip(std::string("Easy ") + (script.easy ? "✓" : "-") + "  Normal " +
                           (script.normal ? "✓" : "-") + "  Hard " + (script.hard ? "✓" : "-")));
        flags->append(chip(script.delaySeconds > 0 ? "Evaluate every " + std::to_string(script.delaySeconds) + " s"
                                                   : std::string("Evaluate every frame")));
        this->detail.append(*flags);
        if (!script.problem.empty()) {
            this->wrapped("⚠ " + script.problem, "warning");
        }
        this->addHints(scriptDetail.hints);
        this->section("If", script.conditionComment);
        std::vector<int> clauses;
        for (const auto& scriptLine: scriptDetail.lines) {
            const auto& row = scriptLine.mapScriptLineRow;
            if (row.section == "if" && std::find(clauses.begin(), clauses.end(), row.clause) == clauses.end()) {
                clauses.push_back(row.clause);
            }
        }
        std::sort(clauses.begin(), clauses.end());
        if (clauses.empty()) {
            this->wrapped("No conditions", "dim-label").set_margin_start(16);
        }
        for (std::size_t index = 0; index < clauses.size(); ++index) {
            if (index > 0) {
                auto* orLabel = Gtk::make_managed<Gtk::Label>("OR");
                orLabel->add_css_class("script-joiner");
                orLabel->set_xalign(0);
                orLabel->set_margin_start(16);
                this->detail.append(*orLabel);
            }
            auto* block = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
            block->add_css_class("script-or-block");
            block->set_margin_start(16);
            block->set_name("scripts.or." + std::to_string(index));
            bool first = true;
            for (const auto& scriptLine: scriptDetail.lines) {
                if (scriptLine.mapScriptLineRow.section == "if" &&
                    scriptLine.mapScriptLineRow.clause == clauses.at(index)) {
                    block->append(this->line(scriptLine, first ? "" : "AND"));
                    first = false;
                }
            }
            this->detail.append(*block);
        }
        this->section("Then", script.actionComment);
        bool anyAction = false;
        for (const auto& scriptLine: scriptDetail.lines) {
            if (scriptLine.mapScriptLineRow.section == "then") {
                auto& widget = this->line(scriptLine, "");
                widget.set_margin_start(16);
                this->detail.append(widget);
                anyAction = true;
            }
        }
        if (!anyAction) {
            this->wrapped("No actions", "dim-label").set_margin_start(16);
        }
        bool elseShown = false;
        for (const auto& scriptLine: scriptDetail.lines) {
            if (scriptLine.mapScriptLineRow.section != "else") {
                continue;
            }
            if (!elseShown) {
                this->section("Else", "");
                elseShown = true;
            }
            auto& widget = this->line(scriptLine, "");
            widget.set_margin_start(16);
            this->detail.append(widget);
        }
    }
}
