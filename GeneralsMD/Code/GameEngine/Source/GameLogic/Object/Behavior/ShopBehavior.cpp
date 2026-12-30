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

#include "GameLogic/Module/ShopBehavior.h"

#include "Common/Player.h"
#include "Common/Xfer.h"
#include "GameClient/ControlBar.h"
#include "GameLogic/Object.h"

void ShopBehaviorModuleData::buildFieldParse(MultiIniFieldParse& fieldParse) {
    BehaviorModuleData::buildFieldParse(fieldParse);
    static const FieldParse dataFieldParse[] = {
        {"Radius", INI::parseReal, nullptr, offsetof(ShopBehaviorModuleData, radius)},
        {nullptr, nullptr, nullptr, 0},
    };
    fieldParse.add(dataFieldParse);
}

ShopBehavior::ShopBehavior(Thing* thing, const ModuleData* moduleData) : BehaviorModule(thing, moduleData) {}

ShopBehavior::~ShopBehavior() {}

ShopBehavior* ShopBehavior::getShopBehavior() {
    return this;
}

Real ShopBehavior::getRadius() const {
    return this->getShopBehaviorModuleData()->radius;
}

bool ShopBehavior::sellsTo(const Player& player) const {
    const Player* ownerPlayer = this->getObject()->getControllingPlayer();
    if (ownerPlayer == nullptr) {
        return false;
    }
    return ownerPlayer == &player || player.getRelationship(ownerPlayer->getDefaultTeam()) == ALLIES;
}

bool ShopBehavior::sells(const UpgradeTemplate& upgrade) const {
    if (TheControlBar == nullptr) {
        return false;
    }
    // The logic reads the command set as Object::canProduceUpgrade does.
    const CommandSet* commandSet = TheControlBar->findCommandSet(this->getObject()->getCommandSetString());
    if (commandSet == nullptr) {
        return false;
    }
    for (Int buttonIndex = 0; buttonIndex < MAX_COMMANDS_PER_SET; ++buttonIndex) {
        const CommandButton* commandButton = commandSet->getCommandButton(buttonIndex);
        if (commandButton != nullptr && commandButton->getCommandType() == GUI_COMMAND_PURCHASE_ITEM &&
            commandButton->getUpgradeTemplate() == &upgrade) {
            return true;
        }
    }
    return false;
}

void ShopBehavior::crc(Xfer* xfer) {
    BehaviorModule::crc(xfer);
}

void ShopBehavior::xfer(Xfer* xfer) {
    XferVersion currentVersion = 1;
    XferVersion version = currentVersion;
    xfer->xferVersion(&version, currentVersion);
    BehaviorModule::xfer(xfer);
}

void ShopBehavior::loadPostProcess() {
    BehaviorModule::loadPostProcess();
}
