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

#include "W3DDevice/GameClient/W3DModelCameoTextures.h"

#include "Common/GameMemory.h"
#include "GameClient/ModelCameo.h"
#include "WW3D2/surfaceclass.h"
#include "WW3D2/texture.h"
#include "WW3D2/ww3dformat.h"

W3DModelCameoTextures::~W3DModelCameoTextures() {
    this->releaseAll();
}

TextureClass* W3DModelCameoTextures::textureOf(const ModelCameo& modelCameo) {
    Entry& entry = this->entries[&modelCameo];
    if (entry.texture == nullptr || entry.revision != modelCameo.revision) {
        REF_PTR_RELEASE(entry.texture);
        entry.texture = this->makeTexture(modelCameo);
        entry.revision = modelCameo.revision;
    }
    return entry.texture;
}

void W3DModelCameoTextures::releaseAll() {
    for (auto& item: this->entries) {
        REF_PTR_RELEASE(item.second.texture);
    }
    this->entries.clear();
}

TextureClass* W3DModelCameoTextures::makeTexture(const ModelCameo& modelCameo) const {
    const end_model::Image& image = modelCameo.cameoPicture.image;
    if (image.width == 0 || image.height == 0 || modelCameo.textureWidth < image.width ||
        modelCameo.textureHeight < image.height) {
        return nullptr;
    }
    TextureClass* texture = MSGNEW("TextureClass")
        TextureClass(modelCameo.textureWidth, modelCameo.textureHeight, WW3D_FORMAT_A8R8G8B8, MIP_LEVELS_1);
    SurfaceClass* surface = texture->Get_Surface_Level();
    if (surface == nullptr) {
        REF_PTR_RELEASE(texture);
        return nullptr;
    }
    SurfaceClass::SurfaceDescription surfaceDescription;
    surface->Get_Description(surfaceDescription);
    int pitch = 0;
    unsigned char* bits = static_cast<unsigned char*>(surface->Lock(&pitch));
    if (bits != nullptr) {
        const unsigned int bytesPerPixel = Get_Bytes_Per_Pixel(surfaceDescription.Format);
        for (std::uint32_t y = 0; y < modelCameo.textureHeight; ++y) {
            for (std::uint32_t x = 0; x < modelCameo.textureWidth; ++x) {
                // The picture in the texture's top left corner; the rest stays clear (the image's UV never shows it).
                unsigned int color = 0;
                if (x < image.width && y < image.height) {
                    const size_t index = (size_t(y) * image.width + x) * 4;
                    const auto component = [&](size_t offset) {
                        return static_cast<unsigned int>(image.rgba.at(index + offset));
                    };
                    color = (component(3) << 24) | (component(0) << 16) | (component(1) << 8) | component(2);
                }
                surface->Draw_Pixel(x, y, color, bytesPerPixel, bits, pitch);
            }
        }
        surface->Unlock();
    }
    REF_PTR_RELEASE(surface);
    return texture;
}
