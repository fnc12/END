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

// The pictures of the old TV's switch-off that closes the game (GameClient/CrtPowerOffCurve.h), drawn with WW3D's 2D
// renderer, so the same code draws them through Direct3D 8 on Windows and through DXVK (Vulkan) on macOS and Linux.
// W3DDisplay copies the last frame of the game into a texture before it is presented, then draws every frame of the
// switch-off from it: the frame squeezed into the centre and brightened, white added over it, and the star (a texture
// made once from GameClient/CrtPowerOffStar.h) added in the centre. The display releases the textures before WW3D
// shuts down.

#pragma once

#include "GameClient/CrtPowerOffStar.h"
#include "WWLib/ref_ptr.h"

#include <memory>

struct CrtPowerOffFrame;
class Render2DClass;
class RectClass;
class TextureClass;

class W3DCrtPowerOffEffect {
  public:
    W3DCrtPowerOffEffect();

    W3DCrtPowerOffEffect(const W3DCrtPowerOffEffect&) = delete;

    W3DCrtPowerOffEffect& operator=(const W3DCrtPowerOffEffect&) = delete;

    ~W3DCrtPowerOffEffect();

    // Copies the render target the current frame is drawn into: the picture the switch-off starts from. Called
    // inside the frame, after everything is drawn and before it is presented. Nothing is kept when the device cannot
    // copy it (the switch-off then has no picture, only the line and the star).
    void captureRenderTarget();

    bool hasCapturedFrame() const;

    // One frame of the switch-off over the black screen of that size in pixels, between WW3D::Begin_Render and
    // WW3D::End_Render.
    void draw(const CrtPowerOffFrame& crtPowerOffFrame, float screenWidth, float screenHeight);

    // The textures and the 2D renderer, before WW3D shuts down.
    void release();

  private:
    void drawPicture(const CrtPowerOffFrame& crtPowerOffFrame, float screenWidth, float screenHeight);

    void drawStar(const CrtPowerOffFrame& crtPowerOffFrame, float screenWidth, float screenHeight);

    // One quad: the texture (null: plain white) times a grey of that level, over the screen or added to it.
    void drawQuad(TextureClass* texture, bool additive, const RectClass& screenRect, float level);

    void makeStarTexture();

    CrtPowerOffStar crtPowerOffStar;

    RefCountPtr<TextureClass> capturedFrameTexture;

    RefCountPtr<TextureClass> starTexture;

    std::unique_ptr<Render2DClass> render2D;

    bool capturedFrame = false;
};
