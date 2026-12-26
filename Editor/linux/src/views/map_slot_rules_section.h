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

#pragma once

#include "model/editor_model.h"
#include "model/map_slot_rules_data.h"

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/label.h>
#include <gtkmm/scrolledwindow.h>

#include <optional>

namespace end_editor::client {

    // The Slots section of the Map Properties dialog: the map's slot rules (map_slot_rules), its victory rule
    // (map_rules), the template of armies on triggers and one human, and what is wrong with them
    // (map_slot_rules_check). The core decides everything (map.slots.*, map.rules.set; one undo step each); Save refuses
    // rules the game cannot play (the same as the other clients' Slots section).
    class MapSlotRulesSection : public Gtk::Box {
      public:
        explicit MapSlotRulesSection(EditorModel& editorModel);

        // The store's rules again (the dialog calls it when the properties changed). The rows are made again only
        // when the rules changed, so a field being typed in stays.
        void fill();

      private:
        EditorModel& editorModel;
        Gtk::Box header{Gtk::Orientation::HORIZONTAL, 4};
        Gtk::ScrolledWindow slotsScroll;
        Gtk::Box slots{Gtk::Orientation::VERTICAL, 4};
        Gtk::Label problem;
        Gtk::Button addButton{"Add Slot"};
        Gtk::Button templateButton{"Armies on Triggers + One Human"};
        Gtk::Button clearButton{"Clear"};
        std::optional<MapSlotRulesData> shown;
    };
}
