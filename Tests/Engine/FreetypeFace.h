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

#include <string_view>

#include <ft2build.h>
#include FT_FREETYPE_H

// A FreeType library with one face loaded from a font file, released together; for the tests of the classes that
// draw with FreeType.
class FreetypeFace {
  public:
    explicit FreetypeFace(std::string_view fontFile);
    ~FreetypeFace();

    FreetypeFace(const FreetypeFace&) = delete;
    FreetypeFace& operator=(const FreetypeFace&) = delete;

    // Null when the file could not be loaded.
    FT_Face face() const;

  private:
    FT_Library library = nullptr;
    FT_Face loadedFace = nullptr;
};
