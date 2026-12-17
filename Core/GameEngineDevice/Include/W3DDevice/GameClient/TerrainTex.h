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

// TerrainTex.h
// Class to generate texture for terrain.
// Author: John Ahlquist, April 2001

#pragma once

//#define DO_8STAGE_TERRAIN_PASS		//optimized terrain rendering for Nvidia based cards

#include "WW3D2/texture.h"
#include "WWMath/matrix3d.h"
#include "Common/AsciiString.h"

class WorldHeightMap;
#define TILE_OFFSET 8

// GeneralsX @feature fnc12 08/12/2026 The width of the terrain atlases the GPU gets: TEXTURE_WIDTH (8192, the
// HD terrain) or narrower (4096, 2048) when the device cannot afford it (Common/TerrainTextureSize.h). W3DDisplay
// chooses it once when the render device is made. The tiles are laid out in TEXTURE_WIDTH pixels whatever it
// is (WorldHeightMap::updateTileTexturePositions, with the classes spaced so each keeps a 4 pixel border at this
// width); TerrainTextureClass and AlphaEdgeTextureClass copy them in at this width and say the full-width height,
// which the texture coordinates are computed with. Render only: never game logic.
// Style: the Apply overrides below lose their redundant "virtual".
extern Int TheTerrainTextureWidth;
/** ***********************************************************************
**                             TerrainTextureClass
***************************************************************************/
class TerrainTextureClass : public TextureClass {
    W3DMPO_CODE(TerrainTextureClass)
  protected:
    void Apply(unsigned int stage) override;

  public:
    /// Create texture for a height map.
    TerrainTextureClass(int height);

    /// Create texture for a height map.
    TerrainTextureClass(int height, int width);

    // just use default destructor. ~TerrainTextureClass();
  public:
    int update(WorldHeightMap* htMap);  ///< Sets the pixels, and returns the actual height of the texture.
    Bool
    updateFlat(WorldHeightMap* htMap, Int xCell, Int yCell, Int cellWidth, Int pixelsPerCell);  ///< Sets the pixels.
    void setLOD(Int LOD);

  private:
    // GeneralsX @feature fnc12 08/12/2026 The atlas height in full-width pixels (TerrainTextureClass(int height)),
    // what update() returns whatever width the GPU's texture has: the texture coordinates are computed with it.
    Int fullWidthHeight = 0;
};

class AlphaTerrainTextureClass : public TextureClass {
    W3DMPO_CODE(AlphaTerrainTextureClass)
  protected:
    void Apply(unsigned int stage) override;

  public:
    // Create texture for a height map.
    AlphaTerrainTextureClass(TextureClass* pBaseTex);

    // just use default destructor. ~TerrainTextureClass();
};

/** ***********************************************************************
**                             AlphaEdgeTextureClass
***************************************************************************/
class AlphaEdgeTextureClass : public TextureClass {
    W3DMPO_CODE(AlphaEdgeTextureClass)
  protected:
    void Apply(unsigned int stage) override;
    int update256(WorldHeightMap* htMap);  ///< Sets the pixels, and returns the actual height of the texture.

  public:
    /// Create texture for a height map.
    AlphaEdgeTextureClass(int height, MipCountType mipLevelCount = MIP_LEVELS_3);

    // just use default destructor. ~TerrainTextureClass();
  public:
    int update(WorldHeightMap* htMap);  ///< Sets the pixels, and returns the actual height of the texture.

  private:
    // GeneralsX @feature fnc12 08/12/2026 The atlas height in full-width pixels, what update() returns (see
    // TerrainTextureClass).
    Int fullWidthHeight = 0;
};

class LightMapTerrainTextureClass : public TextureClass {
    W3DMPO_CODE(LightMapTerrainTextureClass)
  protected:
    void Apply(unsigned int stage) override;

  public:
    // Create texture from a height map.
    LightMapTerrainTextureClass(AsciiString name, MipCountType mipLevelCount = MIP_LEVELS_ALL);

    // just use default destructor.
};

class ScorchTextureClass : public TextureClass {
    W3DMPO_CODE(ScorchTextureClass)
  protected:
    void Apply(unsigned int stage) override;

  public:
    // Create texture.
    ScorchTextureClass(MipCountType mipLevelCount = MIP_LEVELS_3);

    // just use default destructor. ~ScorchTextureClass();
};

class CloudMapTerrainTextureClass : public TextureClass {
    W3DMPO_CODE(CloudMapTerrainTextureClass)
  protected:
    void Apply(unsigned int stage) override;

  protected:
    float m_xSlidePerSecond;  ///< How far the clouds move per second.
    float m_ySlidePerSecond;  ///< How far the clouds move per second.
    int m_curTick;
    float m_xOffset;
    float m_yOffset;

  public:
    // Create texture from a height map.
    CloudMapTerrainTextureClass(MipCountType mipLevelCount = MIP_LEVELS_ALL);

    // just use default destructor. ~TerrainTextureClass();

    void restore();
};
