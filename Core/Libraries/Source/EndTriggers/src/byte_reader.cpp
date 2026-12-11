#include "byte_reader.h"

namespace etg {

    ByteReader::ByteReader(std::string_view bytes) : bytes(bytes) {}

    std::optional<std::uint8_t> ByteReader::readByte() {
        if (this->remaining() < 1) {
            return std::nullopt;
        }
        const auto value = static_cast<std::uint8_t>(this->bytes.at(this->position));
        ++this->position;
        return value;
    }

    std::optional<std::uint32_t> ByteReader::readUnsigned() {
        if (this->remaining() < 4) {
            return std::nullopt;
        }
        std::uint32_t value = 0;
        for (int shift = 0; shift < 32; shift += 8) {
            value |= static_cast<std::uint32_t>(this->readByte().value()) << shift;
        }
        return value;
    }

    std::optional<std::int64_t> ByteReader::readSigned64() {
        if (this->remaining() < 8) {
            return std::nullopt;
        }
        std::uint64_t bits = 0;
        for (int shift = 0; shift < 64; shift += 8) {
            bits |= static_cast<std::uint64_t>(this->readByte().value()) << shift;
        }
        return static_cast<std::int64_t>(bits);
    }

    std::optional<std::string> ByteReader::readText() {
        const std::optional<std::uint32_t> length = this->readUnsigned();
        if (!length || this->remaining() < *length) {
            return std::nullopt;
        }
        std::string text(this->bytes.substr(this->position, *length));
        this->position += *length;
        return text;
    }

    std::size_t ByteReader::remaining() const {
        return this->bytes.size() - this->position;
    }
}
