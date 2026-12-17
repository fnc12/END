/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// GeneralsX @feature fnc12 16/12/2026 The text under the map dialog's preview (GameClient/MapInfoText.h).

#include "GameClient/MapInfoText.h"

#include <string>

std::vector<MapInfoLine> MapInfoText::lines(std::wstring_view title,
                                            int players,
                                            std::wstring_view author,
                                            std::wstring_view description,
                                            std::wstring_view playersLabel,
                                            std::wstring_view authorLabel) const {
    std::vector<MapInfoLine> result;
    const std::wstring_view titleText = this->trimmed(title);
    if (!titleText.empty()) {
        result.push_back(MapInfoLine{MapInfoLineKind::Title, std::wstring(titleText)});
    }
    if (players > 0) {
        std::wstring text(playersLabel);
        text += L" ";
        text += std::to_wstring(players);
        result.push_back(MapInfoLine{MapInfoLineKind::Detail, std::move(text)});
    }
    const std::wstring_view authorText = this->trimmed(author);
    if (!authorText.empty()) {
        std::wstring text(authorLabel);
        text += L" ";
        text += authorText;
        result.push_back(MapInfoLine{MapInfoLineKind::Detail, std::move(text)});
    }
    const std::wstring_view descriptionText = this->trimmed(description);
    if (descriptionText.empty()) {
        return result;
    }
    // An empty line between the details and the description.
    if (!result.empty()) {
        result.push_back(MapInfoLine{MapInfoLineKind::Description, std::wstring()});
    }
    std::size_t start = 0;
    while (start <= descriptionText.size()) {
        const std::size_t end = descriptionText.find(L'\n', start);
        std::wstring_view line =
            descriptionText.substr(start, end == std::wstring_view::npos ? std::wstring_view::npos : end - start);
        if (!line.empty() && line.back() == L'\r') {
            line.remove_suffix(1);
        }
        result.push_back(MapInfoLine{MapInfoLineKind::Description, std::wstring(line)});
        if (end == std::wstring_view::npos) {
            break;
        }
        start = end + 1;
    }
    return result;
}

std::wstring_view MapInfoText::trimmed(std::wstring_view text) const {
    constexpr std::wstring_view blanks = L" \t\r\n";
    const std::size_t first = text.find_first_not_of(blanks);
    if (first == std::wstring_view::npos) {
        return std::wstring_view();
    }
    const std::size_t last = text.find_last_not_of(blanks);
    return text.substr(first, last - first + 1);
}
