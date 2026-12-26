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

// NameKeyGenerator::findKey: the key a name already has, without making one (Common/NameKeyGenerator.h). One test case
// per function this change adds or changes the hashing of.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/NameKeyGenerator.h"

TEST_CASE("NameKeyGenerator", "[findKey]") {
    NameKeyGenerator nameKeyGenerator;
    nameKeyGenerator.init();
    const NameKeyType rangerKey = nameKeyGenerator.nameToKey("AmericaInfantryRanger");

    SECTION("a name with a key: that key") {
        CHECK(nameKeyGenerator.findKey("AmericaInfantryRanger") == rangerKey);
    }

    SECTION("a name without a key: NAMEKEY_INVALID, and no key is made (the next key made is the next number)") {
        CHECK(nameKeyGenerator.findKey("objectContents") == NAMEKEY_INVALID);
        CHECK(nameKeyGenerator.findKey("objectContents") == NAMEKEY_INVALID);

        CHECK(nameKeyGenerator.nameToKey("objectContents") == static_cast<NameKeyType>(rangerKey + 1));
        CHECK(nameKeyGenerator.findKey("objectContents") == static_cast<NameKeyType>(rangerKey + 1));
    }

    SECTION("a name is compared whole: a prefix or a longer name has no key") {
        CHECK(nameKeyGenerator.findKey("AmericaInfantry") == NAMEKEY_INVALID);
        CHECK(nameKeyGenerator.findKey("AmericaInfantryRangerX") == NAMEKEY_INVALID);
        CHECK(nameKeyGenerator.findKey("") == NAMEKEY_INVALID);
    }
}

TEST_CASE("NameKeyGenerator", "[nameToKey]") {
    NameKeyGenerator nameKeyGenerator;
    nameKeyGenerator.init();

    SECTION("the same name by text and by AsciiString: the same key; keys numbered from 1 in the order made") {
        const NameKeyType firstKey = nameKeyGenerator.nameToKey("AmericaFireBase");
        const NameKeyType secondKey = nameKeyGenerator.nameToKey(AsciiString("ChinaBunker"));

        CHECK(firstKey == static_cast<NameKeyType>(1));
        CHECK(secondKey == static_cast<NameKeyType>(2));
        CHECK(nameKeyGenerator.nameToKey(AsciiString("AmericaFireBase")) == firstKey);
        CHECK(nameKeyGenerator.nameToKey("ChinaBunker") == secondKey);
    }
}
