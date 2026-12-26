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

// RandomPlayerTemplates (GameLogic/RandomPlayerTemplates.h) with a PlayerTemplateStore it is given. A store with
// factions needs the INI parser and the name keys (PlayerTemplate has no other way to be made, and getName reads
// TheNameKeyGenerator), and the challenge generals are the client's: the faction filters are covered by the headless
// -testMap scripts (run-map-slot-rules-start-test-macos.sh: the random factions of a game) and the replay tests (the
// same random factions as before) until those are injected.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/PlayerTemplate.h"
#include "GameLogic/RandomPlayerTemplates.h"

TEST_CASE("RandomPlayerTemplates", "[find]") {
    const PlayerTemplateStore playerTemplateStore;
    const RandomPlayerTemplates randomPlayerTemplates(playerTemplateStore, nullptr);

    SECTION("a store without factions, without challenge generals: none to pick") {
        const Bool oldFactionsOnly = GENERATE(FALSE, TRUE);

        CHECK(randomPlayerTemplates.find(oldFactionsOnly).empty());
    }
}
