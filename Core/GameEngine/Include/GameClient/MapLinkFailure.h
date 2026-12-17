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

// GeneralsX @feature fnc12 09/12/2026 Map links from the web: why a link's map could not be opened (MapLinkDialog,
// MapLinkTexts).

#pragma once

enum class MapLinkFailure {
    // endrts.com has no map.json for the link, or one that is not sound.
    notFound,
    // No answer.
    network,
    // The downloaded file has another size or SHA-256 than map.json says.
    damaged,
    // The player's Maps folder refused the file.
    notSaved,
    // Installed, but the map list does not have it.
    notListed,
};
