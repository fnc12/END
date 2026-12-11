#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace etg {

    // Reads what ByteWriter wrote: little endian, fixed widths; a text is its length (uint32) and its bytes. Every
    // read is none when the bytes end first.
    class ByteReader {
      public:
        explicit ByteReader(std::string_view bytes);

        std::optional<std::uint8_t> readByte();

        std::optional<std::uint32_t> readUnsigned();

        std::optional<std::int64_t> readSigned64();

        std::optional<std::string> readText();

        // The bytes not read yet.
        std::size_t remaining() const;

      private:
        std::string_view bytes;
        std::size_t position = 0;
    };
}
