#include "big_endian_writer.h"

#include <limits>
#include <utility>

namespace end_online {

    BigEndianWriter::BigEndianWriter(std::size_t expectedSize) {
        this->bytes.reserve(expectedSize);
    }

    BigEndianWriter& BigEndianWriter::writeUint8(std::uint8_t value) {
        this->bytes.push_back(static_cast<char>(value));
        return *this;
    }

    BigEndianWriter& BigEndianWriter::writeUint16(std::uint16_t value) {
        this->bytes.push_back(static_cast<char>(value >> 8));
        this->bytes.push_back(static_cast<char>(value & 0xFF));
        return *this;
    }

    BigEndianWriter& BigEndianWriter::writeUint32(std::uint32_t value) {
        for (int shift = 24; shift >= 0; shift -= 8) {
            this->bytes.push_back(static_cast<char>((value >> shift) & 0xFF));
        }
        return *this;
    }

    BigEndianWriter& BigEndianWriter::writeBytes(std::string_view bytes) {
        this->bytes.append(bytes);
        return *this;
    }

    BigEndianWriter& BigEndianWriter::writeShortString(std::string_view text) {
        const std::string_view fitting = text.substr(0, std::numeric_limits<std::uint8_t>::max());
        this->writeUint8(static_cast<std::uint8_t>(fitting.size()));
        return this->writeBytes(fitting);
    }

    BigEndianWriter& BigEndianWriter::writeLongString(std::string_view text) {
        const std::string_view fitting = text.substr(0, std::numeric_limits<std::uint16_t>::max());
        this->writeUint16(static_cast<std::uint16_t>(fitting.size()));
        return this->writeBytes(fitting);
    }

    std::string BigEndianWriter::take() {
        return std::move(this->bytes);
    }

}
