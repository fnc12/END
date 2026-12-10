#pragma once

#include "model/change_set.h"
#include "model/editor_model.h"
#include "views/choice_drop_down.h"

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/entry.h>
#include <gtkmm/label.h>
#include <gtkmm/window.h>

#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace end_editor::client {

    // File > New Map… (Ctrl+N; END-TERRAIN-EDITOR-DESIGN.md, phase T1), the same as the other clients' New Map sheet:
    // name, size, border, base height, texture and start positions; Create sends map.new and nothing else. The core
    // builds the map from the game's data, saves it as <Maps>/<name>/<name>.endmap and opens it; the defaults, the
    // size presets and the textures are the core's (new_map, terrain_textures), the "?" help its editor_terms.
    class NewMapDialog : public Gtk::Window {
      public:
        // `created`: the map was made and opened (the window shows the Maps mode).
        NewMapDialog(EditorModel& editorModel, Gtk::Window& parent, std::function<void()> created);

        ~NewMapDialog() override;

        Gtk::Entry& nameEntry();

        Gtk::Button& createButton();

        // Where the map goes.
        std::filesystem::path target() const;

      private:
        void fillSizes();

        void update();

        void changed(const ChangeSet& changeSet);

        void create();

        std::string mapName() const;

        bool exists() const;

        Gtk::Widget& help(std::string_view term);

        void field(std::string_view label, Gtk::Widget& widget);

        EditorModel& editorModel;
        std::function<void()> created;
        Gtk::Box content{Gtk::Orientation::VERTICAL, 6};
        Gtk::Entry name;
        Gtk::Entry width;
        Gtk::Entry height;
        // The presets that fit the border typed, made again when it changes.
        Gtk::Box sizesBox{Gtk::Orientation::HORIZONTAL, 0};
        Gtk::Entry border;
        Gtk::Entry baseHeight;
        ChoiceDropDown texture;
        ChoiceDropDown startPositions;
        Gtk::Label targetText;
        Gtk::Label conflictText;
        Gtk::Label errorText;
        Gtk::Button createAction{"Create"};
        sigc::connection connection;
        bool sent = false;
    };
}
