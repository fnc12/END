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

// GeneralsX @bugfix fnc12 11/12/2026 W3DShaderManager's device resources across a device reset. W3DShaderManager::init
// (W3DDisplay::init) makes a D3DPOOL_DEFAULT render target and holds the back buffer and the depth buffer; only the
// terrain (BaseHeightMapRenderObjClass, the cleanup hook of EA's) let go of them for a reset and took them again after.
// With no terrain (the main menu without the shell map) they stayed, and on Windows every reset failed (D3D8 refuses
// a reset while a D3DPOOL_DEFAULT resource or a reference to the back buffer lives): a resolution change from OPTIONS
// left the screen black. The display, which owns the shader manager, now does it through this hook, always.

#pragma once

#include "WW3D2/dx8wrapper.h"

class W3DShaderManagerResetHook : public DX8_CleanupHook {
  public:
    void ReleaseResources() override;

    void ReAcquireResources() override;
};
