// GeneralsX @feature fnc12 14/12/2026 The map dialog's tabs (Core/GameEngine/Include/GameClient/MapListTabs.h): END's own
// maps have their own tab, first and the default, and are not in Official Maps again (the owner's design of 14/12/2026).
#include <catch2/catch_all.hpp>

#include "GameClient/MapListTabs.h"

TEST_CASE("Map list tabs: END Maps first, then EA's Official and Unofficial Maps") {
    const MapListTabs mapListTabs;
    const std::array<MapListTab, 3> order = mapListTabs.order();
    CHECK(order.at(0) == MapListTab::EndMaps);
    CHECK(order.at(1) == MapListTab::OfficialMaps);
    CHECK(order.at(2) == MapListTab::UnofficialMaps);
}

TEST_CASE("Map list tabs: each map is in one tab") {
    const MapListTabs mapListTabs;
    // EndMaps.big's "Straight to Hormuz": official (from END's archive) and an END map file.
    CHECK(mapListTabs.tabOf(true, true) == MapListTab::EndMaps);
    // EA's maps from MapsZH.big.
    CHECK(mapListTabs.tabOf(true, false) == MapListTab::OfficialMaps);
    // The user data folder's maps, also END maps made in the END Editor or downloaded.
    CHECK(mapListTabs.tabOf(false, true) == MapListTab::UnofficialMaps);
    CHECK(mapListTabs.tabOf(false, false) == MapListTab::UnofficialMaps);
}

TEST_CASE("Map list tabs: with no tab chosen yet the dialog opens on the current map's tab, else END Maps") {
    const MapListTabs mapListTabs;
    CHECK(mapListTabs.openingTab(std::nullopt, std::nullopt) == MapListTab::EndMaps);
    CHECK(mapListTabs.openingTab(std::nullopt, MapListTab::OfficialMaps) == MapListTab::OfficialMaps);
    CHECK(mapListTabs.openingTab(std::nullopt, MapListTab::UnofficialMaps) == MapListTab::UnofficialMaps);
    CHECK(mapListTabs.openingTab(std::nullopt, MapListTab::EndMaps) == MapListTab::EndMaps);
}

TEST_CASE("Map list tabs: the tab chosen last wins, also when the current map is in another tab") {
    const MapListTabs mapListTabs;
    for (const MapListTab lastChosenTab : mapListTabs.order()) {
        CHECK(mapListTabs.openingTab(lastChosenTab, std::nullopt) == lastChosenTab);
        for (const MapListTab currentMapTab : mapListTabs.order()) {
            CHECK(mapListTabs.openingTab(lastChosenTab, currentMapTab) == lastChosenTab);
        }
    }
}

TEST_CASE("Map list tabs: a tab's name in the settings file reads back as the same tab") {
    const MapListTabs mapListTabs;
    CHECK(mapListTabs.nameOf(MapListTab::EndMaps) == "END");
    CHECK(mapListTabs.nameOf(MapListTab::OfficialMaps) == "Official");
    CHECK(mapListTabs.nameOf(MapListTab::UnofficialMaps) == "Unofficial");
    for (const MapListTab tab : mapListTabs.order()) {
        CHECK(mapListTabs.tabNamed(mapListTabs.nameOf(tab)) == tab);
    }
    CHECK(mapListTabs.tabNamed("official") == MapListTab::OfficialMaps);
    // A file edited by hand or written by a later version: no tab, the dialog falls back to the map's tab.
    CHECK_FALSE(mapListTabs.tabNamed("").has_value());
    CHECK_FALSE(mapListTabs.tabNamed("Bay of Pigs").has_value());
    CHECK_FALSE(mapListTabs.tabNamed("Officia").has_value());
}
