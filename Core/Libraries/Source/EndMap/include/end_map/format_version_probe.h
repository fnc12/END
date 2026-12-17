#pragma once

// END @feature fnc12 17/12/2026 The format version an END map file says it is, read from its header alone (PRAGMA
// user_version, bytes 60..63), without SQLite: how the game tells a map of a newer END (a version above
// Format::version, FormatVersionRule) from a damaged file, to list it as "needs a newer END" instead of leaving it out.

#include <cstdint>
#include <optional>
#include <string_view>

namespace end_map {

    class FormatVersionProbe {
      public:
        // The version, when the bytes start like an END map file (the SQLite magic and the END application id);
        // nothing for any other file.
        std::optional<std::int64_t> fileVersion(std::string_view bytes) const;

        // The file is an END map of a format version newer than this build reads.
        bool isOfNewerEnd(std::string_view bytes) const;

      private:
        std::uint32_t bigEndian(std::string_view bytes, std::size_t offset) const;
    };
}
