#pragma once

#include <string_view>

namespace end_links {

    // The names in map links and in the site's map files. An owner or a map is 1..64 of lowercase
    // a-z, 0-9, '-' and '_', starting with a letter or a digit: nothing that means something in a URL
    // or in a path ('/', '\\', '.', '%', ':' and spaces never pass). An install name (the folder and the
    // file name in the player's Maps folder, "Straight to Hormuz") is 1..64 ASCII letters, digits,
    // spaces, '-', '_', '\'', '(', ')' and '.', starting with a letter or a digit and ending with neither
    // a space nor a dot (Windows drops those), and never "..": safe as one path component on every system.
    class MapNameRules {
      public:
        bool isName(std::string_view name) const;

        bool isInstallName(std::string_view installName) const;

        // "<name>.endmap" where <name> is isName.
        bool isFileName(std::string_view fileName) const;

        // 64 lowercase hex digits.
        bool isSha256(std::string_view sha256) const;
    };

}
