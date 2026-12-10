#pragma once

#include <gtkmm/box.h>
#include <gtkmm/togglebutton.h>

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace end_editor::client {

    // A row of linked toggle buttons of which one is chosen (the other clients' segmented controls). A click on a
    // segment calls `chosen` with its value; `select` shows a value without calling it.
    class SegmentedChoice : public Gtk::Box {
      public:
        using Chosen = std::function<void(std::string_view)>;

        // (label, value) pairs.
        SegmentedChoice(const std::vector<std::pair<std::string, std::string>>& segments,
                        std::string_view selected,
                        Chosen chosen);

        void select(std::string_view value);

        const std::string& selected() const;

        // The segment's button of a value (the checks click it), nothing when there is none.
        Gtk::ToggleButton* button(std::string_view value);

      private:
        std::vector<std::pair<std::string, Gtk::ToggleButton*>> buttons;
        std::string value;
        Chosen chosen;
        bool selecting = false;
    };
}
