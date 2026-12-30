/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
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

#include "Common/TestMapDeathLog.h"

#include "Common/TestMapDeath.h"
#include "Common/TestMapPlayerName.h"
#include "Common/ThingTemplate.h"
#include "GameLogic/Damage.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"

#include <format>
#include <iostream>

TestMapDeathLog::TestMapDeathLog(const TestMapPlayerName& testMapPlayerName) : testMapPlayerName(testMapPlayerName) {}

std::string TestMapDeathLog::line(const TestMapDeath& testMapDeath) const {
    return std::format("TEST_MAP death frame={:d} victim={:d} template={} owner={} killer={:d} killer_template={} "
                       "x={:.1f} y={:.1f} killer_owner={} cost={:d} under_construction={}\n",
                       testMapDeath.frame,
                       testMapDeath.victimID,
                       testMapDeath.victimTemplate,
                       testMapDeath.ownerName,
                       testMapDeath.killerID,
                       testMapDeath.killerTemplate,
                       testMapDeath.x,
                       testMapDeath.y,
                       testMapDeath.killerOwnerName,
                       testMapDeath.cost,
                       testMapDeath.underConstruction ? "yes" : "no");
}

void TestMapDeathLog::print(const Object& object, const DamageInfo& damageInfo) const {
    TestMapDeath testMapDeath;
    testMapDeath.frame = TheGameLogic->getFrame();
    testMapDeath.victimID = UnsignedInt(object.getID());
    testMapDeath.victimTemplate = object.getTemplate()->getName().str();
    testMapDeath.ownerName = this->testMapPlayerName.of(object.getControllingPlayer()).str();
    testMapDeath.killerID = UnsignedInt(damageInfo.in.m_sourceID);
    testMapDeath.killerTemplate = "-";
    testMapDeath.killerOwnerName = "-";
    if (const Object* killerObject = TheGameLogic->findObjectByID(damageInfo.in.m_sourceID)) {
        testMapDeath.killerTemplate = killerObject->getTemplate()->getName().str();
        testMapDeath.killerOwnerName = this->testMapPlayerName.of(killerObject->getControllingPlayer()).str();
    }
    testMapDeath.cost = object.getTemplate()->calcCostToBuild(object.getControllingPlayer());
    testMapDeath.underConstruction = object.testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION);
    const Coord3D& position = *object.getPosition();
    testMapDeath.x = position.x;
    testMapDeath.y = position.y;
    std::cerr << this->line(testMapDeath);
}
