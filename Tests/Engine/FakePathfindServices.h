#pragma once

#include "GameLogic/AIPathfind.h"

// END @build fnc12 17/12/2026 The pathfinder's services for the tests: finds no path and counts the requests. Given to
// the classes that take a PathfindServicesInterface& (PathfindRequestQueue) instead of the real Pathfinder.
class FakePathfindServices : public PathfindServicesInterface {
  public:
    Int requestCount = 0;

    Path* findPath(Object* obj, const LocomotorSet& locomotorSet, const Coord3D* from, const Coord3D* to) override {
        ++this->requestCount;
        return nullptr;
    }

    Path* findClosestPath(Object* obj,
                          const LocomotorSet& locomotorSet,
                          const Coord3D* from,
                          Coord3D* to,
                          Bool blocked,
                          Real pathCostMultiplier,
                          Bool moveAllies) override {
        ++this->requestCount;
        return nullptr;
    }

    Path* findAttackPath(const Object* obj,
                         const LocomotorSet& locomotorSet,
                         const Coord3D* from,
                         const Object* victim,
                         const Coord3D* victimPos,
                         const Weapon* weapon) override {
        ++this->requestCount;
        return nullptr;
    }

    Path* patchPath(const Object* obj, const LocomotorSet& locomotorSet, Path* originalPath, Bool blocked) override {
        ++this->requestCount;
        return nullptr;
    }

    Path* findSafePath(const Object* obj,
                       const LocomotorSet& locomotorSet,
                       const Coord3D* from,
                       const Coord3D* repulsorPos1,
                       const Coord3D* repulsorPos2,
                       Real repulsorRadius) override {
        ++this->requestCount;
        return nullptr;
    }
};
