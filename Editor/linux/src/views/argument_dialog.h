#pragma once

#include "model/editor_model.h"
#include "views/segmented_choice.h"

#include <gtkmm/box.h>
#include <gtkmm/entry.h>
#include <gtkmm/window.h>

#include <optional>
#include <string>
#include <string_view>

namespace end_editor::client {

    // An argument of a trigger's line (Warcraft III's parameter window): a preset of its type, a variable, a function
    // returning the type, a value, arithmetic for integers, or the expression as text. OK sends triggers.arg.set.
    class ArgumentDialog : public Gtk::Window {
      public:
        ArgumentDialog(Gtk::Window& parent,
                       EditorModel& editorModel,
                       std::string_view triggerName,
                       const MapTriggerPartRow& part);

        Gtk::Entry& textEntry();

      private:
        void showKind(std::string_view kind);

        Gtk::Button& choice(std::string_view label, std::string value, std::string name);

        EditorModel& editorModel;
        MapTriggerPartRow part;
        Gtk::Box content{Gtk::Orientation::VERTICAL, 8};
        Gtk::Box body{Gtk::Orientation::VERTICAL, 2};
        Gtk::Entry text;
        std::optional<SegmentedChoice> kinds;
        std::string operation = "+";
    };
}
