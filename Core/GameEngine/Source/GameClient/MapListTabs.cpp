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

// GeneralsX @feature fnc12 14/12/2026 The map dialog's tabs (GameClient/MapListTabs.h).

#include "GameClient/MapListTabs.h"

#include <algorithm>
#include <cctype>

std::array<MapListTab, 3> MapListTabs::order() const {
    return {MapListTab::EndMaps, MapListTab::OfficialMaps, MapListTab::UnofficialMaps};
}

MapListTab MapListTabs::tabOf(bool isOfficial, bool isEndMapFile) const {
    if (!isOfficial) {
        return MapListTab::UnofficialMaps;
    }
    return isEndMapFile ? MapListTab::EndMaps : MapListTab::OfficialMaps;
}

MapListTab MapListTabs::openingTab(std::optional<MapListTab> lastChosenTab,
                                   std::optional<MapListTab> currentMapTab) const {
    if (lastChosenTab) {
        return *lastChosenTab;
    }
    return currentMapTab.value_or(MapListTab::EndMaps);
}

std::string_view MapListTabs::nameOf(MapListTab tab) const {
    switch (tab) {
        case MapListTab::EndMaps:
            return "END";
        case MapListTab::OfficialMaps:
            return "Official";
        case MapListTab::UnofficialMaps:
            return "Unofficial";
    }
    return "END";
}

std::optional<MapListTab> MapListTabs::tabNamed(std::string_view name) const {
    for (const MapListTab tab: order()) {
        const std::string_view tabName = nameOf(tab);
        const bool sameName = tabName.size() == name.size() &&
                              std::equal(tabName.begin(), tabName.end(), name.begin(), [](char left, char right) {
                                  return std::tolower(static_cast<unsigned char>(left)) ==
                                         std::tolower(static_cast<unsigned char>(right));
                              });
        if (sameName) {
            return tab;
        }
    }
    return std::nullopt;
}
