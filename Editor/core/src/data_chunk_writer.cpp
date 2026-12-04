#include "data_chunk_writer.h"

#include "overloaded.h"

#include <cstring>
#include <stdexcept>

namespace end_editor {

    void DataChunkWriter::openChunk(std::string_view name, std::uint16_t version) {
        const auto id = this->nameId(name);
        this->body.append(reinterpret_cast<const char*>(&id), 4);
        this->body.append(reinterpret_cast<const char*>(&version), 2);
        this->openSizes.push_back(this->body.size());
        this->body.append(4, '\0');
    }

    void DataChunkWriter::closeChunk() {
        const auto at = this->openSizes.at(this->openSizes.size() - 1);
        this->openSizes.pop_back();
        const auto size = std::uint32_t(this->body.size() - at - 4);
        std::memcpy(this->body.data() + at, &size, 4);
    }

    void DataChunkWriter::writeInt(std::int32_t value) {
        this->body.append(reinterpret_cast<const char*>(&value), 4);
    }

    void DataChunkWriter::writeReal(float value) {
        this->body.append(reinterpret_cast<const char*>(&value), 4);
    }

    void DataChunkWriter::writeByte(std::uint8_t value) {
        this->body.push_back(char(value));
    }

    void DataChunkWriter::writeBytes(std::string_view bytes) {
        this->body.append(bytes);
    }

    void DataChunkWriter::writeAsciiString(std::string_view text) {
        if (text.size() > 0xFFFF) {
            throw std::length_error("a chunk string is at most 65535 bytes");
        }
        const auto length = std::uint16_t(text.size());
        this->body.append(reinterpret_cast<const char*>(&length), 2);
        this->body.append(text);
    }

    void DataChunkWriter::writeUnicodeString(std::string_view text) {
        // UTF-8 to UTF-16; the game's UnicodeString has no surrogate pairs, those become U+FFFD.
        std::vector<std::uint16_t> units;
        for (std::size_t i = 0; i < text.size();) {
            const auto c = std::uint8_t(text.at(i));
            std::uint32_t code = 0xFFFD;
            std::size_t length = 1;
            if (c < 0x80) {
                code = c;
            } else if ((c >> 5) == 0x6 && i + 1 < text.size()) {
                code = ((c & 0x1Fu) << 6) | (std::uint8_t(text.at(i + 1)) & 0x3Fu);
                length = 2;
            } else if ((c >> 4) == 0xE && i + 2 < text.size()) {
                code = ((c & 0x0Fu) << 12) | ((std::uint8_t(text.at(i + 1)) & 0x3Fu) << 6) |
                       (std::uint8_t(text.at(i + 2)) & 0x3Fu);
                length = 3;
            } else if ((c >> 3) == 0x1E) {
                length = 4;
            }
            units.push_back(std::uint16_t(code > 0xFFFF || (code >= 0xD800 && code <= 0xDFFF) ? 0xFFFD : code));
            i += length;
        }
        if (units.size() > 0xFFFF) {
            throw std::length_error("a chunk string is at most 65535 characters");
        }
        const auto length = std::uint16_t(units.size());
        this->body.append(reinterpret_cast<const char*>(&length), 2);
        for (const auto unit: units) {
            this->body.append(reinterpret_cast<const char*>(&unit), 2);
        }
    }

    void DataChunkWriter::writeDict(const Dict& dict) {
        const auto count = std::uint16_t(dict.size());
        this->body.append(reinterpret_cast<const char*>(&count), 2);
        for (const auto& value: dict) {
            const std::uint32_t keyAndType = (this->nameId(value.key) << 8) | value.typeCode();
            this->body.append(reinterpret_cast<const char*>(&keyAndType), 4);
            std::visit(Overloaded{[this](bool flag) {
                                      this->writeByte(flag ? 1 : 0);
                                  },
                                  [this](std::int32_t number) {
                                      this->writeInt(number);
                                  },
                                  [this](float number) {
                                      this->writeReal(number);
                                  },
                                  [this](const AsciiText& asciiText) {
                                      this->writeAsciiString(asciiText.text);
                                  },
                                  [this](const UnicodeText& unicodeText) {
                                      this->writeUnicodeString(unicodeText.text);
                                  }},
                       value.data);
        }
    }

    std::string DataChunkWriter::file() const {
        if (!this->openSizes.empty()) {
            throw std::logic_error("a chunk is still open");
        }
        // DataChunkOutput::~DataChunkOutput: "CkMp", the count, then each name (a byte of length, the
        // bytes) and its id.
        std::string out = "CkMp";
        const auto count = std::uint32_t(this->names.size());
        out.append(reinterpret_cast<const char*>(&count), 4);
        for (std::size_t index = 0; index < this->names.size(); ++index) {
            const auto& name = this->names.at(index);
            out.push_back(char(name.size()));
            out.append(name);
            const auto id = std::uint32_t(index + 1);
            out.append(reinterpret_cast<const char*>(&id), 4);
        }
        out += this->body;
        return out;
    }

    std::uint32_t DataChunkWriter::nameId(std::string_view name) {
        if (const auto found = this->ids.find(name); found != this->ids.end()) {
            return found->second;
        }
        if (name.empty() || name.size() > 0xFF) {
            throw std::length_error("a chunk or key name is 1 to 255 bytes");
        }
        this->names.emplace_back(name);
        const auto id = std::uint32_t(this->names.size());
        this->ids.emplace(std::string(name), id);
        return id;
    }
}
