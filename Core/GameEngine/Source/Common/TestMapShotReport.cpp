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

#include "Common/TestMapShotReport.h"

#include "Common/TestMapListParser.h"
#include "Common/ThingTemplate.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/Weapon.h"

#include <algorithm>
#include <format>
#include <iostream>
#include <string>
#include <vector>

TestMapShotReport::TestMapShotReport(const AsciiString& shots, const TestMapListParser& testMapListParser) :
    shots(shots),
    testMapListParser(testMapListParser) {}

void TestMapShotReport::print() {
    const std::vector<std::string> names = this->testMapListParser.items(this->shots.str());
    for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
        if (std::find(names.begin(), names.end(), std::string(object->getTemplate()->getName().str())) == names.end()) {
            continue;
        }
        for (Int slot = PRIMARY_WEAPON; slot < WEAPONSLOT_COUNT; ++slot) {
            const Weapon* weapon = object->getWeaponInWeaponSlot(static_cast<WeaponSlotType>(slot));
            if (weapon == nullptr) {
                continue;
            }
            const std::pair<UnsignedInt, Int> key(UnsignedInt(object->getID()), slot);
            const UnsignedInt lastShotFrame = weapon->getLastShotFrame();
            const auto seen = this->lastShotFrames.find(key);
            if (seen != this->lastShotFrames.end() && seen->second != lastShotFrame) {
                std::cerr << std::format("TEST_MAP shot frame={:d} object={:d} template={} slot={:d} weapon={}\n",
                                         lastShotFrame,
                                         UnsignedInt(object->getID()),
                                         object->getTemplate()->getName().str(),
                                         slot + 1,
                                         weapon->getName().str());
            }
            this->lastShotFrames[key] = lastShotFrame;
        }
    }
}
