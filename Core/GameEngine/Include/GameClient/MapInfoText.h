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

// GeneralsX @feature fnc12 16/12/2026 The text under the map dialog's preview (the owner, 16/12/2026: "where can I see
// the map's description?"): the map's name, its players, its author and its description (GameClient/MapUtil.h,
// MapMetaData's title, description and author). A line is left out when the map has no such text (EA's maps have no
// author or description); the description keeps its own line breaks. Standalone (no engine types):
// Tests/Catch2/map_info_text_tests.cpp.

#pragma once

#include <string_view>
#include <vector>

#include "GameClient/MapInfoLine.h"

class MapInfoText {
  public:
    // playersLabel and authorLabel: the game's "Players:" (EA's GUI:NumPlayers) and "Author:" (GUI:EndMapAuthor), in
    // the game's language.
    std::vector<MapInfoLine> lines(std::wstring_view title,
                                   int players,
                                   std::wstring_view author,
                                   std::wstring_view description,
                                   std::wstring_view playersLabel,
                                   std::wstring_view authorLabel) const;

  private:
    // Spaces, tabs and line breaks off both ends.
    std::wstring_view trimmed(std::wstring_view text) const;
};
