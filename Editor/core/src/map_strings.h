#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace end_editor {

    // A map's string file (map.str next to the map; GameText.cpp parseMapStringFile): entries of a
    // label line, a quoted string (it may run over several lines; \n, \" and \\ are escapes) and
    // "END". The game looks a label up there only when its own string table (generals.csf) does not
    // have it. Kept as written: an unchanged file renders back byte for byte, a set or removed
    // entry changes only its own lines.
    class MapStrings {
      public:
        static MapStrings parse(std::string_view text);
        bool operator==(const MapStrings&) const = default;
        std::string render() const;
        bool empty() const;

        // Whether the file starts with the UTF-8 byte order mark, so its strings are UTF-8 to the
        // game (END-TRIGGERS-DESIGN.md 7.13); without it each byte is one Latin-1 character.
        bool isUtf8() const;

        // The text of a label (compared without case, like the game), or nullptr.
        const std::string* find(std::string_view label) const;
        void set(std::string_view label, std::string_view text);
        bool remove(std::string_view label);
        // Calls visit(label, text) for every entry.
        template<class F>
        void forEach(F&& visit) const {
            for (const auto& part: this->parts) {
                if (!part.label.empty()) {
                    visit(part.label, part.text);
                }
            }
        }

        // The string as map.str writes it: quoted, with escapes.
        static std::string quote(std::string_view text);

      private:
        // An entry (label set) or text between entries (blank lines, "//" comments), as written.
        struct Part {
            std::string label;
            std::string text;  // the entry's string, escapes read
            std::string raw;  // its lines with their line ends
            bool operator==(const Part&) const = default;
        };
        std::vector<Part> parts;
        std::string lineEnd = "\n";
        bool utf8 = false;  // the file starts with the byte order mark (kept in the first part)
    };
}
