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

#include "views/map_slot_rule_row.h"

#include "core/command_text.h"
#include "views/choice_drop_down.h"
#include "views/commit_entry.h"

#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/label.h>

#include <utility>
#include <vector>

namespace end_editor::client {

    MapSlotRuleRow::MapSlotRuleRow(EditorModel& editorModel, const end_map::MapSlotRow& mapSlotRow) :
        Gtk::Box(Gtk::Orientation::VERTICAL, 4), editorModel(editorModel),
        position(std::to_string(mapSlotRow.position)),
        prefix("properties.slot." + std::to_string(mapSlotRow.position)) {
        this->set_margin_bottom(6);
        const auto line = [this] {
            auto* box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
            this->append(*box);
            return box;
        };
        const auto indent = [] {
            auto* box = Gtk::make_managed<Gtk::Box>();
            box->set_size_request(96, -1);
            return box;
        };
        const auto choice = [this](const std::vector<std::pair<std::string, std::string>>& choices,
                                   std::string_view selected,
                                   std::string column,
                                   std::string_view name) {
            auto* dropDown =
                Gtk::make_managed<ChoiceDropDown>(choices, selected, [this, column](std::string_view value) {
                    this->set(column, value);
                });
            dropDown->set_name(this->prefix + "." + std::string(name));
            return dropDown;
        };

        auto* first = line();
        std::string title = "Slot " + this->position;
        if (mapSlotRow.position == 0) {
            title += " (host)";
        }
        auto* titleLabel = Gtk::make_managed<Gtk::Label>(title);
        titleLabel->add_css_class("heading");
        titleLabel->set_xalign(0);
        titleLabel->set_size_request(96, -1);
        first->append(*titleLabel);
        first->append(*choice({{"Any", "any"}, {"Human", "human"}, {"Computer", "computer"}, {"Map (triggers)", "map"}},
                              mapSlotRow.controller,
                              "controller",
                              "controller"));
        first->append(this->lockCheck("Locked",
                                      mapSlotRow.controllerLocked,
                                      "controller_locked",
                                      "The lobby shows the controller and does not let it change"));
        auto* deleteButton = Gtk::make_managed<Gtk::Button>("Delete");
        deleteButton->set_name(this->prefix + ".delete");
        deleteButton->set_hexpand(true);
        deleteButton->set_halign(Gtk::Align::END);
        deleteButton->signal_clicked().connect([this] {
            this->editorModel.send(CommandText("map.slots.delete").argument(this->position).text());
        });
        first->append(*deleteButton);

        auto* second = line();
        second->append(*indent());
        second->append(*choice({{"Lobby's", ""}, {"Easy", "easy"}, {"Medium", "medium"}, {"Hard", "hard"}},
                               mapSlotRow.difficulty,
                               "difficulty",
                               "difficulty"));
        second->append(this->lockCheck("Locked",
                                       mapSlotRow.difficultyLocked,
                                       "difficulty_locked",
                                       "The lobby shows the difficulty and does not let it change"));
        auto* startingObjects = choice({{"Faction's starting objects", "faction"}, {"No starting objects", "none"}},
                                       mapSlotRow.startingObjects,
                                       "starting_objects",
                                       "startingObjects");
        startingObjects->set_tooltip_text(
            "Faction's: the faction's Command Center and units at its start; None: the map places them");
        second->append(*startingObjects);

        auto* third = line();
        third->append(*indent());
        const auto entry = [this](std::string_view text, std::string column, std::string_view name, int width) {
            auto* commitEntry = Gtk::make_managed<CommitEntry>(
                text,
                [this, column](std::string_view value) {
                    this->set(column, value);
                },
                width);
            commitEntry->set_name(this->prefix + "." + std::string(name));
            return commitEntry;
        };
        auto* factions = entry(mapSlotRow.factions, "factions", "factions", 28);
        factions->set_placeholder_text("Factions (lobby's)");
        factions->set_tooltip_text(
            "PlayerTemplate names separated by ';' (FactionAmerica;FactionChina), empty: the lobby's list");
        third->append(*factions);
        third->append(this->lockCheck("Hidden",
                                      mapSlotRow.factionHidden,
                                      "faction_hidden",
                                      "The map gives the faction; the lobby does not show it"));
        third->append(*Gtk::make_managed<Gtk::Label>("Starts"));
        auto* startPositions = entry(mapSlotRow.startPositions, "start_positions", "startPositions", 6);
        startPositions->set_placeholder_text("any");
        startPositions->set_tooltip_text("The start positions it may take: 1;2, empty any, none: no start position");
        third->append(*startPositions);
        third->append(*Gtk::make_managed<Gtk::Label>("Teams"));
        auto* teams = entry(mapSlotRow.teams, "teams", "teams", 6);
        teams->set_placeholder_text("any");
        teams->set_tooltip_text("The teams it may join: 1;2, empty any");
        third->append(*teams);
        third->append(*Gtk::make_managed<Gtk::Label>("Money"));
        auto* startingMoney = entry(mapSlotRow.startingMoney, "starting_money", "startingMoney", 8);
        startingMoney->set_placeholder_text("lobby's");
        startingMoney->set_tooltip_text(
            "The money the slot's player starts with, a number from 0; empty: the lobby's Starting Cash");
        third->append(*startingMoney);
    }

    void MapSlotRuleRow::set(std::string_view column, std::string_view value) {
        this->editorModel.send(
            CommandText("map.slots.set").argument(this->position).argument(column).argument(value).text());
    }

    Gtk::Widget&
    MapSlotRuleRow::lockCheck(std::string_view label, bool active, std::string_view column, std::string_view tooltip) {
        auto* checkButton = Gtk::make_managed<Gtk::CheckButton>(std::string(label));
        checkButton->set_active(active);
        checkButton->set_tooltip_text(std::string(tooltip));
        checkButton->set_name(this->prefix + "." + std::string(column));
        checkButton->signal_toggled().connect([this, checkButton, column = std::string(column)] {
            std::string value = "0";
            if (checkButton->get_active()) {
                value = "1";
            }
            this->set(column, value);
        });
        return *checkButton;
    }
}
