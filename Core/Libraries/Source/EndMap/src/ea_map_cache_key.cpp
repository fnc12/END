#include "end_map/ea_map_cache_key.h"

#include "end_map/ea_map_converter.h"
#include "end_map/format.h"
#include "end_map/sha256.h"

#include <array>
#include <cstdint>

namespace end_map {

    namespace {
        void addInteger(Sha256& sha256, std::int64_t value) {
            const auto bits = std::uint64_t(value);
            std::array<char, 8> bytes{};
            for (std::size_t index = 0; index < bytes.size(); ++index) {
                bytes.at(index) = char((bits >> (8 * index)) & 0xFF);
            }
            sha256.add(std::string_view(bytes.data(), bytes.size()));
        }

        void addSource(Sha256& sha256, std::optional<std::string_view> source) {
            addInteger(sha256, source ? 1 : 0);
            if (!source) {
                return;
            }
            Sha256 sourceSha256;
            sourceSha256.add(*source);
            const auto digest = sourceSha256.finish();
            sha256.add(std::string_view(reinterpret_cast<const char*>(digest.data()), digest.size()));
        }
    }

    std::string EaMapCacheKey::compute(const EaMapSources& eaMapSources) const {
        Sha256 sha256;
        sha256.add("END map cache key");
        addInteger(sha256, EaMapConverter::version);
        // END @feature fnc12 17/12/2026 The first format version: the key of an EA map stays what it was (the version
        // of the converted map follows from its content, FormatVersionRule).
        addInteger(sha256, Format::firstVersion);
        addInteger(sha256, std::int64_t(eaMapSources.game));
        addSource(sha256, eaMapSources.map);
        addSource(sha256, eaMapSources.mapIni);
        addSource(sha256, eaMapSources.soloIni);
        addSource(sha256, eaMapSources.mapStringFile);
        addSource(sha256, eaMapSources.preview);
        addSource(sha256, eaMapSources.readme);
        addSource(sha256, eaMapSources.assetUsage);
        constexpr std::string_view digits = "0123456789abcdef";
        std::string key;
        for (const auto byte: sha256.finish()) {
            key.push_back(digits.at(byte >> 4));
            key.push_back(digits.at(byte & 0x0F));
        }
        return key;
    }
}
