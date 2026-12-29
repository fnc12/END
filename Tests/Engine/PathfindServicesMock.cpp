#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "PathfindServicesMock.h"

// Every service finds no path and counts the request.
Path* PathfindServicesMock::findPath(Object* obj,
                                     const LocomotorSet& locomotorSet,
                                     const Coord3D* from,
                                     const Coord3D* to) {
    ++this->requestCount;
    return nullptr;
}

Path* PathfindServicesMock::findClosestPath(Object* obj,
                                            const LocomotorSet& locomotorSet,
                                            const Coord3D* from,
                                            Coord3D* to,
                                            Bool blocked,
                                            Real pathCostMultiplier,
                                            Bool moveAllies) {
    ++this->requestCount;
    return nullptr;
}

Path* PathfindServicesMock::findAttackPath(const Object* obj,
                                           const LocomotorSet& locomotorSet,
                                           const Coord3D* from,
                                           const Object* victim,
                                           const Coord3D* victimPos,
                                           const Weapon* weapon) {
    ++this->requestCount;
    return nullptr;
}

Path* PathfindServicesMock::patchPath(const Object* obj,
                                      const LocomotorSet& locomotorSet,
                                      Path* originalPath,
                                      Bool blocked) {
    ++this->requestCount;
    return nullptr;
}

Path* PathfindServicesMock::findSafePath(const Object* obj,
                                         const LocomotorSet& locomotorSet,
                                         const Coord3D* from,
                                         const Coord3D* repulsorPos1,
                                         const Coord3D* repulsorPos2,
                                         Real repulsorRadius) {
    ++this->requestCount;
    return nullptr;
}
