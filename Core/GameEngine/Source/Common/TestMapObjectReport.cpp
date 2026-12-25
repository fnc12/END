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

#include "Common/TestMapObjectReport.h"

#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "GameClient/ControlBar.h"
#include "GameLogic/Armor.h"
#include "GameLogic/ArmorSet.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"

#include <format>
#include <iostream>

void TestMapObjectReport::print(const AsciiString& name) const {
    const ThingTemplate* master = TheThingFactory->findTemplate(name, FALSE);
    if (master == nullptr) {
        std::cerr << std::format("TEST_MAP object {} template=no\n", name.str());
        return;
    }
    const ThingTemplate* thingTemplate = static_cast<const ThingTemplate*>(master->getFinalOverride());
    Int placed = 0;
    for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
        if (object->getTemplate()->getName() == name) {
            ++placed;
        }
    }
    AsciiString builders;
    if (TheControlBar) {
        for (const ThingTemplate* candidateTemplate = TheThingFactory->firstTemplate(); candidateTemplate;
             candidateTemplate = candidateTemplate->friend_getNextTemplate()) {
            const ThingTemplate* finalTemplate =
                static_cast<const ThingTemplate*>(candidateTemplate->getFinalOverride());
            const CommandSet* commandSet = TheControlBar->findCommandSet(finalTemplate->friend_getCommandSetString());
            for (Int i = 0; commandSet && i < MAX_COMMANDS_PER_SET; ++i) {
                const CommandButton* button = commandSet->getCommandButton(i);
                if (button &&
                    (button->getCommandType() == GUI_COMMAND_UNIT_BUILD ||
                     button->getCommandType() == GUI_COMMAND_DOZER_CONSTRUCT) &&
                    button->getThingTemplate() && button->getThingTemplate()->getName() == name) {
                    AsciiString entry;
                    entry.format("%s%s:%d", builders.isEmpty() ? "" : ",", candidateTemplate->getName().str(), i + 1);
                    builders.concat(entry);
                }
            }
        }
    }
    const RGBColor* tint = thingTemplate->getColorTint();
    // What a map's INI may change of the game's object for its game (END-SANDWORM-PLAN.md 3.6): its modules
    // (AddModule) and the armor of its default armor set (Armor), as the share of small arms damage it takes.
    Real smallArmsDamage = 1.0f;
    if (const ArmorTemplateSet* armorTemplateSet = thingTemplate->findArmorTemplateSet(ArmorSetFlags())) {
        if (const ArmorTemplate* armorTemplate = armorTemplateSet->getArmorTemplate()) {
            smallArmsDamage = armorTemplate->adjustDamage(DAMAGE_SMALL_ARMS, 1.0f);
        }
    }
    std::cerr << std::format(
        "TEST_MAP object {} template=yes cost={:d} scale={:.3f} tint={:.3f},{:.3f},{:.3f} placed={:d} built_by={}"
        " behavior_modules={:d} small_arms_damage={:.3f}\n",
        name.str(),
        static_cast<Int>(thingTemplate->friend_getBuildCost()),
        thingTemplate->getAssetScale(),
        tint ? tint->red : 1.0f,
        tint ? tint->green : 1.0f,
        tint ? tint->blue : 1.0f,
        placed,
        builders.isEmpty() ? "-" : builders.str(),
        thingTemplate->getBehaviorModuleInfo().getCount(),
        smallArmsDamage);
}
