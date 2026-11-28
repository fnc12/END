#pragma once

#include <string>
#include <string_view>
#include <unordered_map>

namespace end_editor {

    // The game's string table (Data/<language>/generals.csf, GameText.cpp parseCSF): label ->
    // the first string, UTF-8. Labels are compared without case, as the game does.
    class StringTable {
      public:
        // Reads a .csf file; false when it is not one (the table is left empty).
        bool read(std::string_view bytes);
        void clear() {
            this->strings.clear();
        }
        // The string of a label, or nullptr.
        const std::string* find(std::string_view label) const;
        std::size_t size() const {
            return this->strings.size();
        }

      private:
        std::unordered_map<std::string, std::string> strings;  // lower-case label -> text
    };

    // Lower case (ASCII), for labels.
    std::string lowerLabel(std::string_view label);
}
