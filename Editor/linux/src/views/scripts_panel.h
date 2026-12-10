#pragma once

#include "model/change_set.h"
#include "model/editor_model.h"
#include "model/map_scripts.h"
#include "model/script_detail.h"

#include <gtkmm/box.h>
#include <gtkmm/label.h>
#include <gtkmm/listbox.h>
#include <gtkmm/paned.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/searchentry.h>

#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor::client {

    // The open map's scripts, read-only, as WorldBuilder's script dialog shows them: the SidesList's players, their
    // script groups and scripts on the left (a tree with search); the selection's details on the right, a script's
    // conditions ("If": OR blocks of AND-ed conditions), actions ("Then") and false actions ("Else") as the
    // sentences of their templates with the parameters' values highlighted. The core wrote all of it into the
    // store; this panel only shows it (the same as the other clients' Legacy scripts pane).
    class ScriptsPanel : public Gtk::Paned {
      public:
        explicit ScriptsPanel(EditorModel& editorModel);

        // After a read: a new map's scripts rebuild the tree.
        void refresh(const ChangeSet& changeSet);

        // Selects the first script whose name has the text (no case), opening its player and group; false when none.
        bool selectScript(std::string_view name);

        Gtk::SearchEntry& search();

        Gtk::ListBox& tree();

        // "scripts: N, read-only", what the pane row shows next to the panes.
        std::string paneNote() const;

      private:
        void fillTree();

        void showSelection();

        void showPlayer(const MapScriptPlayerRow& mapScriptPlayerRow);

        void showGroup(const MapScriptRow& group, const ScriptDetail& scriptDetail);

        void showScript(const MapScriptRow& script, const ScriptDetail& scriptDetail);

        void showOverview();

        void addHints(const std::vector<MapScriptHintRow>& hints);

        void section(std::string_view title, std::string_view comment);

        Gtk::Widget& line(const ScriptLine& scriptLine, std::string_view joiner);

        Gtk::Widget& nodeHeader(const MapScriptRow& mapScriptRow);

        Gtk::Label& wrapped(std::string_view text, std::string_view cssClass = {});

        std::string needle() const;

        EditorModel& editorModel;
        Gtk::Box left{Gtk::Orientation::VERTICAL, 4};
        Gtk::Box empty{Gtk::Orientation::VERTICAL, 4};
        Gtk::SearchEntry searchEntry;
        Gtk::Label found;
        Gtk::ScrolledWindow treeScroll;
        Gtk::ListBox rows;
        Gtk::ScrolledWindow detailScroll;
        Gtk::Box detail{Gtk::Orientation::VERTICAL, 4};
        // What the tree has open: "player.<id>", "node.<id>"; the selected row's name.
        std::set<std::string> expanded;
        std::string selected;
        std::string shownMapKey = "-";
        bool filling = false;
    };
}
