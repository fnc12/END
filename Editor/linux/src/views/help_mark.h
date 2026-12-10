#pragma once

#include <gtkmm/menubutton.h>

#include <string_view>

namespace end_editor::client {

    // The small "?" next to an engine term: its click shows what the term is in the engine, in plain words (the
    // core's help text), as the other clients' help marks.
    class HelpMark : public Gtk::MenuButton {
      public:
        HelpMark(std::string_view title, std::string_view help);
    };
}
