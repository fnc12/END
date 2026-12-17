// GeneralsX @feature fnc12 10/12/2026 Map links: a link that starts the game goes straight to its Skirmish screen
// (Core/GameEngine/Include/Common/MapLinkStartFlow.h).
#include <catch2/catch_all.hpp>

#include "Common/MapLinkStartFlow.h"

TEST_CASE("MapLinkStartFlow: a start without a link plays the intro and shows the menu") {
    MapLinkStartFlow mapLinkStartFlow;
    CHECK_FALSE(mapLinkStartFlow.skipsIntro());
    CHECK_FALSE(mapLinkStartFlow.hidesMainMenu());
    mapLinkStartFlow.mainMenuShown();
    CHECK_FALSE(mapLinkStartFlow.hidesMainMenu());
}

TEST_CASE("MapLinkStartFlow: a link that starts the game skips the intro and the menu") {
    MapLinkStartFlow mapLinkStartFlow;
    mapLinkStartFlow.linkArrived();
    CHECK(mapLinkStartFlow.skipsIntro());
    CHECK(mapLinkStartFlow.hidesMainMenu());
    // The menu comes up under the link (it is the shell's first screen): still hidden.
    mapLinkStartFlow.mainMenuShown();
    CHECK(mapLinkStartFlow.hidesMainMenu());
    // The Skirmish screen opened: Back from it shows the menu as usual.
    mapLinkStartFlow.linkFinished();
    CHECK_FALSE(mapLinkStartFlow.skipsIntro());
    CHECK_FALSE(mapLinkStartFlow.hidesMainMenu());
    mapLinkStartFlow.mainMenuShown();
    CHECK_FALSE(mapLinkStartFlow.hidesMainMenu());
    // A later link is a warm one.
    mapLinkStartFlow.linkArrived();
    CHECK_FALSE(mapLinkStartFlow.skipsIntro());
    CHECK_FALSE(mapLinkStartFlow.hidesMainMenu());
}

TEST_CASE("MapLinkStartFlow: a link while the intro plays (macOS' Apple event) is cold too") {
    MapLinkStartFlow mapLinkStartFlow;
    CHECK_FALSE(mapLinkStartFlow.skipsIntro());
    mapLinkStartFlow.linkArrived();
    CHECK(mapLinkStartFlow.skipsIntro());
    // A second link before the menu: still cold (the newest one opens).
    mapLinkStartFlow.linkArrived();
    CHECK(mapLinkStartFlow.hidesMainMenu());
}

TEST_CASE("MapLinkStartFlow: a link while the game runs keeps the menu's way") {
    MapLinkStartFlow mapLinkStartFlow;
    mapLinkStartFlow.mainMenuShown();
    mapLinkStartFlow.linkArrived();
    CHECK_FALSE(mapLinkStartFlow.skipsIntro());
    CHECK_FALSE(mapLinkStartFlow.hidesMainMenu());
}

TEST_CASE("MapLinkStartFlow: a cold link whose map cannot be had shows the menu") {
    MapLinkStartFlow mapLinkStartFlow;
    mapLinkStartFlow.linkArrived();
    mapLinkStartFlow.linkFinished();
    CHECK_FALSE(mapLinkStartFlow.hidesMainMenu());
    mapLinkStartFlow.linkArrived();
    CHECK_FALSE(mapLinkStartFlow.hidesMainMenu());
}
