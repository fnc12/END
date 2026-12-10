#pragma once

#include "model/editor_model.h"

#include <gtkmm/box.h>
#include <gtkmm/listbox.h>
#include <gtkmm/searchentry.h>
#include <gtkmm/window.h>

#include <functional>
#include <string_view>

namespace end_editor::client {

    // Picks any command button of the game or the open map (searchable): "+ Command Button…".
    class ButtonChoiceDialog : public Gtk::Window {
      public:
        using Chosen = std::function<void(std::string_view)>;

        ButtonChoiceDialog(Gtk::Window& parent, EditorModel& editorModel, std::string_view title, Chosen chosen);

        Gtk::ListBox& buttons();

        void accept();

      private:
        void fill();

        EditorModel& editorModel;
        Chosen chosen;
        Gtk::Box content{Gtk::Orientation::VERTICAL, 6};
        Gtk::SearchEntry searchEntry;
        Gtk::ListBox buttonList;
    };
}
