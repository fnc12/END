#include "end_online/game_report_builder.h"

#include <algorithm>

namespace end_online {

    GameReport GameReportBuilder::make(std::string_view mapName, std::uint32_t mapCrc, int computerPlayers) const {
        GameReport gameReport;
        gameReport.mapName = this->cleanMapName(mapName);
        gameReport.mapCrc = mapCrc;
        gameReport.computerPlayers = static_cast<std::uint8_t>(std::clamp(computerPlayers, 0, maximumComputerPlayers));
        return gameReport;
    }

    std::string GameReportBuilder::cleanMapName(std::string_view mapName) const {
        std::string clean;
        std::size_t index = 0;
        while (index < mapName.size()) {
            const auto lead = static_cast<std::uint8_t>(mapName.at(index));
            std::size_t continuationCount = 0;
            std::uint32_t codePoint = 0;
            if (lead < 0x80) {
                codePoint = lead;
            } else if ((lead & 0xE0) == 0xC0) {
                continuationCount = 1;
                codePoint = lead & 0x1F;
            } else if ((lead & 0xF0) == 0xE0) {
                continuationCount = 2;
                codePoint = lead & 0x0F;
            } else if ((lead & 0xF8) == 0xF0) {
                continuationCount = 3;
                codePoint = lead & 0x07;
            } else {
                ++index;  // a stray continuation byte or an invalid lead
                continue;
            }
            bool valid = continuationCount <= mapName.size() - index - 1;
            for (std::size_t offset = 1; valid && offset <= continuationCount; ++offset) {
                const auto continuation = static_cast<std::uint8_t>(mapName.at(index + offset));
                valid = (continuation & 0xC0) == 0x80;
                codePoint = (codePoint << 6) | (continuation & 0x3F);
            }
            if (!valid) {
                ++index;
                continue;
            }
            const bool overlong = (continuationCount == 1 && codePoint < 0x80) || (continuationCount == 2 && codePoint < 0x800) ||
                                  (continuationCount == 3 && codePoint < 0x10000);
            const bool surrogate = codePoint >= 0xD800 && codePoint <= 0xDFFF;
            const bool control = codePoint < 0x20 || codePoint == 0x7F || (codePoint >= 0x80 && codePoint < 0xA0);
            const std::size_t length = continuationCount + 1;
            if (!overlong && !surrogate && !control && codePoint <= 0x10FFFF) {
                if (clean.size() + length > maximumMapNameBytes) {
                    break;
                }
                clean.append(mapName.substr(index, length));
            }
            index += length;
        }
        if (clean.empty()) {
            return "Unknown map";
        }
        return clean;
    }

}
