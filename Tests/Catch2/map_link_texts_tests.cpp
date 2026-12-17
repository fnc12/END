// GeneralsX @feature fnc12 09/12/2026 Map links from the web: the download box's words (GameClient/MapLinkTexts.h).

#include "GameClient/MapLinkTexts.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <vector>

namespace {

    constexpr std::array<MapLinkFailure, 5> failures{
        MapLinkFailure::notFound,
        MapLinkFailure::network,
        MapLinkFailure::damaged,
        MapLinkFailure::notSaved,
        MapLinkFailure::notListed,
    };

    bool hasLongDash(const std::wstring& text) {
        return text.find(L'\x2014') != std::wstring::npos || text.find(L'\x2013') != std::wstring::npos;
    }

}

TEST_CASE("The download box says how much of the map came", "[map_link_texts]") {
    const MapLinkTexts english(false);
    CHECK(english.downloading(L"Straight to Hormuz", 0, 2007040) ==
          L"Downloading Straight to Hormuz: 0% (0.0 of 1.9 MB)");
    CHECK(english.downloading(L"Straight to Hormuz", 1003520, 2007040) ==
          L"Downloading Straight to Hormuz: 50% (1.0 of 1.9 MB)");
    CHECK(english.downloading(L"Straight to Hormuz", 2007040, 2007040) ==
          L"Downloading Straight to Hormuz: 100% (1.9 of 1.9 MB)");
    CHECK(english.downloading(L"Straight to Hormuz", 5000000, 2007040) ==
          L"Downloading Straight to Hormuz: 100% (1.9 of 1.9 MB)");
    CHECK(english.downloading(L"Straight to Hormuz", 10, 0) == L"Downloading Straight to Hormuz...");
    CHECK(english.battleNote("fnc12", "hormuz") == L"Map link fnc12/hormuz received. Open it again after the battle.");
}

TEST_CASE("Every map link text is there in English and Russian, without long dashes", "[map_link_texts]") {
    for (const bool russian: {false, true}) {
        const MapLinkTexts texts(russian);
        std::vector<std::wstring> all{texts.title(),
                                      texts.checking(),
                                      texts.cancelButton(),
                                      texts.downloading(L"X", 1, 2),
                                      texts.battleNote("a", "b")};
        for (const MapLinkFailure failure: failures) {
            all.push_back(texts.failed(failure));
        }
        for (const std::wstring& text: all) {
            CHECK_FALSE(text.empty());
            CHECK_FALSE(hasLongDash(text));
        }
    }
    CHECK(MapLinkTexts(true).title() != MapLinkTexts(false).title());
    CHECK(MapLinkTexts(true).failed(MapLinkFailure::damaged) != MapLinkTexts(false).failed(MapLinkFailure::damaged));
}
