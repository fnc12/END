#pragma once

#include "model/change_set.h"
#include "model/editor_model.h"

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/entry.h>
#include <gtkmm/label.h>
#include <gtkmm/window.h>

#include <filesystem>
#include <functional>
#include <string>

namespace end_editor::client {

    // Save Map As: a name for the map in the game's user Maps folder (<Maps>/<name>/<name>.endmap, the layout the game
    // looks for), with Replace when the core says another map is there; or any file through the system dialog.
    class SaveMapDialog : public Gtk::Window {
      public:
        SaveMapDialog(EditorModel& editorModel, Gtk::Window& parent, std::function<void()> otherLocation);

        ~SaveMapDialog() override;

        Gtk::Entry& nameEntry();

        Gtk::Button& saveButton();

        // Where the map goes: always an END map.
        std::filesystem::path target() const;

      private:
        std::string mapName() const;

        void update();

        void changed(const ChangeSet& changeSet);

        void save();

        EditorModel& editorModel;
        Gtk::Box content{Gtk::Orientation::VERTICAL, 6};
        Gtk::Entry name;
        Gtk::Label targetText;
        Gtk::Label conflictText;
        Gtk::Button saveAction{"Save"};
        sigc::connection connection;
        bool sent = false;
    };
}
