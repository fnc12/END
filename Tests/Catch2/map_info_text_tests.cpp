// GeneralsX @feature fnc12 16/12/2026 The text under the map dialog's preview (Core/GameEngine/Include/GameClient/
// MapInfoText.h): the map's name, players, author and description; the owner asked where a map's description is.
#include <catch2/catch_all.hpp>

#include "GameClient/MapInfoText.h"

TEST_CASE("Map info text: name, players, author, an empty line, then the description's own lines") {
    const MapInfoText mapInfoText;
    const std::vector<MapInfoLine> lines = mapInfoText.lines(L"Pripyat V3",
                                                             2,
                                                             L"belzebubukas",
                                                             L"1v1 map by belzebubukas.\nSecond line.",
                                                             L"Players:",
                                                             L"Author:");
    const std::vector<MapInfoLine> expected = {
        {MapInfoLineKind::Title, L"Pripyat V3"},
        {MapInfoLineKind::Detail, L"Players: 2"},
        {MapInfoLineKind::Detail, L"Author: belzebubukas"},
        {MapInfoLineKind::Description, L""},
        {MapInfoLineKind::Description, L"1v1 map by belzebubukas."},
        {MapInfoLineKind::Description, L"Second line."},
    };
    CHECK(lines == expected);
}

TEST_CASE("Map info text: an EA map has no author or description, only its name and players") {
    const MapInfoText mapInfoText;
    const std::vector<MapInfoLine> lines =
        mapInfoText.lines(L"Tournament Desert", 2, L"", L"  \n", L"Players:", L"Author:");
    const std::vector<MapInfoLine> expected = {
        {MapInfoLineKind::Title, L"Tournament Desert"},
        {MapInfoLineKind::Detail, L"Players: 2"},
    };
    CHECK(lines == expected);
}

TEST_CASE("Map info text: blanks around the texts go, Windows line breaks too, a solo map has no players line") {
    const MapInfoText mapInfoText;
    const std::vector<MapInfoLine> lines =
        mapInfoText.lines(L" Mission ", 0, L" Someone \r\n", L"\r\nFirst\r\n\r\nThird\r\n", L"Players:", L"Author:");
    const std::vector<MapInfoLine> expected = {
        {MapInfoLineKind::Title, L"Mission"},
        {MapInfoLineKind::Detail, L"Author: Someone"},
        {MapInfoLineKind::Description, L""},
        {MapInfoLineKind::Description, L"First"},
        {MapInfoLineKind::Description, L""},
        {MapInfoLineKind::Description, L"Third"},
    };
    CHECK(lines == expected);
}
