// GeneralsX @feature fnc12 15/12/2026 The control bar's build queue: consecutive entries of the same unit are one icon
// with their count (Core/GameEngine/Include/GameClient/BuildQueueStacking.h; owner's playtest, 15/12/2026).
#include <catch2/catch_all.hpp>

#include "GameClient/BuildQueueStacking.h"

#include <optional>
#include <vector>

namespace {
    constexpr unsigned int ranger = 101;
    constexpr unsigned int missileDefender = 102;
    constexpr unsigned int crusader = 201;

    // The icons of a queue and, for each entry, the icon it went into.
    struct Stacked {
        std::vector<BuildQueueStack> stacks;
        std::vector<std::size_t> entryStacks;
    };

    Stacked stack(const std::vector<std::optional<unsigned int>>& queue) {
        const BuildQueueStacking buildQueueStacking;
        Stacked stacked;
        for (const std::optional<unsigned int>& unitTemplateId: queue)
            stacked.entryStacks.push_back(buildQueueStacking.add(stacked.stacks, unitTemplateId));
        return stacked;
    }
}

TEST_CASE("five of the same unit and one other are two icons, x5 and the other", "[build_queue_stacking]") {
    const Stacked stacked = stack({ranger, ranger, ranger, ranger, ranger, missileDefender});
    REQUIRE(stacked.stacks.size() == 2);
    CHECK(stacked.stacks.at(0).unitTemplateId == ranger);
    CHECK(stacked.stacks.at(0).count == 5);
    CHECK(stacked.stacks.at(1).unitTemplateId == missileDefender);
    CHECK(stacked.stacks.at(1).count == 1);
    CHECK(stacked.entryStacks == std::vector<std::size_t>{0, 0, 0, 0, 0, 1});
}

TEST_CASE("only consecutive entries stack: the order of production stays", "[build_queue_stacking]") {
    const Stacked stacked = stack({ranger, ranger, missileDefender, ranger, ranger, ranger});
    REQUIRE(stacked.stacks.size() == 3);
    CHECK(stacked.stacks.at(0).count == 2);
    CHECK(stacked.stacks.at(1).unitTemplateId == missileDefender);
    CHECK(stacked.stacks.at(2).unitTemplateId == ranger);
    CHECK(stacked.stacks.at(2).count == 3);
    CHECK(stacked.entryStacks == std::vector<std::size_t>{0, 0, 1, 2, 2, 2});
}

TEST_CASE("upgrades are never stacked, neither with each other nor with units", "[build_queue_stacking]") {
    const Stacked stacked = stack({std::nullopt, std::nullopt, crusader, crusader, std::nullopt});
    REQUIRE(stacked.stacks.size() == 4);
    CHECK_FALSE(stacked.stacks.at(0).unitTemplateId.has_value());
    CHECK(stacked.stacks.at(0).count == 1);
    CHECK(stacked.stacks.at(1).count == 1);
    CHECK(stacked.stacks.at(2).unitTemplateId == crusader);
    CHECK(stacked.stacks.at(2).count == 2);
    CHECK_FALSE(stacked.stacks.at(3).unitTemplateId.has_value());
    CHECK(stacked.entryStacks == std::vector<std::size_t>{0, 1, 2, 2, 3});
}

TEST_CASE("different units each get an icon, as in EA's queue", "[build_queue_stacking]") {
    const Stacked stacked = stack({ranger, missileDefender, crusader});
    REQUIRE(stacked.stacks.size() == 3);
    for (const BuildQueueStack& buildQueueStack: stacked.stacks)
        CHECK(buildQueueStack.count == 1);
}

TEST_CASE("an empty queue has no icons", "[build_queue_stacking]") {
    CHECK(stack({}).stacks.empty());
}

TEST_CASE("the count on an icon: none for one entry, x and the count for more", "[build_queue_stacking]") {
    const BuildQueueStacking buildQueueStacking;
    CHECK(buildQueueStacking.countText(1).empty());
    CHECK(buildQueueStacking.countText(2) == L"x2");
    CHECK(buildQueueStacking.countText(5) == L"x5");
    CHECK(buildQueueStacking.countText(9) == L"x9");
}
