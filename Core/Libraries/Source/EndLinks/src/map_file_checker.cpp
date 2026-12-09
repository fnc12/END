#include "end_links/map_file_checker.h"

#include "end_map/sha256.h"

namespace end_links {

    bool MapFileChecker::matches(std::string_view bytes, const MapManifest& mapManifest) const {
        return bytes.size() == mapManifest.size && this->sha256(bytes) == mapManifest.sha256;
    }

    std::string MapFileChecker::sha256(std::string_view bytes) const {
        end_map::Sha256 hasher;
        hasher.add(bytes);
        const end_map::Sha256::Digest digest = hasher.finish();
        constexpr std::string_view digits{"0123456789abcdef"};
        std::string text;
        text.reserve(digest.size() * 2);
        for (const std::uint8_t byte: digest) {
            text.push_back(digits.at(byte >> 4));
            text.push_back(digits.at(byte & 0x0f));
        }
        return text;
    }

}
