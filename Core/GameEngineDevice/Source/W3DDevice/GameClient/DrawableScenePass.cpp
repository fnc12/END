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

#include "W3DDevice/GameClient/DrawableScenePass.h"

#include "Common/DrawModule.h"
#include "GameClient/Drawable.h"

DrawableScenePass::DrawableScenePass(Drawable& drawable) : drawable(drawable) {}

void DrawableScenePass::leaveOut() {
    this->setRenderObjectsHidden(true);
}

void DrawableScenePass::putBack() {
    this->setRenderObjectsHidden(this->drawable.isDrawableEffectivelyHidden());
}

void DrawableScenePass::setRenderObjectsHidden(bool hidden) {
    // As Drawable::updateHiddenStatus hides them, without its deselection.
    for (DrawModule** drawModule = this->drawable.getDrawModules(); *drawModule != nullptr; ++drawModule) {
        if (ObjectDrawInterface* objectDrawInterface = (*drawModule)->getObjectDrawInterface()) {
            objectDrawInterface->setHidden(hidden);
        }
    }
}
