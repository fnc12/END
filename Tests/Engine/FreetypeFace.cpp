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

#include "FreetypeFace.h"

#include <string>

FreetypeFace::FreetypeFace(std::string_view fontFile) {
    if (FT_Init_FreeType(&this->library) != 0) {
        this->library = nullptr;
        return;
    }
    const std::string path(fontFile);
    if (FT_New_Face(this->library, path.c_str(), 0, &this->loadedFace) != 0) {
        this->loadedFace = nullptr;
    }
}

FreetypeFace::~FreetypeFace() {
    if (this->loadedFace != nullptr) {
        FT_Done_Face(this->loadedFace);
    }
    if (this->library != nullptr) {
        FT_Done_FreeType(this->library);
    }
}

FT_Face FreetypeFace::face() const {
    return this->loadedFace;
}
