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

#pragma once

#include <cstdint>
#include <map>

struct ModelCameo;
class TextureClass;

// GeneralsX @feature fnc12 07/12/2026 The textures of the ModelCameo pictures (GameClient/ModelCameoCollection.h): each
// picture drawn from models is put on a texture of its own the first time the display draws its image, and again when
// a map defines that image anew. The display releases them before WW3D shuts down.
class W3DModelCameoTextures {
  public:
    W3DModelCameoTextures() = default;

    W3DModelCameoTextures(const W3DModelCameoTextures&) = delete;

    W3DModelCameoTextures& operator=(const W3DModelCameoTextures&) = delete;

    ~W3DModelCameoTextures();

    // The texture showing the picture (null when the device cannot make one).
    TextureClass* textureOf(const ModelCameo& modelCameo);

    void releaseAll();

  private:
    struct Entry {
        std::uint32_t revision = 0;
        TextureClass* texture = nullptr;
    };

    TextureClass* makeTexture(const ModelCameo& modelCameo) const;

    std::map<const ModelCameo*, Entry> entries;
};
