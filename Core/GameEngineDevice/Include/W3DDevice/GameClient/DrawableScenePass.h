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

#pragma once

class Drawable;

// A drawable left out of the scene's render pass to be drawn on its own after it: W3DView::draw does it to the object
// its camera is locked on while a view filter renders the scene into a texture (the object stays sharp over the
// filter's blur). Only its render objects are hidden: the drawable's own hidden state is not changed, so it stays
// selected (Drawable::setDrawableHidden deselects a hidden drawable: the camera follow lost its unit at once).
class DrawableScenePass {
  public:
    explicit DrawableScenePass(Drawable& drawable);

    // Its render objects hidden for the scene's pass.
    void leaveOut();

    // Its render objects as the drawable's own hidden state says (hidden by the game or by stealth, or shown).
    void putBack();

  private:
    void setRenderObjectsHidden(bool hidden);

    Drawable& drawable;
};
