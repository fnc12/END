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

// GeneralsX @bugfix fnc12 11/12/2026 The water, terrain tracks, smudges and snow across a device reset
// (W3DDevice/GameClient/W3DTerrainVisualResetHook.h). The order is EA's (BaseHeightMapRenderObjClass).

#include "W3DDevice/GameClient/W3DTerrainVisualResetHook.h"

#include "W3DDevice/GameClient/W3DSmudge.h"
#include "W3DDevice/GameClient/W3DSnow.h"
#include "W3DDevice/GameClient/W3DTerrainTracks.h"
#include "W3DDevice/GameClient/W3DWater.h"

void W3DTerrainVisualResetHook::ReleaseResources() {
    if (TheWaterRenderObj) {
        TheWaterRenderObj->ReleaseResources();
    }
    if (TheTerrainTracksRenderObjClassSystem) {
        TheTerrainTracksRenderObjClassSystem->ReleaseResources();
    }
    if (TheSmudgeManager) {
        TheSmudgeManager->ReleaseResources();
    }
    if (TheSnowManager) {
        static_cast<W3DSnowManager*>(TheSnowManager)->ReleaseResources();
    }
}

void W3DTerrainVisualResetHook::ReAcquireResources() {
    if (TheWaterRenderObj) {
        TheWaterRenderObj->ReAcquireResources();
    }
    if (TheTerrainTracksRenderObjClassSystem) {
        TheTerrainTracksRenderObjClassSystem->ReAcquireResources();
    }
    if (TheSmudgeManager) {
        TheSmudgeManager->ReAcquireResources();
    }
    if (TheSnowManager) {
        static_cast<W3DSnowManager*>(TheSnowManager)->ReAcquireResources();
    }
}
