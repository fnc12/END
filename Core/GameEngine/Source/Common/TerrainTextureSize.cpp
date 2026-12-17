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

// GeneralsX @feature fnc12 08/12/2026 The width of the terrain's textures (Common/TerrainTextureSize.h).

#include "Common/TerrainTextureSize.h"

namespace {
    constexpr std::uint64_t megabyte = 1024 * 1024;

    // What the 32-bit and the mobile processes may give the terrain textures: the worst case of a 4096 px atlas.
    constexpr std::uint64_t tightBudget = 128 * megabyte;

    // The terrain textures may take this part of the texture memory the device says is free.
    constexpr std::uint64_t availableTextureMemoryShare = 4;
}

TerrainTextureSize::TerrainTextureSize(int fullWidth) : fullWidth(fullWidth) {}

int TerrainTextureSize::choose(const TerrainTextureDevice& terrainTextureDevice, int requestedWidth) const {
    int width = this->fullWidth;
    if (requestedWidth > 0) {
        width = this->widestStepNotAbove(requestedWidth);
    } else {
        std::uint64_t budget = this->processBudget(terrainTextureDevice.process);
        if (terrainTextureDevice.availableTextureMemory > 0) {
            const std::uint64_t memoryBudget =
                terrainTextureDevice.availableTextureMemory / availableTextureMemoryShare;
            if (budget == 0 || memoryBudget < budget) {
                budget = memoryBudget;
            }
        }
        if (budget > 0) {
            while (width > this->smallestWidth() && this->worstCaseBytes(width) > budget) {
                width /= 2;
            }
        }
    }
    if (terrainTextureDevice.maxTextureSize > 0 && width > terrainTextureDevice.maxTextureSize) {
        width = this->widestStepNotAbove(terrainTextureDevice.maxTextureSize);
    }
    return width;
}

int TerrainTextureSize::smallestWidth() const {
    return this->fullWidth / 4;
}

std::uint64_t TerrainTextureSize::worstCaseBytes(int width) const {
    const std::uint64_t pixels = static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(width);
    const std::uint64_t baseAtlasBytesPerPixel = 2;
    const std::uint64_t edgeAtlasBytesPerPixel = 4;
    return pixels * (baseAtlasBytesPerPixel + edgeAtlasBytesPerPixel) * 4 / 3;
}

std::uint64_t TerrainTextureSize::processBudget(TerrainTextureProcess terrainTextureProcess) const {
    switch (terrainTextureProcess) {
        case TerrainTextureProcess::Desktop32Bit:
        case TerrainTextureProcess::Mobile:
            return tightBudget;
        case TerrainTextureProcess::Desktop64Bit:
            return 0;
    }
    return 0;
}

int TerrainTextureSize::widestStepNotAbove(int limit) const {
    int width = this->fullWidth;
    while (width > this->smallestWidth() && width > limit) {
        width /= 2;
    }
    return width;
}
