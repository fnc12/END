#pragma once

#include <cstdint>
#include <string>
#include <variant>

namespace etg {

    // The value of a field of a saved record (SavedField): an integer, a boolean or a text. A closed set: the
    // save format (SavedRecordsCodec) gives each a tag of its own.
    using SavedValue = std::variant<std::int64_t, bool, std::string>;
}
