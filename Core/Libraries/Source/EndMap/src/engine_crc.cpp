#include "end_map/engine_crc.h"

namespace end_map {

    void EngineCrc::add(std::string_view bytes) {
        for (const char character: bytes) {
            const std::uint32_t highBit = this->crc >> 31;
            this->crc = (this->crc << 1) + std::uint32_t(std::uint8_t(character)) + highBit;
        }
    }
}
