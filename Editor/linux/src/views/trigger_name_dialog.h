#pragma once

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/entry.h>
#include <gtkmm/window.h>

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor::client {

    // A name for a new category or trigger (and the category a new trigger goes into): Add hands them over.
    class TriggerNameDialog : public Gtk::Window {
      public:
        using Done = std::function<void(std::string_view name, std::string_view category)>;

        // `categories`: nothing for a category's name; the categories to choose from for a trigger's.
        TriggerNameDialog(Gtk::Window& parent,
                          std::string_view title,
                          std::string_view entryName,
                          std::optional<std::vector<std::string>> categories,
                          Done done);

        Gtk::Entry& nameEntry();

      private:
        void finish();

        Gtk::Box content{Gtk::Orientation::VERTICAL, 8};
        Gtk::Entry name;
        Gtk::Button add{"Add"};
        std::string category;
        Done done;
    };
}
