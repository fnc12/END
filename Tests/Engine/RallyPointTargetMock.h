#pragma once

#include "GameLogic/RallyPointTarget.h"

#include <ostream>
#include <variant>
#include <vector>

// RallyPointTarget for the tests: records every call in `calls`; each answer is its public field.
class RallyPointTargetMock final : public RallyPointTarget {
  public:
    struct ExistsCall {
        bool operator==(const ExistsCall&) const = default;
    };

    struct GetIDCall {
        bool operator==(const GetIDCall&) const = default;
    };

    struct GetPositionCall {
        bool operator==(const GetPositionCall&) const = default;
    };

    struct IsStructureCall {
        bool operator==(const IsStructureCall&) const = default;
    };

    struct IsRallyingObjectCall {
        bool operator==(const IsRallyingObjectCall&) const = default;
    };

    struct IsEnemyOfRallyingObjectCall {
        bool operator==(const IsEnemyOfRallyingObjectCall&) const = default;
    };

    struct HasContainCall {
        bool operator==(const HasContainCall&) const = default;
    };

    struct CanBeEnteredByRallyingObjectCall {
        bool operator==(const CanBeEnteredByRallyingObjectCall&) const = default;
    };

    struct CanBeAttackedByRallyingObjectCall {
        bool operator==(const CanBeAttackedByRallyingObjectCall&) const = default;
    };

    struct GetContainMaxCall {
        bool operator==(const GetContainMaxCall&) const = default;
    };

    struct GetSlotsInUseCall {
        bool operator==(const GetSlotsInUseCall&) const = default;
    };

    struct GetSlotsWantedByObjectsWantingToEnterCall {
        bool operator==(const GetSlotsWantedByObjectsWantingToEnterCall&) const = default;
    };

    struct GetSlotsOfRallyingObjectCall {
        bool operator==(const GetSlotsOfRallyingObjectCall&) const = default;
    };

    using Call = std::variant<ExistsCall,
                              GetIDCall,
                              GetPositionCall,
                              IsStructureCall,
                              IsRallyingObjectCall,
                              IsEnemyOfRallyingObjectCall,
                              HasContainCall,
                              CanBeEnteredByRallyingObjectCall,
                              CanBeAttackedByRallyingObjectCall,
                              GetContainMaxCall,
                              GetSlotsInUseCall,
                              GetSlotsWantedByObjectsWantingToEnterCall,
                              GetSlotsOfRallyingObjectCall>;

    // The calls in the order they were made; the getters are const (as the interface's), the record is not.
    mutable std::vector<Call> calls;

    // A live building of nobody's, empty, with no contain module, unless a test says otherwise.
    bool existing = true;
    ObjectID id = INVALID_ID;
    Coord3D position = {0.0f, 0.0f, 0.0f};
    bool structure = true;
    bool rallyingObject = false;
    bool enemyOfRallyingObject = false;
    bool contain = false;
    bool enterableByRallyingObject = false;
    bool attackableByRallyingObject = false;
    Int containMax = 0;
    Int slotsInUse = 0;
    Int slotsWantedByObjectsWantingToEnter = 0;
    Int slotsOfRallyingObject = 1;

    bool exists() const override;
    ObjectID getID() const override;
    Coord3D getPosition() const override;
    bool isStructure() const override;
    bool isRallyingObject() const override;
    bool isEnemyOfRallyingObject() const override;
    bool hasContain() const override;
    bool canBeEnteredByRallyingObject() const override;
    bool canBeAttackedByRallyingObject() const override;
    Int getContainMax() const override;
    Int getSlotsInUse() const override;
    Int getSlotsWantedByObjectsWantingToEnter() const override;
    Int getSlotsOfRallyingObject() const override;
};

// A call by its name ("GetSlotsInUseCall"), so a failed check of the call list prints it.
std::ostream& operator<<(std::ostream& stream, const RallyPointTargetMock::Call& call);
