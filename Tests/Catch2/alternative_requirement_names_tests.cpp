// GeneralsX @bugfix fnc12 15/12/2026 The "Requires:" line names each alternative of an "or" prerequisite once
// (Core/GameEngine/Include/GameClient/AlternativeRequirementNames.h; owner's report, 15/12/2026: "Requires: Arms
// Dealer or Arms Dealer").
#include <catch2/catch_all.hpp>

#include "GameClient/AlternativeRequirementNames.h"

#include <initializer_list>
#include <string>
#include <string_view>

namespace {
    std::wstring requiresText(std::initializer_list<std::wstring_view> displayNames) {
        AlternativeRequirementNames alternativeRequirementNames;
        for (std::wstring_view displayName: displayNames) {
            alternativeRequirementNames.add(displayName);
        }
        return alternativeRequirementNames.text(L"or");
    }
}

TEST_CASE("two templates of the same display name are named once", "[alternative_requirement_names]") {
    CHECK(requiresText({L"Arms Dealer", L"Arms Dealer"}) == L"Arms Dealer");
}

TEST_CASE("three different alternatives are all named, in order", "[alternative_requirement_names]") {
    CHECK(requiresText({L"Barracks", L"War Factory", L"Airfield"}) == L"Barracks or War Factory or Airfield");
}

TEST_CASE("a repeated name keeps its first place", "[alternative_requirement_names]") {
    CHECK(requiresText({L"Arms Dealer", L"Black Market", L"Arms Dealer", L"Arms Dealer"}) ==
          L"Arms Dealer or Black Market");
}

TEST_CASE("one alternative is its name alone, none is empty", "[alternative_requirement_names]") {
    CHECK(requiresText({L"Barracks"}) == L"Barracks");
    CHECK(requiresText({}).empty());
}

TEST_CASE("two different alternatives keep EA's wording", "[alternative_requirement_names]") {
    CHECK(requiresText({L"Supply Center", L"Supply Drop Zone"}) == L"Supply Center or Supply Drop Zone");
}
