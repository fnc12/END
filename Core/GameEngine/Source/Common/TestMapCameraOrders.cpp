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

#include "Common/TestMapCameraOrders.h"

#include "Common/TestMapListParser.h"
#include "GameClient/View.h"
#include "GameLogic/Object.h"
#include "GameLogic/ScriptEngine.h"
#include "GameLogic/TerrainLogic.h"

#include <cstdlib>
#include <format>
#include <iostream>
#include <string>
#include <vector>

TestMapCameraOrders::TestMapCameraOrders(const AsciiString& lookAt,
                                         const AsciiString& cameraAt,
                                         const TestMapListParser& testMapListParser) :
    lookAt(lookAt), cameraAt(cameraAt), testMapListParser(testMapListParser) {}

void TestMapCameraOrders::lookAtObjects(UnsignedInt frame) const {
    for (const std::vector<std::string>& order: this->testMapListParser.orders(this->lookAt.str())) {
        if ((order.size() != 2 && order.size() != 5) || static_cast<UnsignedInt>(atoi(order.at(1).c_str())) != frame) {
            continue;
        }
        const Object* object =
            TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(0).c_str())) : nullptr;
        if (object == nullptr || TheTacticalView == nullptr) {
            std::cerr << std::format("TEST_MAP error: -testMapLookAt '{}': no such object\n", order.at(0).c_str());
            continue;
        }
        Coord3D position = *object->getPosition();
        Real zoom = 1.0f;
        if (order.size() == 5) {
            position.x += static_cast<Real>(atof(order.at(2).c_str()));
            position.y += static_cast<Real>(atof(order.at(3).c_str()));
            zoom = static_cast<Real>(atof(order.at(4).c_str()));
        }
        TheTacticalView->setZoom(zoom);
        TheTacticalView->lookAt(&position);
        std::cerr << std::format("TEST_MAP look_at frame={:d} object={} x={:.1f} y={:.1f} zoom={:.2f}\n",
                                 frame,
                                 order.at(0).c_str(),
                                 position.x,
                                 position.y,
                                 zoom);
    }
}

void TestMapCameraOrders::moveCamera(UnsignedInt frame) const {
    for (const std::vector<std::string>& order: this->testMapListParser.orders(this->cameraAt.str())) {
        if (order.size() < 3 || order.size() > 5 || static_cast<UnsignedInt>(atoi(order.at(2).c_str())) != frame) {
            continue;
        }
        if (TheTacticalView == nullptr) {
            std::cerr << "TEST_MAP error: -testMapCameraAt: no tactical view\n";
            continue;
        }
        Coord3D position;
        position.x = static_cast<Real>(atof(order.at(0).c_str()));
        position.y = static_cast<Real>(atof(order.at(1).c_str()));
        position.z = TheTerrainLogic ? TheTerrainLogic->getGroundHeight(position.x, position.y) : 0.0f;
        const Real zoom = order.size() >= 4 ? static_cast<Real>(atof(order.at(3).c_str())) : 1.0f;
        TheTacticalView->setZoom(zoom);
        if (order.size() == 5) {
            TheTacticalView->setAngle(static_cast<Real>(atof(order.at(4).c_str())) * PI / 180.0f);
        }
        TheTacticalView->lookAt(&position);
        std::cerr << std::format("TEST_MAP camera_at frame={:d} x={:.1f} y={:.1f} zoom={:.2f}",
                                 frame,
                                 position.x,
                                 position.y,
                                 zoom);
        if (order.size() == 5) {
            std::cerr << std::format(" angle={:.1f}", atof(order.at(4).c_str()));
        }
        std::cerr << "\n";
    }
}
