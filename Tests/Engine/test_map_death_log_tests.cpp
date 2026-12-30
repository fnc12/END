// TestMapDeathLog (Common/TestMapDeathLog.h): -testMapDeathLog. print reads a dying Object and the logic
// (TheGameLogic): covered by the headless -testMap scripts (scripts/qa/maps/) until they are injected.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/TestMapDeath.h"
#include "Common/TestMapDeathLog.h"
#include "Common/TestMapPlayerName.h"

TEST_CASE("TestMapDeathLog", "[line]") {
    const TestMapPlayerName testMapPlayerName;
    const TestMapDeathLog testMapDeathLog(testMapPlayerName);
    TestMapDeath testMapDeath;
    testMapDeath.frame = 612;
    testMapDeath.victimID = 41;
    testMapDeath.victimTemplate = "AmericaInfantryRanger";
    testMapDeath.ownerName = "player1";
    testMapDeath.x = 1234.56f;
    testMapDeath.y = 78.04f;

    SECTION("a killer: its id and template") {
        testMapDeath.killerID = 77;
        testMapDeath.killerTemplate = "ChinaTankBattleMaster";
        testMapDeath.killerOwnerName = "player2";
        testMapDeath.cost = 225;

        CHECK(testMapDeathLog.line(testMapDeath) ==
              "TEST_MAP death frame=612 victim=41 template=AmericaInfantryRanger owner=player1 killer=77 "
              "killer_template=ChinaTankBattleMaster x=1234.6 y=78.0 killer_owner=player2 cost=225 "
              "under_construction=no\n");
    }
    SECTION("no killer: 0 and -") {
        testMapDeath.killerTemplate = "-";
        testMapDeath.killerOwnerName = "-";
        testMapDeath.cost = 225;
        testMapDeath.underConstruction = true;

        CHECK(testMapDeathLog.line(testMapDeath) ==
              "TEST_MAP death frame=612 victim=41 template=AmericaInfantryRanger owner=player1 killer=0 "
              "killer_template=- x=1234.6 y=78.0 killer_owner=- cost=225 under_construction=yes\n");
    }
}
