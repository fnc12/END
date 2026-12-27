/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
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

#pragma once

#include <optional>
#include <string>
#include <string_view>

// Finds an installed font file whose family is exactly the requested one, through fontconfig. Windows draws "Arial"
// with Arial and "Tahoma" with Tahoma; outside Windows the same text looks the same only with the same font file, so
// FontCharsClass takes the installed font before the metric compatible Liberation fonts it ships. fontconfig's own
// best match is not enough: it answers every family with some font (Helvetica for Tahoma on a Mac without it).
class FontconfigFamilyLookup {
  public:
    // The path of the regular or bold face of family, empty when no installed font has that family. Always empty
    // where fontconfig is not available (iOS, the web build).
    std::optional<std::string> findFontFile(std::string_view family, bool bold) const;
};
