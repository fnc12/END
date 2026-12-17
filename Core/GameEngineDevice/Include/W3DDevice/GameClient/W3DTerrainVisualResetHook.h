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

// GeneralsX @bugfix fnc12 11/12/2026 The device resources of the systems W3DTerrainVisual makes at start (the water
// plane, the terrain tracks, the smudges) and of the snow, across a device reset. Each makes D3DPOOL_DEFAULT buffers or
// render targets once at start, map or no map, and only the terrain (BaseHeightMapRenderObjClass, EA's cleanup hook)
// let go of them for a reset and took them again after. In the main menu without the shell map there is no terrain:
// they stayed, and on Windows every reset failed (D3D8 refuses a reset while a D3DPOOL_DEFAULT resource lives), so a
// resolution change from OPTIONS left the screen black. Reset checkpoints in a test build found the failure right
// after W3DTerrainVisual::init. W3DTerrainVisual, which owns these systems, does it now through this hook, always;
// the terrain no longer does.

#pragma once

#include "WW3D2/dx8wrapper.h"

class W3DTerrainVisualResetHook : public DX8_CleanupHook {
  public:
    void ReleaseResources() override;

    void ReAcquireResources() override;
};
