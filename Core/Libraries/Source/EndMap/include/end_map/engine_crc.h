#pragma once

// The engine's 32-bit map checksum, reimplemented without the engine: the CRC class of
// Core/GameEngine/Include/Common/crc.h as calcCRC uses it (Core/GameEngine/Source/GameClient/MapUtil.cpp):
// for every byte, shift left by one, add the byte and the bit that fell out. Bytes are unsigned.

#include <cstdint>
#include <string_view>

namespace end_map {

    class EngineCrc {
      public:
        void add(std::string_view bytes);

        std::uint32_t value() const {
            return this->crc;
        }

      private:
        std::uint32_t crc = 0;
    };
}
