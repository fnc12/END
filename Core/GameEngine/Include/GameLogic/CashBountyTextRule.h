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

class Player;

// Who sees the cash bounty's floating text (+$45 over the killer, Player::doBountyForKill). EA adds it on every
// computer, so whoever sees that spot sees it; a map may show it only to the player who got the money (its map.ini
// GameData CashBountyTextForReceiverOnly = Yes). What the screen shows only: the money, the logic and its CRC are the
// same on every computer.
class CashBountyTextRule {
  public:
    // Whether the viewer (the observed or local player of this computer) gets the text of the receiver's bounty.
    static bool isShownTo(bool receiverOnly, const Player& receiver, const Player& viewer);
};
