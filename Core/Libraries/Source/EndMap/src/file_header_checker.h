#pragma once

// The first check of a file EndMapReader is given, before SQLite sees it: the 100 byte SQLite
// header (https://www.sqlite.org/fileformat.html, 1.3) as this format writes it.

#include "end_map/read_error.h"
#include "end_map/read_limits.h"

#include <optional>
#include <string_view>

namespace end_map {

    class FileHeaderChecker {
      public:
        std::optional<ReadError> check(std::string_view bytes, const ReadLimits& readLimits) const;
    };
}
