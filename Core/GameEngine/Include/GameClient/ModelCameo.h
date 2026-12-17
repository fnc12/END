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

#pragma once

#include "end_model/cameo_picture.h"
#include "end_model/cameo_request.h"

#include <cstdint>
#include <string>

// GeneralsX @feature fnc12 07/12/2026 One ModelCameo block of an INI file (docs/WORKDIR/planning/END-SHIPYARD-DESIGN.md 11):
// the MappedImage it defines, how it is drawn from models, and the picture drawn for it on this machine from this
// machine's game data (or read from the user's cache folder, where it was drawn before). Client only.
struct ModelCameo {
    std::string imageName;
    end_model::CameoRequest cameoRequest;
    end_model::CameoPicture cameoPicture;
    std::string cachePath;  // the cached picture's file ("" without a cache folder)
    bool fromCache = false;  // read from the cache, not drawn
    std::uint32_t revision = 0;  // changes whenever the picture does (a map defining the same image anew)
    // The size of the texture the picture is put on (a power of two on each side, as old devices want).
    std::uint32_t textureWidth = 0;
    std::uint32_t textureHeight = 0;
};
