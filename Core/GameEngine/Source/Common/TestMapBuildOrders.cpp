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

#include "Common/TestMapBuildOrders.h"

#include "Common/BuildAssistant.h"
#include "Common/MessageStream.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/SpecialPower.h"
#include "Common/TestMapCanMakeName.h"
#include "Common/TestMapListParser.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "GameClient/ControlBar.h"
#include "GameClient/InGameUI.h"
#include "GameClient/ItemPurchaseOrder.h"
#include "GameLogic/InventoryItem.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameLogic/Module/SpecialPowerModule.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/ScriptEngine.h"
#include "GameLogic/TerrainLogic.h"

#include <cstdlib>
#include <format>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

TestMapBuildOrders::TestMapBuildOrders(const AsciiString& build,
                                       const TestMapListParser& testMapListParser,
                                       const TestMapCanMakeName& testMapCanMakeName) :
    build(build), testMapListParser(testMapListParser), testMapCanMakeName(testMapCanMakeName) {}

void TestMapBuildOrders::send(UnsignedInt frame) const {
    for (const std::vector<std::string>& order: this->testMapListParser.orders(this->build.str())) {
        if ((order.size() != 3 && order.size() != 5) || static_cast<UnsignedInt>(atoi(order.at(2).c_str())) != frame) {
            continue;
        }
        Object* object = TheScriptEngine ? TheScriptEngine->getUnitNamed(AsciiString(order.at(0).c_str())) : nullptr;
        // Not a name: the first live object of the template of that name (a hero the map's triggers made).
        if (object == nullptr && TheGameLogic != nullptr) {
            for (Object* candidate = TheGameLogic->getFirstObject(); candidate != nullptr;
                 candidate = candidate->getNextObject()) {
                if (candidate->getTemplate()->getName() == order.at(0).c_str() && !candidate->isEffectivelyDead()) {
                    object = candidate;
                    break;
                }
            }
        }
        const CommandButton* button =
            TheControlBar ? TheControlBar->findCommandButton(AsciiString(order.at(1).c_str())) : nullptr;
        const ThingTemplate* unit = button ? button->getThingTemplate() : nullptr;
        // "shop,button,frame" of an item's button: the item bought as its click buys it.
        if (object != nullptr && button != nullptr && button->getCommandType() == GUI_COMMAND_PURCHASE_ITEM) {
            this->sendItemPurchaseOrder(frame, *object, *button);
            continue;
        }
        // "hero,button,frame[,x,y]" of an inventory slot's button: the slot's item used as a click on its button (and
        // on the ground there for an item with a target) uses it.
        if (object != nullptr && button != nullptr && button->getCommandType() == GUI_COMMAND_INVENTORY_SLOT) {
            std::optional<Coord2D> where;
            if (order.size() == 5) {
                where = Coord2D{static_cast<Real>(atof(order.at(3).c_str())), static_cast<Real>(atof(order.at(4).c_str()))};
            }
            this->sendItemUseOrder(frame, *object, *button, where);
            continue;
        }
        // "dozer,button,frame,x,y": a dozer's construct button and where the structure
        // goes, sent as the click on the ground sends it (PlaceEventTranslator: MSG_DOZER_CONSTRUCT).
        if (order.size() == 5) {
            this->sendConstructionOrder(
                frame,
                object,
                button,
                Coord2D{static_cast<Real>(atof(order.at(3).c_str())), static_cast<Real>(atof(order.at(4).c_str()))});
            continue;
        }
        // "producer,button,frame" of a player upgrade's button: the research queued as its click queues it.
        if (object != nullptr && button != nullptr && button->getCommandType() == GUI_COMMAND_PLAYER_UPGRADE) {
            this->sendUpgradeOrder(frame, *object, *button);
            continue;
        }
        ProductionUpdateInterface* production = object ? object->getProductionUpdateInterface() : nullptr;
        if (unit == nullptr || production == nullptr) {
            std::cerr << std::format("TEST_MAP error: -testMapBuild '{},{}': no such producer or build button\n",
                                     order.at(0).c_str(),
                                     order.at(1).c_str());
            continue;
        }
        // What ControlBar::processCommandUI does for a UNIT_BUILD button of the selected producer.
        const CanMakeType canMake = TheBuildAssistant->canMakeUnit(object, unit);
        std::cerr << std::format("TEST_MAP build frame={:d} object={:d} button={} builds={} can_make={}\n",
                                 frame,
                                 UnsignedInt(object->getID()),
                                 order.at(1).c_str(),
                                 unit->getName().str(),
                                 this->testMapCanMakeName.nameOf(canMake).data());
        if (canMake != CANMAKE_OK) {
            continue;
        }
        if (TheInGameUI != nullptr && object->getDrawable() != nullptr) {
            TheInGameUI->deselectAllDrawables();
            TheInGameUI->selectDrawable(object->getDrawable());
        }
        GameMessage* selection = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
        selection->appendBooleanArgument(TRUE);
        selection->appendObjectIDArgument(object->getID());
        GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_QUEUE_UNIT_CREATE);
        message->appendIntegerArgument(unit->getTemplateID());
        message->appendIntegerArgument(production->requestUniqueUnitID());
    }
}

void TestMapBuildOrders::sendUpgradeOrder(UnsignedInt frame,
                                          Object& producer,
                                          const CommandButton& upgradeButton) const {
    const UpgradeTemplate* upgradeTemplate = upgradeButton.getUpgradeTemplate();
    ProductionUpdateInterface* production = producer.getProductionUpdateInterface();
    Player* producerPlayer = producer.getControllingPlayer();
    if (upgradeTemplate == nullptr || production == nullptr || producerPlayer == nullptr ||
        TheUpgradeCenter == nullptr) {
        const std::string errorLine =
            std::format("TEST_MAP error: -testMapBuild '{}': no upgrade, producer or player\n",
                        upgradeButton.getName().str());
        std::cerr << errorLine;
        return;
    }
    // What ControlBar::processCommandUI checks for a PLAYER_UPGRADE button before it sends MSG_QUEUE_UPGRADE.
    const Bool affordable = TheUpgradeCenter->canAffordUpgrade(producerPlayer, upgradeTemplate);
    const CanMakeType canQueue = production->canQueueUpgrade(upgradeTemplate);
    const std::string buildLine =
        std::format("TEST_MAP build frame={} object={} button={} upgrade={} affordable={} can_make={}\n",
                    frame,
                    UnsignedInt(producer.getID()),
                    upgradeButton.getName().str(),
                    upgradeTemplate->getUpgradeName().str(),
                    affordable ? "yes" : "no",
                    this->testMapCanMakeName.nameOf(canQueue));
    std::cerr << buildLine;
    if (!affordable || canQueue == CANMAKE_QUEUE_FULL) {
        return;
    }
    if (TheInGameUI != nullptr && producer.getDrawable() != nullptr) {
        TheInGameUI->deselectAllDrawables();
        TheInGameUI->selectDrawable(producer.getDrawable());
    }
    GameMessage* selection = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
    selection->appendBooleanArgument(TRUE);
    selection->appendObjectIDArgument(producer.getID());
    GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_QUEUE_UPGRADE);
    message->appendObjectIDArgument(producer.getID());
    message->appendIntegerArgument(upgradeTemplate->getUpgradeNameKey());
}

void TestMapBuildOrders::sendItemPurchaseOrder(UnsignedInt frame,
                                               Object& shop,
                                               const CommandButton& itemButton) const {
    const UpgradeTemplate* itemUpgrade = itemButton.getUpgradeTemplate();
    Player* localPlayer = ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr;
    if (itemUpgrade == nullptr || localPlayer == nullptr || TheUpgradeCenter == nullptr) {
        std::cerr << std::format("TEST_MAP error: -testMapBuild '{}': no item or player\n", itemButton.getName().str());
        return;
    }
    // What ControlBar::processCommandUI checks for a PURCHASE_ITEM button before it sends MSG_PURCHASE_ITEM (a click
    // the player cannot afford sends nothing). The order is sent anyway, so the logic's own checks are tested too: a
    // late or a modified client's order.
    const bool affordable = TheUpgradeCenter->canAffordUpgrade(localPlayer, itemUpgrade);
    std::cerr << std::format("TEST_MAP buy_item frame={} shop={} button={} item={} affordable={}\n",
                             frame,
                             UnsignedInt(shop.getID()),
                             itemButton.getName().str(),
                             itemUpgrade->getUpgradeName().str(),
                             affordable ? "yes" : "no");
    if (TheInGameUI != nullptr && shop.getDrawable() != nullptr) {
        TheInGameUI->deselectAllDrawables();
        TheInGameUI->selectDrawable(shop.getDrawable());
    }
    const ItemPurchaseOrder itemPurchaseOrder;
    itemPurchaseOrder.send(shop, *itemUpgrade);
}

void TestMapBuildOrders::sendItemUseOrder(UnsignedInt frame,
                                          Object& hero,
                                          const CommandButton& slotButton,
                                          const std::optional<Coord2D>& where) const {
    // The button ControlBar::populateInventorySlot shows in the slot's place.
    const InventoryItem* inventoryItem = TheControlBar->findInventorySlotItem(hero, slotButton);
    const CommandButton* useButton =
        inventoryItem != nullptr ? TheControlBar->findInventoryItemUseButton(*inventoryItem) : nullptr;
    const SpecialPowerTemplate* specialPowerTemplate = useButton != nullptr ? useButton->getSpecialPowerTemplate() : nullptr;
    const SpecialPowerModuleInterface* specialPowerModule =
        specialPowerTemplate != nullptr ? hero.getSpecialPowerModule(specialPowerTemplate) : nullptr;
    std::cerr << std::format("TEST_MAP use_item frame={} object={} slot={} item={} charges={} ready={}\n",
                             frame,
                             UnsignedInt(hero.getID()),
                             slotButton.getInventorySlot(),
                             inventoryItem != nullptr ? inventoryItem->upgrade->getUpgradeName().str() : "",
                             inventoryItem != nullptr ? inventoryItem->charges : 0,
                             specialPowerModule != nullptr && specialPowerModule->isReady() ? "yes" : "no");
    if (specialPowerTemplate == nullptr) {
        return;
    }
    if (TheInGameUI != nullptr && hero.getDrawable() != nullptr) {
        TheInGameUI->deselectAllDrawables();
        TheInGameUI->selectDrawable(hero.getDrawable());
    }
    GameMessage* selection = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
    selection->appendBooleanArgument(TRUE);
    selection->appendObjectIDArgument(hero.getID());
    // As ControlBar::processCommandUI sends a power without a target, and CommandTranslator one at a location.
    if (BitIsSet(useButton->getOptions(), NEED_TARGET_POS) && where.has_value()) {
        const Coord3D location{where->x,
                               where->y,
                               TheTerrainLogic ? TheTerrainLogic->getGroundHeight(where->x, where->y) : 0.0f};
        GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_DO_SPECIAL_POWER_AT_LOCATION);
        message->appendIntegerArgument(specialPowerTemplate->getID());
        message->appendLocationArgument(location);
        message->appendRealArgument(INVALID_ANGLE);
        message->appendObjectIDArgument(INVALID_ID);
        message->appendIntegerArgument(useButton->getOptions());
        message->appendObjectIDArgument(INVALID_ID);
        return;
    }
    GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_DO_SPECIAL_POWER);
    message->appendIntegerArgument(specialPowerTemplate->getID());
    message->appendIntegerArgument(useButton->getOptions());
    message->appendObjectIDArgument(INVALID_ID);
}

void TestMapBuildOrders::sendConstructionOrder(UnsignedInt frame,
                                               Object* dozer,
                                               const CommandButton* button,
                                               const Coord2D& where) const {
    const ThingTemplate* structure = button ? button->getThingTemplate() : nullptr;
    if (dozer == nullptr || structure == nullptr || button->getCommandType() != GUI_COMMAND_DOZER_CONSTRUCT) {
        std::cerr << std::format("TEST_MAP error: -testMapBuild: no such dozer or construct button at frame {:d}\n",
                                 frame);
        return;
    }
    const CanMakeType canMake = TheBuildAssistant->canMakeUnit(dozer, structure);
    std::cerr << std::format(
        "TEST_MAP build frame={:d} object={:d} button={} builds={} can_make={} x={:.1f} y={:.1f}\n",
        frame,
        UnsignedInt(dozer->getID()),
        button->getName().str(),
        structure->getName().str(),
        this->testMapCanMakeName.nameOf(canMake).data(),
        where.x,
        where.y);
    if (canMake != CANMAKE_OK) {
        return;
    }
    Coord3D location{where.x, where.y, TheTerrainLogic ? TheTerrainLogic->getGroundHeight(where.x, where.y) : 0.0f};
    GameMessage* selection = TheMessageStream->appendMessage(GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND);
    selection->appendBooleanArgument(TRUE);
    selection->appendObjectIDArgument(dozer->getID());
    GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_DOZER_CONSTRUCT);
    message->appendIntegerArgument(structure->getTemplateID());
    message->appendLocationArgument(location);
    message->appendRealArgument(0.0f);
}
