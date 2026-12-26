// RallyPointTargetRule (GameLogic/RallyPointTargetRule.h): a factory's rally point on a building. One test case per
// function, a section per branch; the building is a RallyPointTargetMock and each test asserts its whole call list.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "GameLogic/RallyPointTargetRule.h"
#include "RallyPointTargetMock.h"

#include <vector>

namespace {
    using Call = RallyPointTargetMock::Call;

    void checkOrder(const ProducedUnitRallyOrder& order,
                    ProducedUnitRallyOrderType expectedType,
                    const Coord3D& expectedPosition,
                    ObjectID expectedTargetID) {
        CHECK(order.type == expectedType);
        CHECK(order.position.x == expectedPosition.x);
        CHECK(order.position.y == expectedPosition.y);
        CHECK(order.position.z == expectedPosition.z);
        CHECK(order.targetID == expectedTargetID);
    }
}  // namespace

TEST_CASE("RallyPointTargetRule", "[canBeRallyPointTarget]") {
    const RallyPointTargetRule rallyPointTargetRule;
    RallyPointTargetMock rallyPointTarget;

    SECTION("gone or dead: no") {
        rallyPointTarget.existing = false;

        CHECK_FALSE(rallyPointTargetRule.canBeRallyPointTarget(rallyPointTarget));
        const std::vector<Call> expectedCalls = {RallyPointTargetMock::ExistsCall{}};
        CHECK(rallyPointTarget.calls == expectedCalls);
    }
    SECTION("not a building (a unit, a transport): no") {
        rallyPointTarget.structure = false;

        CHECK_FALSE(rallyPointTargetRule.canBeRallyPointTarget(rallyPointTarget));
        const std::vector<Call> expectedCalls = {RallyPointTargetMock::ExistsCall{},
                                                 RallyPointTargetMock::IsStructureCall{}};
        CHECK(rallyPointTarget.calls == expectedCalls);
    }
    SECTION("the factory itself: no") {
        rallyPointTarget.rallyingObject = true;
        rallyPointTarget.contain = true;

        CHECK_FALSE(rallyPointTargetRule.canBeRallyPointTarget(rallyPointTarget));
        const std::vector<Call> expectedCalls = {RallyPointTargetMock::ExistsCall{},
                                                 RallyPointTargetMock::IsStructureCall{},
                                                 RallyPointTargetMock::IsRallyingObjectCall{}};
        CHECK(rallyPointTarget.calls == expectedCalls);
    }
    SECTION("an enemy's building: yes, contain module or not") {
        rallyPointTarget.enemyOfRallyingObject = true;

        CHECK(rallyPointTargetRule.canBeRallyPointTarget(rallyPointTarget));
        const std::vector<Call> expectedCalls = {RallyPointTargetMock::ExistsCall{},
                                                 RallyPointTargetMock::IsStructureCall{},
                                                 RallyPointTargetMock::IsRallyingObjectCall{},
                                                 RallyPointTargetMock::IsEnemyOfRallyingObjectCall{}};
        CHECK(rallyPointTarget.calls == expectedCalls);
    }
    SECTION("an own, allied or civilian building with a contain module (a bunker, a tunnel): yes") {
        rallyPointTarget.contain = true;

        CHECK(rallyPointTargetRule.canBeRallyPointTarget(rallyPointTarget));
        const std::vector<Call> expectedCalls = {RallyPointTargetMock::ExistsCall{},
                                                 RallyPointTargetMock::IsStructureCall{},
                                                 RallyPointTargetMock::IsRallyingObjectCall{},
                                                 RallyPointTargetMock::IsEnemyOfRallyingObjectCall{},
                                                 RallyPointTargetMock::HasContainCall{}};
        CHECK(rallyPointTarget.calls == expectedCalls);
    }
    SECTION("an own building with nothing to enter (a power plant): no, the rally point goes on the ground") {
        CHECK_FALSE(rallyPointTargetRule.canBeRallyPointTarget(rallyPointTarget));
        const std::vector<Call> expectedCalls = {RallyPointTargetMock::ExistsCall{},
                                                 RallyPointTargetMock::IsStructureCall{},
                                                 RallyPointTargetMock::IsRallyingObjectCall{},
                                                 RallyPointTargetMock::IsEnemyOfRallyingObjectCall{},
                                                 RallyPointTargetMock::HasContainCall{}};
        CHECK(rallyPointTarget.calls == expectedCalls);
    }
}

TEST_CASE("RallyPointTargetRule", "[orderFor]") {
    const RallyPointTargetRule rallyPointTargetRule;
    RallyPointTargetMock rallyPointTarget;
    rallyPointTarget.id = static_cast<ObjectID>(42);
    rallyPointTarget.position = {300.0f, 400.0f, 10.0f};
    const Coord3D rallyPoint = {310.0f, 390.0f, 11.0f};

    SECTION("the building is gone: move to where it was") {
        rallyPointTarget.existing = false;

        const ProducedUnitRallyOrder order = rallyPointTargetRule.orderFor(rallyPointTarget, rallyPoint);

        checkOrder(order, ProducedUnitRallyOrderType::moveToPosition, rallyPoint, INVALID_ID);
        const std::vector<Call> expectedCalls = {RallyPointTargetMock::ExistsCall{}};
        CHECK(rallyPointTarget.calls == expectedCalls);
    }
    SECTION("an enemy's building the unit can attack: attack it") {
        rallyPointTarget.enemyOfRallyingObject = true;
        rallyPointTarget.attackableByRallyingObject = true;

        const ProducedUnitRallyOrder order = rallyPointTargetRule.orderFor(rallyPointTarget, rallyPoint);

        checkOrder(order, ProducedUnitRallyOrderType::attackObject, rallyPointTarget.position, rallyPointTarget.id);
        const std::vector<Call> expectedCalls = {RallyPointTargetMock::ExistsCall{},
                                                 RallyPointTargetMock::GetPositionCall{},
                                                 RallyPointTargetMock::IsEnemyOfRallyingObjectCall{},
                                                 RallyPointTargetMock::CanBeAttackedByRallyingObjectCall{},
                                                 RallyPointTargetMock::GetIDCall{}};
        CHECK(rallyPointTarget.calls == expectedCalls);
    }
    SECTION("an enemy's building the unit cannot attack (a dozer): move to it") {
        rallyPointTarget.enemyOfRallyingObject = true;

        const ProducedUnitRallyOrder order = rallyPointTargetRule.orderFor(rallyPointTarget, rallyPoint);

        checkOrder(order, ProducedUnitRallyOrderType::moveToPosition, rallyPointTarget.position, INVALID_ID);
        const std::vector<Call> expectedCalls = {RallyPointTargetMock::ExistsCall{},
                                                 RallyPointTargetMock::GetPositionCall{},
                                                 RallyPointTargetMock::IsEnemyOfRallyingObjectCall{},
                                                 RallyPointTargetMock::CanBeAttackedByRallyingObjectCall{}};
        CHECK(rallyPointTarget.calls == expectedCalls);
    }
    SECTION("a building the unit may not enter (full, a vehicle at a bunker, no longer an enemy's): move to it") {
        rallyPointTarget.contain = true;

        const ProducedUnitRallyOrder order = rallyPointTargetRule.orderFor(rallyPointTarget, rallyPoint);

        checkOrder(order, ProducedUnitRallyOrderType::moveToPosition, rallyPointTarget.position, INVALID_ID);
        const std::vector<Call> expectedCalls = {RallyPointTargetMock::ExistsCall{},
                                                 RallyPointTargetMock::GetPositionCall{},
                                                 RallyPointTargetMock::IsEnemyOfRallyingObjectCall{},
                                                 RallyPointTargetMock::CanBeEnteredByRallyingObjectCall{}};
        CHECK(rallyPointTarget.calls == expectedCalls);
    }

    const std::vector<Call> roomCalls = {RallyPointTargetMock::ExistsCall{},
                                         RallyPointTargetMock::GetPositionCall{},
                                         RallyPointTargetMock::IsEnemyOfRallyingObjectCall{},
                                         RallyPointTargetMock::CanBeEnteredByRallyingObjectCall{},
                                         RallyPointTargetMock::GetContainMaxCall{},
                                         RallyPointTargetMock::GetSlotsInUseCall{},
                                         RallyPointTargetMock::GetSlotsWantedByObjectsWantingToEnterCall{},
                                         RallyPointTargetMock::GetSlotsOfRallyingObjectCall{}};

    SECTION("room left after those on their way in: enter it") {
        rallyPointTarget.enterableByRallyingObject = true;
        rallyPointTarget.containMax = 5;
        rallyPointTarget.slotsInUse = 2;
        rallyPointTarget.slotsWantedByObjectsWantingToEnter = 2;

        const ProducedUnitRallyOrder order = rallyPointTargetRule.orderFor(rallyPointTarget, rallyPoint);

        checkOrder(order, ProducedUnitRallyOrderType::enterContainer, rallyPointTarget.position, rallyPointTarget.id);
        std::vector<Call> expectedCalls = roomCalls;
        expectedCalls.push_back(RallyPointTargetMock::GetIDCall{});
        CHECK(rallyPointTarget.calls == expectedCalls);
    }
    SECTION("those on their way in fill it (the 6th of a bunker of 5, the 5th still walking): move next to it") {
        rallyPointTarget.enterableByRallyingObject = true;
        rallyPointTarget.containMax = 5;
        rallyPointTarget.slotsInUse = 4;
        rallyPointTarget.slotsWantedByObjectsWantingToEnter = 1;

        const ProducedUnitRallyOrder order = rallyPointTargetRule.orderFor(rallyPointTarget, rallyPoint);

        checkOrder(order, ProducedUnitRallyOrderType::moveToPosition, rallyPointTarget.position, INVALID_ID);
        CHECK(rallyPointTarget.calls == roomCalls);
    }
    SECTION("a unit taking more than one slot that no longer fits: move next to it") {
        rallyPointTarget.enterableByRallyingObject = true;
        rallyPointTarget.containMax = 8;
        rallyPointTarget.slotsInUse = 6;
        rallyPointTarget.slotsOfRallyingObject = 3;

        const ProducedUnitRallyOrder order = rallyPointTargetRule.orderFor(rallyPointTarget, rallyPoint);

        checkOrder(order, ProducedUnitRallyOrderType::moveToPosition, rallyPointTarget.position, INVALID_ID);
        CHECK(rallyPointTarget.calls == roomCalls);
    }
    SECTION("a container that does not count its room: enter it") {
        rallyPointTarget.enterableByRallyingObject = true;
        rallyPointTarget.containMax = -1;

        const ProducedUnitRallyOrder order = rallyPointTargetRule.orderFor(rallyPointTarget, rallyPoint);

        checkOrder(order, ProducedUnitRallyOrderType::enterContainer, rallyPointTarget.position, rallyPointTarget.id);
        const std::vector<Call> expectedCalls = {RallyPointTargetMock::ExistsCall{},
                                                 RallyPointTargetMock::GetPositionCall{},
                                                 RallyPointTargetMock::IsEnemyOfRallyingObjectCall{},
                                                 RallyPointTargetMock::CanBeEnteredByRallyingObjectCall{},
                                                 RallyPointTargetMock::GetContainMaxCall{},
                                                 RallyPointTargetMock::GetIDCall{}};
        CHECK(rallyPointTarget.calls == expectedCalls);
    }
}
