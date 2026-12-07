#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace end_online {

    // Reads big-endian numbers and strings from a message, never past its end.
    class BigEndianReader {
      public:
        explicit BigEndianReader(std::string_view bytes);

        std::optional<std::uint8_t> readUint8();

        std::optional<std::uint16_t> readUint16();

        std::optional<std::uint32_t> readUint32();

        std::optional<std::string_view> readBytes(std::size_t length);

        std::optional<std::string_view> readLongString();

        std::string_view rest();

        std::size_t remaining() const;

      private:
        std::string_view bytes;
        std::size_t position = 0;
        bool failed = false;
    };

}
