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

// One thing DepotDownloader's output said (Common/DepotDownloaderOutputReader.h).

#pragma once

#include <vector>

#include "Common/DepotDownloaderEventKind.h"

struct DepotDownloaderEvent {
    DepotDownloaderEventKind kind = DepotDownloaderEventKind::none;

    // progress: 0..100, of the depot being downloaded.
    double percent = 0;

    // qrCode: qrSize x qrSize modules, row by row, true for dark; the quiet zone included.
    int qrSize = 0;
    std::vector<bool> qrModules;

    bool operator==(const DepotDownloaderEvent& other) const = default;
};
