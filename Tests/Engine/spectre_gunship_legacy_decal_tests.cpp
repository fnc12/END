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

// SpectreGunshipLegacyDecal: a decal of a SpectreGunshipUpdate save of version 1, raw bytes in the 32-bit layout.
// One test case per function. A version 1 save holds the gunship's decals (12 bytes each) right before the next
// thing in the save; the load must step over exactly those bytes, whatever sizeof(RadiusDecal) is in this build
// (24 bytes on 64-bit), or everything after them is read from the wrong place.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <array>

#include "Common/XferLoad.h"
#include "Common/XferSave.h"
#include "GameLogic/Module/SpectreGunshipLegacyDecal.h"

#include "TemporaryFile.h"

TEST_CASE("SpectreGunshipLegacyDecal", "[skip]") {
    // Two decals, as SpectreGunshipUpdate version 1 saved them, or three when it was built with TRACKERS.
    const Int decalCount = GENERATE(2, 3);
    INFO("decals " << decalCount);
    const TemporaryFile saveFile("spectre_gunship_version_one_decals.sav");

    // A version 1 blob: the decals' raw 32-bit bytes (two pointers and a Bool each; the pointers are of another
    // process), then what the save holds after them.
    XferSave xferSave;
    xferSave.open(saveFile.path().c_str());
    for (Int decalIndex = 0; decalIndex < decalCount; ++decalIndex) {
        std::array<Byte, SpectreGunshipLegacyDecal::byteCount> rawDecal{};
        rawDecal.fill(static_cast<Byte>(0xA0 + decalIndex));
        xferSave.xferUser(rawDecal.data(), SpectreGunshipLegacyDecal::byteCount);
    }
    UnsignedInt savedValueAfterDecals = 0x12345678;
    xferSave.xferUnsignedInt(&savedValueAfterDecals);
    UnsignedInt savedLastValue = 0x9ABCDEF0;
    xferSave.xferUnsignedInt(&savedLastValue);
    xferSave.close();

    const SpectreGunshipLegacyDecal spectreGunshipLegacyDecal;
    XferLoad xferLoad;
    xferLoad.open(saveFile.path().c_str());
    for (Int decalIndex = 0; decalIndex < decalCount; ++decalIndex) {
        spectreGunshipLegacyDecal.skip(xferLoad);
    }
    UnsignedInt loadedValueAfterDecals = 0;
    xferLoad.xferUnsignedInt(&loadedValueAfterDecals);
    UnsignedInt loadedLastValue = 0;
    xferLoad.xferUnsignedInt(&loadedLastValue);
    xferLoad.close();

    CHECK(loadedValueAfterDecals == savedValueAfterDecals);
    CHECK(loadedLastValue == savedLastValue);
}
