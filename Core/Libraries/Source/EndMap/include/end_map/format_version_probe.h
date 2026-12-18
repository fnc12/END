#pragma once

// END @feature fnc12 17/12/2026 The format version an END map file says it is, read from its header alone (PRAGMA
// user_version, bytes 60..63), without SQLite: how the game tells a map of a newer END (a version above
// Format::version, FormatVersionRule) from a damaged file, to list it as "needs a newer END" instead of leaving it out.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace end_map {

    class FormatVersionProbe {
      public:
        // The version, when the bytes start like an END map file (the SQLite magic and the END application id);
        // nothing for any other file.
        std::optional<std::int64_t> fileVersion(std::string_view bytes) const;

        // The file is an END map of a format version newer than this build reads.
        bool isOfNewerEnd(std::string_view bytes) const;

        // END @feature fnc12 18/12/2026 The END release the file says it needs (map_info.minimum_end_version, "0.1.6"),
        // read with SQLite from the untrusted bytes as EndMapReader opens a file; nothing when the file does not say
        // it (written before 18/12/2026, a version 1 file, a damaged one): the caller then says only "a newer END".
        std::optional<std::string> minimumEndVersion(std::string_view bytes) const;

      private:
        std::uint32_t bigEndian(std::string_view bytes, std::size_t offset) const;
    };
}
