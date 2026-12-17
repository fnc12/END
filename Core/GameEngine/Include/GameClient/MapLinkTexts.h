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

// GeneralsX @feature fnc12 09/12/2026 Map links from the web (endrts://map/<owner>/<map>): the words of the download
// box and of the note in a battle, in English and Russian, chosen by the game's language like the sign-in's
// (OnlineSignInTexts). No long dashes (the owner's rule for END's text). Standalone: Tests/Catch2/map_link_texts_tests.cpp.

#pragma once

#include "GameClient/MapLinkFailure.h"

#include <cstdint>
#include <string>
#include <string_view>

class MapLinkTexts {
  public:
    explicit MapLinkTexts(bool useRussian);

    std::wstring title() const;

    std::wstring checking() const;

    // "Downloading Straight to Hormuz: 45% (0.8 of 1.9 MB)"; the percent and the sizes from the bytes.
    std::wstring downloading(std::wstring_view mapTitle, std::uint64_t receivedBytes, std::uint64_t totalBytes) const;

    std::wstring failed(MapLinkFailure mapLinkFailure) const;

    // The note in a battle: "Map link fnc12/hormuz received. Open it again after the battle."
    std::wstring battleNote(std::string_view owner, std::string_view map) const;

    std::wstring cancelButton() const;

  private:
    const wchar_t* pick(const wchar_t* english, const wchar_t* russian) const;

    std::wstring megabytes(std::uint64_t bytes) const;

    bool russian;
};
