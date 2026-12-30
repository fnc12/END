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

#pragma once

class Object;
class UpgradeTemplate;

// The order a click on a shop's item button sends (a PURCHASE_ITEM button, ControlBar::processCommandUI; the tests'
// -testMapBuild): MSG_PURCHASE_ITEM with the shop and its item's button (ShopBehavior::findItemButtonIndex), played
// in every player's game by GameLogic::onPurchaseItem.
class ItemPurchaseOrder {
  public:
    void send(const Object& shop, const UpgradeTemplate& itemUpgrade) const;
};
