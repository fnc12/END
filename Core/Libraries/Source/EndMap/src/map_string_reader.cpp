#include "map_string_reader.h"

namespace end_map {

    MapStringReader::MapStringReader(std::string_view bytes) : bytes(bytes) {}

    std::optional<std::string> MapStringReader::readLine(std::size_t maximum) {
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

    std::optional<char> MapStringReader::readCharacter() {
        if (this->offset >= this->bytes.size()) {
            return std::nullopt;
        }
        const char character = this->bytes.at(this->offset);
        ++this->offset;
        return character;
    }
}
