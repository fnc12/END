#pragma once

#include "model/editor_model.h"
#include "model/map_trigger_line.h"

#include <gtkmm/box.h>
#include <gtkmm/entry.h>
#include <gtkmm/window.h>

#include <optional>
#include <string>
#include <string_view>

namespace end_editor::client {

    // A new line of a trigger (or a line written again): a function of the table with its default arguments, a set,
    // an if or a comment, or the line typed as text. Add sends triggers.line.add, Change triggers.line.set.
    class NewLineDialog : public Gtk::Window {
      public:
        // `line`: the line written again, nothing for a new one at `path` of `section`.
        NewLineDialog(Gtk::Window& parent,
                      EditorModel& editorModel,
                      std::string_view triggerName,
                      std::string_view section,
                      std::string_view path,
                      std::optional<MapTriggerLine> line);

        Gtk::Entry& textEntry();

      private:
        Gtk::Box content{Gtk::Orientation::VERTICAL, 8};
        Gtk::Entry text;
    };
}
