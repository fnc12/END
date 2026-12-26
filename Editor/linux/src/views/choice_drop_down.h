#pragma once

#include <giomm/liststore.h>
#include <gtkmm/dropdown.h>
#include <gtkmm/stringlist.h>

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace end_editor::client {

    // A drop-down of (label, value) choices; choosing one calls `chosen` with its value. A value that is not among
    // the choices shows nothing chosen.
    class ChoiceDropDown : public Gtk::DropDown {
      public:
        using Chosen = std::function<void(std::string_view)>;

        ChoiceDropDown(const std::vector<std::pair<std::string, std::string>>& choices,
                       std::string_view selected,
                       Chosen chosen);

        // Replaces the choices in place and chooses `selected`'s entry, without calling `chosen`.
        void setChoices(const std::vector<std::pair<std::string, std::string>>& choices, std::string_view selected);

        // Chooses the value's entry without calling `chosen`.
        void select(std::string_view value);

        std::string selectedValue() const;

      private:
        std::vector<std::string> values;
        Chosen chosen;
        bool selecting = false;
    };
}
