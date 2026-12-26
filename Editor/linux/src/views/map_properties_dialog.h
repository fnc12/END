#pragma once

#include "model/change_set.h"
#include "model/editor_model.h"
#include "views/map_slot_rules_section.h"

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/entry.h>
#include <gtkmm/expander.h>
#include <gtkmm/label.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/textview.h>
#include <gtkmm/window.h>

#include <string>
#include <string_view>

namespace end_editor::client {

    // Map > Map Properties…: the open map's name in the game's map list (WorldInfo's mapName, the label of a string),
    // the other WorldInfo values, its strings (map.str): add, change, delete, and its slot rules (MapSlotRulesSection).
    // The core decides everything (map.world_info.*, map.str.*, map.slots.*; one undo step each); this shows the
    // store's map_properties, map_world_info, map_strings and editor_terms (the same as the other clients' Map Properties sheet). Every engine term has a "?"
    // with the core's help. Not modal: the map stays usable, and it is refreshed while it is open.
    class MapPropertiesDialog : public Gtk::Window {
      public:
        MapPropertiesDialog(EditorModel& editorModel, Gtk::Window& parent);

        ~MapPropertiesDialog() override;

        Gtk::Entry& mapNameEntry();

        Gtk::Entry& labelEntry();

        Gtk::TextView& textView();

        Gtk::Button& setStringButton();

      private:
        void changed(const ChangeSet& changeSet);

        void fill();

        void setName();

        void updateButtons();

        std::string titleOf(std::string_view term) const;

        Gtk::Widget& helpOf(std::string_view term);

        EditorModel& editorModel;
        Gtk::Box content{Gtk::Orientation::VERTICAL, 6};
        Gtk::Box nameHeader{Gtk::Orientation::HORIZONTAL, 4};
        Gtk::Entry mapName;
        Gtk::Button setNameButton{"Set"};
        Gtk::Button removeNameButton{"Remove"};
        Gtk::Box listRow{Gtk::Orientation::HORIZONTAL, 4};
        Gtk::Label listName;
        Gtk::Label listSource;
        Gtk::Button addNameString;
        Gtk::Expander worldInfoExpander;
        Gtk::Box worldInfoHeader{Gtk::Orientation::HORIZONTAL, 4};
        Gtk::Label worldInfo;
        Gtk::Box stringsHeader{Gtk::Orientation::HORIZONTAL, 4};
        Gtk::ScrolledWindow stringsScroll;
        Gtk::Box strings{Gtk::Orientation::VERTICAL, 4};
        Gtk::Entry label;
        Gtk::TextView text;
        Gtk::Button setString{"Add"};
        MapSlotRulesSection slotRulesSection;
        Gtk::Label note;
        sigc::connection connection;
        std::string shownMapName = "-";
    };
}
