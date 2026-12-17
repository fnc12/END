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

// GeneralsX @feature fnc12 08/12/2026 The width of the terrain's textures (the atlases WorldHeightMap packs the
// map's terrain tiles into), chosen from what the device can afford.
//
// The HD terrain packs 256 px tiles (EA's 64 px tiles upscaled 4x) into atlases 8192 px wide: a 16 bit base
// atlas and a 32 bit edge atlas, each of them one allocation of over a hundred MB on a big map. A 32-bit process
// ran out of address space for them (a campaign's second mission did not get its terrain texture), and a GPU
// whose textures are smaller than 8192 px got none. So the atlases are made narrower when the device cannot
// afford them, in halving steps: 8192, 4096, 2048. The smallest is a quarter of the full width: EA's own atlas,
// 64 px per tile, the resolution of the stock textures before the upscale. The atlas is still laid out in full-width
// pixels; a narrower one spaces its texture classes further apart there, so that each keeps a 4 pixel border in the
// texture the GPU gets (at 2048 the layout is EA's own). Only texture coordinates depend on it: render only, the
// game logic never sees the size.
//
// The choice:
// - Options.ini "TerrainTextureMaxSize" (2048, 4096 or 8192; other values go down to the next step) is used
//   instead of the device's budget, for testing and for players;
// - otherwise the widest step whose worst case (a square base and edge atlas with their mip levels) fits both
//   the process's budget (32-bit and mobile: 128 MB, 64-bit desktop: no limit of its own) and a quarter of the
//   texture memory the device says is free (when it says);
// - either way never wider than the GPU's largest texture.
// Standalone (no engine types): Tests/Catch2/terrain_texture_size_tests.cpp.

#pragma once

#include <cstdint>

#include "Common/TerrainTextureDevice.h"
#include "Common/TerrainTextureProcess.h"

class TerrainTextureSize {
  public:
    // fullWidth: the atlas width the terrain tiles are laid out in (TEXTURE_WIDTH).
    explicit TerrainTextureSize(int fullWidth);

    // The atlas width to make the textures with. requestedWidth: Options.ini TerrainTextureMaxSize, 0 when not
    // set.
    int choose(const TerrainTextureDevice& terrainTextureDevice, int requestedWidth) const;

    // The narrowest width a choice gives: EA's atlas, a quarter of the full width.
    int smallestWidth() const;

    // The bytes the terrain textures of a width take at most: a square 16 bit base atlas and 32 bit edge atlas,
    // a third more for their mip levels.
    std::uint64_t worstCaseBytes(int width) const;

    // The bytes a process may give the terrain textures; 0 for no limit of its own.
    std::uint64_t processBudget(TerrainTextureProcess terrainTextureProcess) const;

  private:
    // The widest step (fullWidth, fullWidth/2, ... down to smallestWidth) not wider than limit.
    int widestStepNotAbove(int limit) const;

    int fullWidth;
};
