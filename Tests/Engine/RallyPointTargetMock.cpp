#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "RallyPointTargetMock.h"

#include <array>

bool RallyPointTargetMock::exists() const {
    this->calls.push_back(ExistsCall{});
    return this->existing;
}

ObjectID RallyPointTargetMock::getID() const {
    this->calls.push_back(GetIDCall{});
    return this->id;
}

Coord3D RallyPointTargetMock::getPosition() const {
    this->calls.push_back(GetPositionCall{});
    return this->position;
}

bool RallyPointTargetMock::isStructure() const {
    this->calls.push_back(IsStructureCall{});
    return this->structure;
}

bool RallyPointTargetMock::isRallyingObject() const {
    this->calls.push_back(IsRallyingObjectCall{});
    return this->rallyingObject;
}

bool RallyPointTargetMock::isEnemyOfRallyingObject() const {
    this->calls.push_back(IsEnemyOfRallyingObjectCall{});
    return this->enemyOfRallyingObject;
}

bool RallyPointTargetMock::hasContain() const {
    this->calls.push_back(HasContainCall{});
    return this->contain;
}

bool RallyPointTargetMock::canBeEnteredByRallyingObject() const {
    this->calls.push_back(CanBeEnteredByRallyingObjectCall{});
    return this->enterableByRallyingObject;
}

bool RallyPointTargetMock::canBeAttackedByRallyingObject() const {
    this->calls.push_back(CanBeAttackedByRallyingObjectCall{});
    return this->attackableByRallyingObject;
}

Int RallyPointTargetMock::getContainMax() const {
    this->calls.push_back(GetContainMaxCall{});
    return this->containMax;
}

Int RallyPointTargetMock::getSlotsInUse() const {
    this->calls.push_back(GetSlotsInUseCall{});
    return this->slotsInUse;
}

Int RallyPointTargetMock::getSlotsWantedByObjectsWantingToEnter() const {
    this->calls.push_back(GetSlotsWantedByObjectsWantingToEnterCall{});
    return this->slotsWantedByObjectsWantingToEnter;
}

Int RallyPointTargetMock::getSlotsOfRallyingObject() const {
    this->calls.push_back(GetSlotsOfRallyingObjectCall{});
    return this->slotsOfRallyingObject;
}

std::ostream& operator<<(std::ostream& stream, const RallyPointTargetMock::Call& call) {
    // In the order of RallyPointTargetMock::Call's alternatives.
    const std::array<const char*, std::variant_size_v<RallyPointTargetMock::Call>> names = {
        "ExistsCall",
        "GetIDCall",
        "GetPositionCall",
        "IsStructureCall",
        "IsRallyingObjectCall",
        "IsEnemyOfRallyingObjectCall",
        "HasContainCall",
        "CanBeEnteredByRallyingObjectCall",
        "CanBeAttackedByRallyingObjectCall",
        "GetContainMaxCall",
        "GetSlotsInUseCall",
        "GetSlotsWantedByObjectsWantingToEnterCall",
        "GetSlotsOfRallyingObjectCall",
    };
    return stream << names.at(call.index());
}
