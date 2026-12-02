#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace end_editor {

    // Follows a game's output file (a test play's play.log) as it grows, a line at a time: each
    // read takes what was added since the last one. A line is handed on once it is whole; a line
    // longer than `longestLine` is skipped (it is not one the editor reads). A file that got
    // shorter was written again from its start, and is read again from there.
    class PlayLogReader {
      public:
        static constexpr std::size_t longestLine = 64 * 1024;

        static constexpr std::size_t readSize = 1024 * 1024;

        // Follows `path` from its start.
        void follow(std::string path);

        void stop();

        bool following() const;

        // Reads at most `readSize` new bytes and calls `visit` with every whole line in them (without
        // the line break). `ended`: nothing more will be written, so a last line without a line break
        // is whole too. Returns whether more is left to read.
        bool read(bool ended, const std::function<void(std::string_view)>& visit);

      private:
        std::string path;
        std::uint64_t offset = 0;
        std::string pendingLine;
        // The rest of a line that was too long, up to its line break, is skipped too.
        bool skippingLine = false;
    };
}
