/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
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

#include "W3DDevice/GameClient/W3DCrtPowerOffEffect.h"

#include "Common/GameMemory.h"
#include "GameClient/CrtPowerOffFrame.h"
#include "WW3D2/dx8wrapper.h"
#include "WW3D2/formconv.h"
#include "WW3D2/render2d.h"
#include "WW3D2/surfaceclass.h"
#include "WW3D2/texture.h"
#include "WW3D2/ww3dformat.h"

#include <algorithm>
#include <cmath>

namespace {
    // The star's texture: square, this many pixels a side.
    constexpr unsigned int starTextureSize = 256;

    // The line is never thinner than this many pixels, so it stays visible at any resolution.
    constexpr float thinnestLine = 2.0f;

    // A grey of that level from 0 to 1, opaque: the colour a quad's texture is multiplied by.
    unsigned long greyColor(float level) {
        const unsigned long component = static_cast<unsigned long>(std::lround(std::clamp(level, 0.0f, 1.0f) * 255.0f));
        return 0xFF000000UL | (component << 16) | (component << 8) | component;
    }
}

W3DCrtPowerOffEffect::W3DCrtPowerOffEffect() = default;

W3DCrtPowerOffEffect::~W3DCrtPowerOffEffect() {
    this->release();
}

void W3DCrtPowerOffEffect::captureRenderTarget() {
    IDirect3DDevice8* device = DX8Wrapper::_Get_D3D_Device8();
    if (device == nullptr) {
        return;
    }
    IDirect3DSurface8* renderTarget = nullptr;
    if (FAILED(device->GetRenderTarget(&renderTarget)) || renderTarget == nullptr) {
        return;
    }
    D3DSURFACE_DESC renderTargetDescription;
    if (FAILED(renderTarget->GetDesc(&renderTargetDescription))) {
        renderTarget->Release();
        return;
    }
    const WW3DFormat format = D3DFormat_To_WW3DFormat(renderTargetDescription.Format);
    if (TextureClass* texture = this->capturedFrameTexture.Peek();
        texture == nullptr || texture->Get_Width() != renderTargetDescription.Width ||
        texture->Get_Height() != renderTargetDescription.Height || texture->Get_Texture_Format() != format) {
        this->capturedFrameTexture.Assign_No_Add_Ref(MSGNEW("TextureClass") TextureClass(renderTargetDescription.Width,
                                                                                         renderTargetDescription.Height,
                                                                                         format,
                                                                                         MIP_LEVELS_1,
                                                                                         TextureClass::POOL_DEFAULT,
                                                                                         true));
    }
    bool copied = false;
    if (IDirect3DTexture8* texture = this->capturedFrameTexture->Peek_D3D_Texture()) {
        IDirect3DSurface8* textureSurface = nullptr;
        if (SUCCEEDED(texture->GetSurfaceLevel(0, &textureSurface)) && textureSurface != nullptr) {
            copied = SUCCEEDED(device->CopyRects(renderTarget, nullptr, 0, textureSurface, nullptr));
            textureSurface->Release();
        }
    }
    renderTarget->Release();
    this->capturedFrame = copied;
}

bool W3DCrtPowerOffEffect::hasCapturedFrame() const {
    return this->capturedFrame;
}

void W3DCrtPowerOffEffect::draw(const CrtPowerOffFrame& crtPowerOffFrame, float screenWidth, float screenHeight) {
    if (!this->render2D) {
        this->render2D = std::make_unique<Render2DClass>();
    }
    this->render2D->Set_Coordinate_Range(RectClass(0.0f, 0.0f, screenWidth, screenHeight));
    if (crtPowerOffFrame.verticalScale > 0.0f && crtPowerOffFrame.horizontalScale > 0.0f) {
        this->drawPicture(crtPowerOffFrame, screenWidth, screenHeight);
    }
    if (crtPowerOffFrame.starSize > 0.0f && crtPowerOffFrame.starOpacity > 0.0f) {
        this->drawStar(crtPowerOffFrame, screenWidth, screenHeight);
    }
}

void W3DCrtPowerOffEffect::release() {
    if (this->render2D) {
        this->render2D->Reset();
        this->render2D->Set_Texture(static_cast<TextureClass*>(nullptr));
        this->render2D.reset();
    }
    this->capturedFrameTexture.Clear();
    this->starTexture.Clear();
    this->capturedFrame = false;
}

void W3DCrtPowerOffEffect::drawPicture(const CrtPowerOffFrame& crtPowerOffFrame,
                                       float screenWidth,
                                       float screenHeight) {
    const float pictureWidth = screenWidth * crtPowerOffFrame.horizontalScale;
    const float pictureHeight = std::max(screenHeight * crtPowerOffFrame.verticalScale, thinnestLine);
    const float centerX = screenWidth * 0.5f;
    const float centerY = screenHeight * 0.5f;
    const RectClass pictureRect(centerX - pictureWidth * 0.5f,
                                centerY - pictureHeight * 0.5f,
                                centerX + pictureWidth * 0.5f,
                                centerY + pictureHeight * 0.5f);
    if (this->capturedFrame) {
        TextureClass* frameTexture = this->capturedFrameTexture.Peek();
        this->drawQuad(frameTexture, false, pictureRect, 1.0f);
        // Brighter than the picture: the picture added once more for each step of brightness above 1.
        for (float extraBrightness = crtPowerOffFrame.brightness - 1.0f; extraBrightness > 0.0f;
             extraBrightness -= 1.0f) {
            this->drawQuad(frameTexture, true, pictureRect, std::min(extraBrightness, 1.0f));
        }
    }
    if (crtPowerOffFrame.whiteness > 0.0f) {
        this->drawQuad(nullptr, true, pictureRect, crtPowerOffFrame.whiteness);
    }
}

void W3DCrtPowerOffEffect::drawStar(const CrtPowerOffFrame& crtPowerOffFrame, float screenWidth, float screenHeight) {
    if (!this->starTexture) {
        this->makeStarTexture();
    }
    if (TextureClass* texture = this->starTexture.Peek()) {
        const float halfSize = screenHeight * crtPowerOffFrame.starSize * 0.5f;
        const float centerX = screenWidth * 0.5f;
        const float centerY = screenHeight * 0.5f;
        const RectClass starRect(centerX - halfSize, centerY - halfSize, centerX + halfSize, centerY + halfSize);
        this->drawQuad(texture, true, starRect, crtPowerOffFrame.starOpacity);
    }
}

void W3DCrtPowerOffEffect::drawQuad(TextureClass* texture, bool additive, const RectClass& screenRect, float level) {
    this->render2D->Reset();
    this->render2D->Enable_Texturing(texture != nullptr);
    this->render2D->Set_Texture(texture);
    this->render2D->Enable_Alpha(false);
    this->render2D->Enable_Additive(additive);
    this->render2D->Add_Quad(screenRect, RectClass(0.0f, 0.0f, 1.0f, 1.0f), greyColor(level));
    this->render2D->Render();
}

void W3DCrtPowerOffEffect::makeStarTexture() {
    RefCountPtr<TextureClass> texture;
    texture.Assign_No_Add_Ref(MSGNEW("TextureClass")
                                  TextureClass(starTextureSize, starTextureSize, WW3D_FORMAT_A8R8G8B8, MIP_LEVELS_1));
    RefCountPtr<SurfaceClass> surface;
    surface.Assign_No_Add_Ref(texture->Get_Surface_Level());
    if (!surface) {
        return;
    }
    SurfaceClass::SurfaceDescription surfaceDescription;
    surface->Get_Description(surfaceDescription);
    int pitch = 0;
    void* bits = surface->Lock(&pitch);
    if (bits == nullptr) {
        return;
    }
    const unsigned int bytesPerPixel = Get_Bytes_Per_Pixel(surfaceDescription.Format);
    const float half = static_cast<float>(starTextureSize) * 0.5f;
    for (unsigned int y = 0; y < starTextureSize; ++y) {
        for (unsigned int x = 0; x < starTextureSize; ++x) {
            // The pixel's centre, from -1 to 1 across the texture.
            const float starX = (static_cast<float>(x) + 0.5f - half) / half;
            const float starY = (static_cast<float>(y) + 0.5f - half) / half;
            const unsigned int color =
                static_cast<unsigned int>(greyColor(this->crtPowerOffStar.intensityAt(starX, starY)));
            surface->Draw_Pixel(x, y, color, bytesPerPixel, bits, pitch);
        }
    }
    surface->Unlock();
    this->starTexture = texture;
}
