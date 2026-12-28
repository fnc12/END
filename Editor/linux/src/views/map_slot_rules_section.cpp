/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "views/map_slot_rules_section.h"

#include "core/command_text.h"
#include "views/choice_drop_down.h"
#include "views/help_mark.h"
#include "views/map_slot_rule_row.h"

#include "end_map/slot_rule_values.h"

#include <string>

namespace end_editor::client {

    MapSlotRulesSection::MapSlotRulesSection(EditorModel& editorModel) :
        Gtk::Box(Gtk::Orientation::VERTICAL, 6), editorModel(editorModel) {
        this->set_margin_top(10);
        this->append(this->header);
        this->slotsScroll.set_child(this->slots);
        this->slotsScroll.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
        this->slotsScroll.set_max_content_height(260);
        this->slotsScroll.set_propagate_natural_height(true);
        this->append(this->slotsScroll);
        this->problem.set_name("properties.slots.problem");
        this->problem.set_wrap(true);
        this->problem.set_xalign(0);
        this->problem.add_css_class("error");
        this->append(this->problem);
        auto* buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        this->addButton.set_name("properties.slots.add");
        this->addButton.signal_clicked().connect([this] {
            this->editorModel.send("map.slots.add");
        });
        this->clearButton.set_name("properties.slots.clear");
        this->clearButton.signal_clicked().connect([this] {
            this->editorModel.send("map.slots.clear");
        });
        buttons->append(this->addButton);
        buttons->append(this->clearButton);
        this->append(*buttons);
    }

    void MapSlotRulesSection::fill() {
        const auto& slotRules = this->editorModel.mapProperties.slotRules;
        this->problem.set_text(slotRules.problem);
        this->problem.set_visible(!slotRules.problem.empty());
        this->addButton.set_sensitive(std::int64_t(slotRules.mapSlots.size()) < end_map::SlotRuleValues::maximumSlots);
        this->clearButton.set_sensitive(!(slotRules == MapSlotRulesData{}));
        if (this->shown == slotRules) {
            return;
        }
        this->shown = slotRules;
        while (auto* child = this->header.get_first_child()) {
            this->header.remove(*child);
        }
        auto* count = Gtk::make_managed<Gtk::Label>("Slots: " + std::to_string(slotRules.mapSlots.size()));
        count->set_name("properties.slotCount");
        count->add_css_class("heading");
        this->header.append(*count);
        if (const auto* term = this->editorModel.editorTerm("slot_rules")) {
            this->header.append(*Gtk::make_managed<HelpMark>(term->title, term->help));
        }
        auto* victoryTitle = Gtk::make_managed<Gtk::Label>("Victory");
        victoryTitle->set_margin_start(24);
        victoryTitle->add_css_class("dim-label");
        this->header.append(*victoryTitle);
        auto* victory = Gtk::make_managed<ChoiceDropDown>(
            std::vector<std::pair<std::string, std::string>>{{"By the engine", "engine"},
                                                             {"By the triggers", "triggers"}},
            slotRules.victory,
            [this](std::string_view value) {
                this->editorModel.send(CommandText("map.rules.set").argument("victory").argument(value).text());
            });
        victory->set_name("properties.victory");
        this->header.append(*victory);
        if (const auto* term = this->editorModel.editorTerm("victory")) {
            this->header.append(*Gtk::make_managed<HelpMark>(term->title, term->help));
        }
        auto* generalPowersTitle = Gtk::make_managed<Gtk::Label>("General's powers");
        generalPowersTitle->set_margin_start(24);
        generalPowersTitle->add_css_class("dim-label");
        this->header.append(*generalPowersTitle);
        auto* generalPowers = Gtk::make_managed<ChoiceDropDown>(
            std::vector<std::pair<std::string, std::string>>{{"On", "on"}, {"Off", "off"}},
            slotRules.generalPowers,
            [this](std::string_view value) {
                this->editorModel.send(CommandText("map.rules.set").argument("general_powers").argument(value).text());
            });
        generalPowers->set_name("properties.generalPowers");
        this->header.append(*generalPowers);
        if (const auto* term = this->editorModel.editorTerm("general_powers")) {
            this->header.append(*Gtk::make_managed<HelpMark>(term->title, term->help));
        }
        auto* radarTitle = Gtk::make_managed<Gtk::Label>("Radar");
        radarTitle->set_margin_start(24);
        radarTitle->add_css_class("dim-label");
        this->header.append(*radarTitle);
        auto* radar = Gtk::make_managed<ChoiceDropDown>(
            std::vector<std::pair<std::string, std::string>>{{"Normal", "normal"}, {"On", "on"}},
            slotRules.radar,
            [this](std::string_view value) {
                this->editorModel.send(CommandText("map.rules.set").argument("radar").argument(value).text());
            });
        radar->set_name("properties.radar");
        this->header.append(*radar);
        if (const auto* term = this->editorModel.editorTerm("radar")) {
            this->header.append(*Gtk::make_managed<HelpMark>(term->title, term->help));
        }
        while (auto* child = this->slots.get_first_child()) {
            this->slots.remove(*child);
        }
        if (slotRules.mapSlots.empty()) {
            auto* none = Gtk::make_managed<Gtk::Label>("No slot rules: the lobby offers its usual slots");
            none->set_name("properties.slots.none");
            none->set_xalign(0);
            none->add_css_class("dim-label");
            this->slots.append(*none);
        }
        for (const auto& mapSlotRow: slotRules.mapSlots) {
            this->slots.append(*Gtk::make_managed<MapSlotRuleRow>(this->editorModel, mapSlotRow));
        }
    }
}
