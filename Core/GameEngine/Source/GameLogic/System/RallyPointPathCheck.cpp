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

#include "GameLogic/RallyPointPathCheck.h"

#include "Common/NameKeyGenerator.h"
#include "Common/ThingTemplate.h"
#include "GameClient/ControlBar.h"
#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/Locomotor.h"
#include "GameLogic/Object.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/UpdateModule.h"

RallyPointPathCheck::RallyPointPathCheck(Object& producer) : producer(producer) {}

Bool RallyPointPathCheck::pathExists(const Coord3D& destination) const {
    if (soldierPathExists(destination)) {
        return TRUE;
    }
    if (TheControlBar == nullptr) {
        return FALSE;
    }
    const CommandSet* commandSet = TheControlBar->findCommandSet(producer.getCommandSetString());
    if (commandSet == nullptr) {
        return FALSE;
    }
    Coord3D start = *producer.getPosition();
    if (const ExitInterface* exitInterface = producer.getObjectExitInterface()) {
        Coord3D exitPosition;
        if (exitInterface->getExitPosition(exitPosition)) {
            start = exitPosition;
        }
    }
    for (Int slot = 0; slot < MAX_COMMANDS_PER_SET; ++slot) {
        const CommandButton* button = commandSet->getCommandButton(slot);
        if (button == nullptr || button->getCommandType() != GUI_COMMAND_UNIT_BUILD ||
            button->getThingTemplate() == nullptr) {
            continue;
        }
        const ThingTemplate& unit = *static_cast<const ThingTemplate*>(button->getThingTemplate()->getFinalOverride());
        if (producedUnitPathExists(unit, start, destination)) {
            return TRUE;
        }
    }
    return FALSE;
}

// The game's own check, as it was: the basic soldier's locomotor from the building.
Bool RallyPointPathCheck::soldierPathExists(const Coord3D& destination) const {
    LocomotorSet locomotorSet;
    locomotorSet.addLocomotor(TheLocomotorStore->findLocomotorTemplate(NAMEKEY("BasicHumanLocomotor")));
    return TheAI->pathfinder()->clientSafeQuickDoesPathExist(locomotorSet, producer.getPosition(), &destination);
}

Bool RallyPointPathCheck::producedUnitPathExists(const ThingTemplate& unit,
                                                 const Coord3D& start,
                                                 const Coord3D& destination) const {
    const ModuleInfo& behaviors = unit.getBehaviorModuleInfo();
    for (Int index = 0; index < behaviors.getCount(); ++index) {
        const ModuleData* data = behaviors.getNthData(index);
        if (data == nullptr || !data->isAiModuleData()) {
            continue;
        }
        const LocomotorTemplateVector* locomotors =
            static_cast<const AIUpdateModuleData*>(data)->findLocomotorTemplateVector(LOCOMOTORSET_NORMAL);
        if (locomotors == nullptr || locomotors->empty()) {
            return FALSE;
        }
        LocomotorSet locomotorSet;
        for (const LocomotorTemplate* locomotor: *locomotors) {
            locomotorSet.addLocomotor(locomotor);
        }
        return TheAI->pathfinder()->clientSafeQuickDoesPathExist(locomotorSet, &start, &destination);
    }
    return FALSE;
}
