#include "model/new_map_sizes.h"

#include <algorithm>
#include <charconv>
#include <string_view>

namespace end_editor::client {

    std::vector<int> NewMapSizes::sizes(const NewMapRow& newMapRow, int border) const {
        const int largest = std::max(0, newMapRow.largestSide - 2 * std::max(0, border));
        std::vector<int> sizes;
        std::string_view presets = newMapRow.sizePresets;
        while (!presets.empty()) {
            const auto comma = presets.find(',');
            const auto preset = presets.substr(0, comma);
            int side = 0;
            const auto [end, error] = std::from_chars(preset.data(), preset.data() + preset.size(), side);
            if (error == std::errc{} && end == preset.data() + preset.size() && side < largest) {
                sizes.push_back(side);
            }
            presets = comma == std::string_view::npos ? std::string_view{} : presets.substr(comma + 1);
        }
        if (largest > 0) {
            sizes.push_back(largest);
        }
        return sizes;
    }
}
