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

// FILE: GameStateMap.h ///////////////////////////////////////////////////////////////////////////
// Author: Colin Day, October 2002
// Desc:   Chunk in the save game file that will hold a pristine version of the map file
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "Common/GameStateMapInterface.h"

// FORWARD REFERENCES /////////////////////////////////////////////////////////////////////////////
class Xfer;

// ------------------------------------------------------------------------------------------------
// END @refactor fnc12 17/12/2026 No longer a subsystem and no longer a global (TheGameStateMap): its init, reset and
// update did nothing. GameEngine owns the one instance and hands it to GameState's constructor.
// END @refactor fnc12 17/12/2026 GameState sees it through GameStateMapInterface (the engine unit tests give it a fake).
// ------------------------------------------------------------------------------------------------
class GameStateMap : public GameStateMapInterface {

  public:
    GameStateMap();
    ~GameStateMap() override;

    // snapshot methods
    void crc(Xfer* xfer) override {}
    void xfer(Xfer* xfer) override;
    void loadPostProcess() override {}

    void clearScratchPadMaps() override;  ///< clear any scratch pad maps from the save directory
};
