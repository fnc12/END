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

// GeneralsX @bugfix fnc12 11/12/2026 W3DShaderManager's device resources across a device reset
// (W3DDevice/GameClient/W3DShaderManagerResetHook.h).

#include "W3DDevice/GameClient/W3DShaderManagerResetHook.h"

#include "W3DDevice/GameClient/W3DShaderManager.h"

void W3DShaderManagerResetHook::ReleaseResources() {
    W3DShaderManager::shutdown();
}

void W3DShaderManagerResetHook::ReAcquireResources() {
    W3DShaderManager::init();
}
