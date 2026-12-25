/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/TestMapProjectileReport.h"

#include "Common/TestMapListParser.h"
#include "Common/ThingTemplate.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Object.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

TestMapProjectileReport::TestMapProjectileReport(const AsciiString& projectiles,
                                                 const TestMapListParser& testMapListParser) :
    projectiles(projectiles),
    testMapListParser(testMapListParser) {}

void TestMapProjectileReport::print(UnsignedInt frame) {
    const std::vector<std::string> names = this->testMapListParser.items(this->projectiles.str());
    std::map<UnsignedInt, TestMapProjectileSighting> sightings;
    for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
        if (std::find(names.begin(), names.end(), std::string(object->getTemplate()->getName().str())) == names.end()) {
            continue;
        }
        TestMapProjectileSighting sighting;
        sighting.frame = frame;
        sighting.templateName = object->getTemplate()->getName().str();
        sighting.launcher = UnsignedInt(object->getProducerID());
        sighting.position = *object->getPosition();
        const AIUpdateInterface* aiUpdateInterface = object->getAIUpdateInterface();
        if (const Object* victim = aiUpdateInterface != nullptr ? aiUpdateInterface->getCurrentVictim() : nullptr) {
            sighting.victim = UnsignedInt(victim->getID());
            sighting.target = *victim->getPosition();
            sighting.targetRadius = victim->getGeometryInfo().getBoundingCircleRadius();
        } else if (aiUpdateInterface != nullptr && aiUpdateInterface->getGoalPosition() != nullptr) {
            sighting.target = *aiUpdateInterface->getGoalPosition();
        }
        std::cerr << std::format(
            "TEST_MAP projectile frame={:d} id={:d} template={} launcher={:d} x={:.1f} y={:.1f} z={:.1f} victim={:d}"
            " target={:.1f},{:.1f},{:.1f}\n",
            frame,
            UnsignedInt(object->getID()),
            sighting.templateName.c_str(),
            sighting.launcher,
            sighting.position.x,
            sighting.position.y,
            sighting.position.z,
            sighting.victim,
            sighting.target.x,
            sighting.target.y,
            sighting.target.z);
        sightings[UnsignedInt(object->getID())] = sighting;
    }
    for (const auto& [id, sighting]: this->projectileSightings) {
        if (sightings.count(id) != 0) {
            continue;
        }
        const Real deltaX = sighting.position.x - sighting.target.x;
        const Real deltaY = sighting.position.y - sighting.target.y;
        const Real distance = sqrtf(deltaX * deltaX + deltaY * deltaY) - sighting.targetRadius;
        std::cerr << std::format("TEST_MAP projectile_end frame={:d} id={:d} template={} launcher={:d} x={:.1f} "
                                 "y={:.1f} z={:.1f} victim={:d}"
                                 " target={:.1f},{:.1f},{:.1f} target_radius={:.1f} distance_to_target={:.1f}\n",
                                 sighting.frame,
                                 id,
                                 sighting.templateName.c_str(),
                                 sighting.launcher,
                                 sighting.position.x,
                                 sighting.position.y,
                                 sighting.position.z,
                                 sighting.victim,
                                 sighting.target.x,
                                 sighting.target.y,
                                 sighting.target.z,
                                 sighting.targetRadius,
                                 distance < 0.0f ? 0.0f : distance);
    }
    this->projectileSightings = std::move(sightings);
}
