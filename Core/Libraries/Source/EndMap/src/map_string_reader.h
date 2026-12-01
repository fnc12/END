#pragma once

// The engine's way through a map.str (GameText.cpp readLine and readChar) over bytes in memory.

#include <optional>
#include <string>
#include <string_view>

namespace end_map {

    class MapStringReader {
      public:
        explicit MapStringReader(std::string_view bytes) : bytes(bytes) {}

        // readLine: up to `maximum` bytes or a line end (read, not kept); nothing at the end of the
        // file. The line is cut at a zero byte, as the engine's C string is.
        std::optional<std::string> readLine(std::size_t maximum) {
            if (this->offset >= this->bytes.size() || maximum == 0) {
                return std::nullopt;
            }
            std::string line;
            while (maximum > 0 && this->offset < this->bytes.size()) {
                const char character = this->bytes.at(this->offset);
                ++this->offset;
                if (character == '\n') {
                    break;
                }
                line.push_back(character);
                --maximum;
            }
            if (const auto zero = line.find('\0'); zero != std::string::npos) {
                line.resize(zero);
            }
            return line;
        }

        // readChar: the next byte, nothing at the end of the file.
        std::optional<char> readCharacter() {
            if (this->offset >= this->bytes.size()) {
                return std::nullopt;
            }
            const char character = this->bytes.at(this->offset);
            ++this->offset;
            return character;
        }

      private:
        std::string_view bytes;

        std::size_t offset = 0;
    };
}
