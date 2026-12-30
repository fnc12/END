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

#include "GameClient/ItemPurchaseOrder.h"

#include "Common/MessageStream.h"
#include "Common/Upgrade.h"
#include "GameLogic/Module/ShopBehavior.h"
#include "GameLogic/Object.h"

#include <optional>

void ItemPurchaseOrder::send(const Object& shop, const UpgradeTemplate& itemUpgrade) const {
    const ShopBehavior* shopBehavior = shop.getShop();
    const std::optional<Int> buttonIndex =
        shopBehavior != nullptr ? shopBehavior->findItemButtonIndex(itemUpgrade) : std::nullopt;
    GameMessage* message = TheMessageStream->appendMessage(GameMessage::MSG_PURCHASE_ITEM);
    message->appendObjectIDArgument(shop.getID());
    // The item's button in the shop's command set; -1 (sold by no button) the logic refuses.
    message->appendIntegerArgument(buttonIndex.value_or(-1));
}
