#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace etg {

    // Bytes in a fixed layout: little endian, fixed widths; a text is its length (uint32) and its bytes.
    class ByteWriter {
      public:
        void writeByte(std::uint8_t value);

        void writeBoolean(bool value);

        void writeUnsigned(std::uint32_t value);

        void writeSigned(std::int32_t value);

        void writeSigned64(std::int64_t value);

        void writeText(std::string_view text);

        const std::string& bytes() const;

      private:
        std::string written;
    };
}
