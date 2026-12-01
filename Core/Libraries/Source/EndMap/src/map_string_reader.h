#pragma once

// The engine's way through a map.str (GameText.cpp readLine and readChar) over bytes in memory.

#include <optional>
#include <string>
#include <string_view>

namespace end_map {

    class MapStringReader {
      public:
        explicit MapStringReader(std::string_view bytes);

        // readLine: up to `maximum` bytes or a line end (read, not kept); nothing at the end of the
        // file. The line is cut at a zero byte, as the engine's C string is.
        std::optional<std::string> readLine(std::size_t maximum);

        // readChar: the next byte, nothing at the end of the file.
        std::optional<char> readCharacter();

      private:
        std::string_view bytes;

        std::size_t offset = 0;
    };
}
