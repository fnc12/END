/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: VictoryConditions.h //////////////////////////////////////////////////////
// Generals multiplayer victory condition specifications
// Author: Matthew D. Campbell, February 2002

#pragma once

#include "Common/SubsystemInterface.h"

class Player;

/*
 * bitfield for specifying which victory conditions will apply in multiplayer games
 */
enum VictoryType CPP_11( : Int){
    VICTORY_NOBUILDINGS = 1,
    VICTORY_NOUNITS = 2,
    // A player is defeated once he was killed (Player::killPlayer, Player::isPlayerDead): by a surrender, by leaving
    // the game, by the END trigger action player.defeat. Alone it is the victory of a map with the rule
    // victory = triggers (end_map::VictoryRule): nobody loses for having nothing left.
    VICTORY_PLAYER_KILLED = 4,
};

/**
  * VictoryConditionsInterface class - maintains information about the game setup and
	* the contents of its slot list throughout the game.
	*/
class VictoryConditionsInterface : public SubsystemInterface {
  public:
    VictoryConditionsInterface() {
        m_victoryConditions = 0;
    }

    void init() override = 0;
    void reset() override = 0;
    void update() override = 0;

    void setVictoryConditions(Int victoryConditions) {
        m_victoryConditions = victoryConditions;
    }
    Int getVictoryConditions() {
        return m_victoryConditions;
    }

    virtual Bool hasAchievedVictory(Player* player) = 0;  ///< has a specific player and his allies won?
    virtual Bool hasBeenDefeated(Player* player) = 0;  ///< has a specific player and his allies lost?
    virtual Bool hasSinglePlayerBeenDefeated(Player* player) = 0;  ///< has a specific player lost?

    // The player loses now (the END trigger action player.defeat): this frame's update() defeats him as it defeats
    // a player with nothing left (the message, the map revealed, Player::killPlayer), and hasSinglePlayerBeenDefeated
    // says so from now on. Nothing for a player the victory conditions do not count (the neutral and the civilian
    // player, an observer; every player outside a multiplayer or skirmish game).
    virtual void defeat(Player& player) = 0;

    virtual void cachePlayerPtrs() = 0;  ///< players have been created - cache the ones of interest

    virtual Bool isLocalAlliedVictory() = 0;  ///< convenience function
    virtual Bool isLocalAlliedDefeat() = 0;  ///< convenience function
    virtual Bool isLocalDefeat() = 0;  ///< convenience function
    virtual Bool amIObserver() = 0;  ///< Am I an observer?( need this for scripts )
    virtual UnsignedInt getEndFrame() = 0;  ///< on which frame was the game effectively over?
  protected:
    Int m_victoryConditions;
};

VictoryConditionsInterface* createVictoryConditions();

extern VictoryConditionsInterface* TheVictoryConditions;
