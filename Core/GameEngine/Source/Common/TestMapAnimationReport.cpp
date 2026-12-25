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

#include "Common/TestMapAnimationReport.h"

#include "Common/DrawModule.h"
#include "Common/TestMapListParser.h"
#include "GameClient/Display.h"
#include "GameClient/Drawable.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"

#include <format>
#include <iostream>
#include <string>

TestMapAnimationReport::TestMapAnimationReport(const TestMapListParser& testMapListParser) :
    testMapListParser(testMapListParser) {}

void TestMapAnimationReport::print(std::string_view animationNames) const {
    for (const std::string& animationName: this->testMapListParser.items(animationNames)) {
        const Int frameCount =
            TheDisplay != nullptr ? TheDisplay->getAnimationFrameCount(AsciiString(animationName.c_str())) : -1;
        std::cerr << std::format("TEST_MAP animation name={} found={} frames={:d}\n",
                                 animationName.c_str(),
                                 frameCount >= 0 ? "yes" : "no",
                                 frameCount);
    }
}

void TestMapAnimationReport::printObject(const Object& animatedObject) const {
    const Drawable* objectDrawable = animatedObject.getDrawable();
    if (objectDrawable == nullptr) {
        return;
    }
    for (const DrawModule* const* drawModule = objectDrawable->getDrawModules(); *drawModule != nullptr; ++drawModule) {
        const ObjectDrawInterface* objectDrawInterface = (*drawModule)->getObjectDrawInterface();
        if (objectDrawInterface == nullptr) {
            continue;
        }
        const AsciiString animationName = objectDrawInterface->clientOnly_getCurrentAnimationName();
        std::cerr << std::format("TEST_MAP object_animation name={} id={:d} frame={:d} animation={}\n",
                                 animatedObject.getName().isEmpty() ? "-" : animatedObject.getName().str(),
                                 UnsignedInt(animatedObject.getID()),
                                 TheGameLogic->getFrame(),
                                 animationName.isEmpty() ? "-" : animationName.str());
    }
}
