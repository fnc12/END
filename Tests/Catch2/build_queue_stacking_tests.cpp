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
    constexpr unsigned int humvee = 202;

    // The icons of a queue and, for each entry, the icon it went into.
    struct Stacked {
        std::vector<BuildQueueStack> stacks;
        std::vector<std::size_t> entryStacks;
    };

    // count entries of one unit, appended to queue.
    void append(std::vector<std::optional<unsigned int>>& queue, unsigned int unitTemplateId, int count) {
        for (int index = 0; index < count; ++index) {
            queue.push_back(unitTemplateId);
        }
    }

    Stacked stack(const std::vector<std::optional<unsigned int>>& queue) {
        const BuildQueueStacking buildQueueStacking;
        Stacked stacked;
        for (const std::optional<unsigned int>& unitTemplateId: queue) {
            stacked.entryStacks.push_back(buildQueueStacking.add(stacked.stacks, unitTemplateId));
        }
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
    for (const BuildQueueStack& buildQueueStack: stacked.stacks) {
        CHECK(buildQueueStack.count == 1);
    }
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

// GeneralsX @feature fnc12 16/12/2026 The queue takes more than EA's 9 entries (money is its limit, owner 16/12/2026).
TEST_CASE("10 Crusaders, 5 Humvees and 8 Crusaders are three icons x10, x5, x8 in that order",
          "[build_queue_stacking]") {
    std::vector<std::optional<unsigned int>> queue;
    append(queue, crusader, 10);
    append(queue, humvee, 5);
    append(queue, crusader, 8);
    const Stacked stacked = stack(queue);
    REQUIRE(stacked.stacks.size() == 3);
    CHECK(stacked.stacks.at(0).unitTemplateId == crusader);
    CHECK(stacked.stacks.at(0).count == 10);
    CHECK(stacked.stacks.at(1).unitTemplateId == humvee);
    CHECK(stacked.stacks.at(1).count == 5);
    CHECK(stacked.stacks.at(2).unitTemplateId == crusader);
    CHECK(stacked.stacks.at(2).count == 8);
    CHECK(stacked.entryStacks.at(9) == 0);
    CHECK(stacked.entryStacks.at(10) == 1);
    CHECK(stacked.entryStacks.at(15) == 2);
    CHECK(stacked.entryStacks.at(22) == 2);
}

TEST_CASE("an icon holds 999 entries: the 1000th of the same unit starts the next icon", "[build_queue_stacking]") {
    CHECK(BuildQueueStacking::maxStackCount == 999);
    std::vector<std::optional<unsigned int>> queue;
    append(queue, crusader, 999);
    Stacked stacked = stack(queue);
    REQUIRE(stacked.stacks.size() == 1);
    CHECK(stacked.stacks.at(0).count == 999);

    append(queue, crusader, 1);
    stacked = stack(queue);
    REQUIRE(stacked.stacks.size() == 2);
    CHECK(stacked.stacks.at(0).count == 999);
    CHECK(stacked.stacks.at(1).unitTemplateId == crusader);
    CHECK(stacked.stacks.at(1).count == 1);
    CHECK(stacked.entryStacks.at(999) == 1);

    append(queue, crusader, 998);
    append(queue, humvee, 1);
    stacked = stack(queue);
    REQUIRE(stacked.stacks.size() == 3);
    CHECK(stacked.stacks.at(1).count == 999);
    CHECK(stacked.stacks.at(2).unitTemplateId == humvee);
}

TEST_CASE("the count of a full icon is x999", "[build_queue_stacking]") {
    const BuildQueueStacking buildQueueStacking;
    CHECK(buildQueueStacking.countText(10) == L"x10");
    CHECK(buildQueueStacking.countText(999) == L"x999");
}
