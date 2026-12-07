#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace end_online {

    // Builds a message: big-endian numbers and length-prefixed strings (cut to fit their prefix).
    class BigEndianWriter {
      public:
        explicit BigEndianWriter(std::size_t expectedSize);

        BigEndianWriter& writeUint8(std::uint8_t value);

        BigEndianWriter& writeUint16(std::uint16_t value);

        BigEndianWriter& writeUint32(std::uint32_t value);

        BigEndianWriter& writeBytes(std::string_view bytes);

        BigEndianWriter& writeShortString(std::string_view text);

        BigEndianWriter& writeLongString(std::string_view text);

        std::string take();

      private:
        std::string bytes;
    };

}
