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

#include "Common/TestMapTrackedObjectReport.h"

#include "Common/Player.h"
#include "Common/Team.h"
#include "Common/TestMapListParser.h"
#include "Common/ThingTemplate.h"
#include "GameClient/Drawable.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Object.h"
#include "GameLogic/TerrainLogic.h"

#include <algorithm>
#include <format>
#include <iostream>
#include <string>
#include <vector>

TestMapTrackedObjectReport::TestMapTrackedObjectReport(const AsciiString& listObjects,
                                                       const TestMapListParser& testMapListParser) :
    listObjects(listObjects),
    testMapListParser(testMapListParser) {}

void TestMapTrackedObjectReport::print(UnsignedInt frame) const {
    const std::vector<std::string> names = this->testMapListParser.items(this->listObjects.str());
    for (Object* object = TheGameLogic->getFirstObject(); object != nullptr; object = object->getNextObject()) {
        if (std::find(names.begin(), names.end(), object->getTemplate()->getName().str()) == names.end()) {
            continue;
        }
        const Coord3D& position = *object->getPosition();
        // z=, ground_z= and water_z= (the terrain's and the water's height there,
        // the water's 0 where there is none): a dying ship sinks under the water, a wreck on land stays on the ground.
        Real waterZ = 0.0f;
        Real groundZ = 0.0f;
        const Bool overWater =
            TheTerrainLogic != nullptr && TheTerrainLogic->isUnderwater(position.x, position.y, &waterZ, &groundZ);
        if (!overWater) {
            waterZ = 0.0f;
            groundZ = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight(position.x, position.y) : 0.0f;
        }
        const Player* player = object->getControllingPlayer();
        const ContainModuleInterface* contain = object->getContain();
        const Team* team = object->getTeam();
        // model_conditions=: the drawable's model condition flags by name, joined
        // with "+" ("-": none or no drawable), what a script's NAMED_SET_MODEL_CONDITION changed.
        std::string modelConditions;
        if (const Drawable* drawable = object->getDrawable()) {
            const ModelConditionFlags& flags = drawable->getModelConditionFlags();
            for (Int bit = 0; bit < ModelConditionFlags::NumBits; ++bit) {
                if (const char* name = flags.getBitNameIfSet(bit)) {
                    if (!modelConditions.empty()) {
                        modelConditions += '+';
                    }
                    modelConditions += name;
                }
            }
        }
        if (modelConditions.empty()) {
            modelConditions = "-";
        }
        // using_ability=: the object is using a special ability
        // (OBJECT_STATUS_IS_USING_ABILITY: SpecialAbilityUpdate::startPreparation set it, a capture has begun).
        std::cerr << std::format(
            "TEST_MAP track_object frame={:d} id={:d} template={} player_name='{}' x={:.1f} y={:.1f} over_water={} "
            "contained={} passengers={:d} team='{}' z={:.1f} ground_z={:.1f} water_z={:.1f} using_ability={} "
            "model_conditions={}\n",
            frame,
            UnsignedInt(object->getID()),
            object->getTemplate()->getName().str(),
            player != nullptr ? TheNameKeyGenerator->keyToName(player->getPlayerNameKey()).str() : "-",
            position.x,
            position.y,
            overWater ? "yes" : "no",
            object->getContainedBy() != nullptr ? "yes" : "no",
            contain != nullptr ? UnsignedInt(contain->getContainCount()) : 0u,
            team != nullptr ? team->getName().str() : "-",
            position.z,
            groundZ,
            waterZ,
            object->testStatus(OBJECT_STATUS_IS_USING_ABILITY) ? "yes" : "no",
            modelConditions.c_str());
    }
}
