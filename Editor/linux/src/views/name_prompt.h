#pragma once

#include <gtkmm/box.h>
#include <gtkmm/entry.h>
#include <gtkmm/window.h>

#include <functional>
#include <string>
#include <string_view>

namespace end_editor::client {

    // Asks for a text (the name of a copy); `accepted` gets it when the user confirms.
    class NamePrompt : public Gtk::Window {
      public:
        using Accepted = std::function<void(std::string_view)>;

        NamePrompt(Gtk::Window& parent,
                   std::string_view title,
                   std::string_view question,
                   std::string_view value,
                   std::string_view confirm,
                   Accepted accepted);

        Gtk::Entry& entry();

        void accept();

      private:
        Gtk::Box content{Gtk::Orientation::VERTICAL, 8};
        Gtk::Entry name;
        Accepted accepted;
    };
}
