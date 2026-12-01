#pragma once

#include <string>

namespace etg {

    // category "Name": a folder of triggers in the editor.
    struct Category {
        std::string name;

        bool operator==(const Category&) const = default;
    };
}
