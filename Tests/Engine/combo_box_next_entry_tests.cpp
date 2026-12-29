// Copyright 2026 fnc12. GNU General Public License v3 or later.
// ComboBoxNextEntry with the combo box it is given (ComboBoxEntriesMock): one test case per ComboBoxNextEntry
// function, a section per branch: the calls it makes (exactly these, no others) and what it answers. A right click on
// a combo box of the game setup screens picks the entry after the selected one, after the last the first, skipping
// the entries the screen would not take.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "GameClient/ComboBoxNextEntry.h"

#include "ComboBoxEntriesMock.h"

#include <optional>
#include <tuple>
#include <vector>

namespace {
    using Call = ComboBoxEntriesMock::Call;
    using IsPickableCall = ComboBoxEntriesMock::IsPickableCall;
    using LengthCall = ComboBoxEntriesMock::LengthCall;
    using SelectedIndexCall = ComboBoxEntriesMock::SelectedIndexCall;
    using PickCall = ComboBoxEntriesMock::PickCall;

    bool everyEntry(Int) {
        return true;
    }
}

TEST_CASE("ComboBoxNextEntry", "[selectNext]") {
    const ComboBoxNextEntry comboBoxNextEntry;
    ComboBoxEntriesMock comboBoxEntries;
    comboBoxEntries.entryCount = 5;
    comboBoxEntries.selected = 2;

    SECTION("a hidden or disabled combo box stays as it is") {
        comboBoxEntries.pickable = false;

        REQUIRE_FALSE(comboBoxNextEntry.selectNext(comboBoxEntries, everyEntry));

        const std::vector<Call> expectedCalls = {IsPickableCall{}};
        REQUIRE(comboBoxEntries.calls == expectedCalls);
        REQUIRE(comboBoxEntries.selected == 2);
    }

    SECTION("the entry after the selected one, after the last the first, none selected: the first") {
        const auto [selected, expectedPick] =
            GENERATE(std::make_tuple(2, 3), std::make_tuple(0, 1), std::make_tuple(4, 0), std::make_tuple(-1, 0));
        comboBoxEntries.selected = selected;

        REQUIRE(comboBoxNextEntry.selectNext(comboBoxEntries, everyEntry));

        const std::vector<Call> expectedCalls = {IsPickableCall{},
                                                 LengthCall{},
                                                 SelectedIndexCall{},
                                                 PickCall{expectedPick}};
        REQUIRE(comboBoxEntries.calls == expectedCalls);
    }

    SECTION("the entries the screen would not take are skipped") {
        // Entries 3 and 4 refused (a computer's list from Hard: Open and Closed are not offered), so from 4 it is 2.
        comboBoxEntries.selected = 4;

        REQUIRE(comboBoxNextEntry.selectNext(comboBoxEntries, [](Int index) {
            return index >= 2;
        }));

        const std::vector<Call> expectedCalls = {IsPickableCall{}, LengthCall{}, SelectedIndexCall{}, PickCall{2}};
        REQUIRE(comboBoxEntries.calls == expectedCalls);
    }

    SECTION("no other entry to take: nothing is picked") {
        const Int entryCount = GENERATE(0, 1);
        comboBoxEntries.entryCount = entryCount;
        comboBoxEntries.selected = entryCount - 1;

        REQUIRE_FALSE(comboBoxNextEntry.selectNext(comboBoxEntries, everyEntry));

        const std::vector<Call> expectedCalls = {IsPickableCall{}, LengthCall{}, SelectedIndexCall{}};
        REQUIRE(comboBoxEntries.calls == expectedCalls);
    }

    SECTION("the screen takes no other entry: nothing is picked") {
        REQUIRE_FALSE(comboBoxNextEntry.selectNext(comboBoxEntries, [](Int index) {
            return index == 2;
        }));

        const std::vector<Call> expectedCalls = {IsPickableCall{}, LengthCall{}, SelectedIndexCall{}};
        REQUIRE(comboBoxEntries.calls == expectedCalls);
        REQUIRE(comboBoxEntries.selected == 2);
    }
}

TEST_CASE("ComboBoxNextEntry", "[findNextIndex]") {
    const ComboBoxNextEntry comboBoxNextEntry;

    SECTION("the next entry, round to the first after the last") {
        const auto [selected, length, expectedIndex] = GENERATE(std::make_tuple(0, 3, 1),
                                                                std::make_tuple(1, 3, 2),
                                                                std::make_tuple(2, 3, 0),
                                                                std::make_tuple(-1, 3, 0),
                                                                std::make_tuple(0, 2, 1));

        REQUIRE(comboBoxNextEntry.findNextIndex(selected, length, everyEntry) == std::optional<Int>(expectedIndex));
    }

    SECTION("refused entries are skipped, round the end too") {
        const auto isCandidate = [](Int index) {
            return index == 1 || index == 4;
        };

        REQUIRE(comboBoxNextEntry.findNextIndex(1, 6, isCandidate) == std::optional<Int>(4));
        REQUIRE(comboBoxNextEntry.findNextIndex(4, 6, isCandidate) == std::optional<Int>(1));
        REQUIRE(comboBoxNextEntry.findNextIndex(-1, 6, isCandidate) == std::optional<Int>(1));
    }

    SECTION("only the selected entry itself, or no entries: none") {
        REQUIRE(comboBoxNextEntry.findNextIndex(0, 1, everyEntry) == std::nullopt);
        REQUIRE(comboBoxNextEntry.findNextIndex(-1, 0, everyEntry) == std::nullopt);
        REQUIRE(comboBoxNextEntry.findNextIndex(2, 4, [](Int index) {
            return index == 2;
        }) == std::nullopt);
    }

    SECTION("a selection past the end (a list filled again) starts from the first") {
        REQUIRE(comboBoxNextEntry.findNextIndex(7, 3, everyEntry) == std::optional<Int>(0));
    }
}
