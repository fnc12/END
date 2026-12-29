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

#include "Lib/BaseType.h"

class Xfer;

// A RadiusDecal of a SpectreGunshipUpdate in a save of version 1. That version wrote each decal's raw bytes in the
// 32-bit layout of the game that made the save: two pointers and a Bool, 12 bytes. The pointers meant nothing outside
// that process, so a load reads the bytes past and leaves the decal empty. Reading sizeof(RadiusDecal) per decal, as
// the load did before, lost its place in the save on 64-bit, where the object takes 24 bytes.
class SpectreGunshipLegacyDecal {
  public:
    // The size of one decal in a save of version 1, whatever the size of RadiusDecal in this build.
    static constexpr Int byteCount = 12;

    // Reads one decal of a save of version 1 past.
    void skip(Xfer& xfer) const;
};
