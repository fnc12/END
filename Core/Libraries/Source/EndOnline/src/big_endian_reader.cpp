#include "big_endian_reader.h"

namespace end_online {

    BigEndianReader::BigEndianReader(std::string_view bytes) : bytes(bytes) {}

    std::optional<std::uint8_t> BigEndianReader::readUint8() {
        const auto read = this->readBytes(1);
        if (!read) {
            return std::nullopt;
        }
        return static_cast<std::uint8_t>(read->at(0));
    }

    std::optional<std::uint16_t> BigEndianReader::readUint16() {
        const auto read = this->readBytes(2);
        if (!read) {
            return std::nullopt;
        }
        return static_cast<std::uint16_t>((static_cast<std::uint8_t>(read->at(0)) << 8) |
                                          static_cast<std::uint8_t>(read->at(1)));
    }

    std::optional<std::uint32_t> BigEndianReader::readUint32() {
        const auto read = this->readBytes(4);
        if (!read) {
            return std::nullopt;
        }
        std::uint32_t value = 0;
        for (const char byte : *read) {
            value = (value << 8) | static_cast<std::uint8_t>(byte);
        }
        return value;
    }

    std::optional<std::string_view> BigEndianReader::readBytes(std::size_t length) {
        if (this->failed || length > this->remaining()) {
            this->failed = true;
            return std::nullopt;
        }
        const std::string_view read = this->bytes.substr(this->position, length);
        this->position += length;
        return read;
    }

    std::optional<std::string_view> BigEndianReader::readLongString() {
        const auto length = this->readUint16();
        if (!length) {
            return std::nullopt;
        }
        return this->readBytes(*length);
    }

    std::string_view BigEndianReader::rest() {
        if (this->failed) {
            return {};
        }
        const std::string_view read = this->bytes.substr(this->position);
        this->position = this->bytes.size();
        return read;
    }

    std::size_t BigEndianReader::remaining() const {
        return this->bytes.size() - this->position;
    }

}
