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

#include "end_map/map_slot_row.h"

#include <gtkmm/box.h>

#include <string>
#include <string_view>

namespace end_editor::client {

    // One slot of the map's slot rules in the Map Properties dialog: each column a control that sends map.slots.set
    // (the same as the other clients' MapSlotRuleRow).
    class MapSlotRuleRow : public Gtk::Box {
      public:
        MapSlotRuleRow(EditorModel& editorModel, const end_map::MapSlotRow& mapSlotRow);

      private:
        void set(std::string_view column, std::string_view value);

        Gtk::Widget& lockCheck(std::string_view label, bool active, std::string_view column, std::string_view tooltip);

        EditorModel& editorModel;
        std::string position;
        std::string prefix;
    };
}
