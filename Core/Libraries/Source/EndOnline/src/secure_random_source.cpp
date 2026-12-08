#include "end_online/secure_random_source.h"

#include <random>

namespace end_online {

    std::string SecureRandomSource::bytes(std::size_t count) const {
        std::random_device randomDevice;
        std::string result;
        result.reserve(count);
        while (result.size() < count) {
            const unsigned int value = randomDevice();
            for (std::size_t index = 0; index < sizeof(value) && result.size() < count; ++index) {
                result.push_back(static_cast<char>((value >> (8 * index)) & 0xFF));
            }
        }
        return result;
    }

}
