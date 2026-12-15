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

///////////////////////////////////////////////////////////////////////////////////////
// FILE: OptionPreferences.h
// Author: Matthew D. Campbell, April 2002
// Description: Saving/Loading of option preferences
///////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "WW3D2/ww3d.h"
#include "WW3D2/texturefilter.h"

#include "Common/UserPreferences.h"
#include "GameClient/MapListTab.h"

#include <optional>

using CursorCaptureMode = UnsignedInt;
using ScreenEdgeScrollMode = UnsignedInt;

//-----------------------------------------------------------------------------
// OptionsPreferences options menu class
//-----------------------------------------------------------------------------
class OptionPreferences : public UserPreferences {
  public:
    OptionPreferences();
    virtual ~OptionPreferences() override;

    enum AntiAliasingMode CPP_11( : Int){AntiAliasingMode_OFF = 0,
                                         AntiAliasingMode_MSAA_2X,
                                         AntiAliasingMode_MSAA_4X,
                                         AntiAliasingMode_MSAA_8X,
                                         AntiAliasingMode_Count};

    Bool loadFromIniFile();

    WW3D::MultiSampleModeEnum getAntiAliasing() const;
    TextureFilterClass::TextureFilterMode getTextureFilterMode() const;
    TextureFilterClass::AnisotropicFilterMode getTextureAnisotropyLevel() const;
    UnsignedInt getLANIPAddress();
    UnsignedInt getOnlineIPAddress();
    void setLANIPAddress(AsciiString IP);
    void setOnlineIPAddress(AsciiString IP);
    void setLANIPAddress(UnsignedInt IP);
    void setOnlineIPAddress(UnsignedInt IP);
    Bool getArchiveReplaysEnabled() const;
    void setArchiveReplaysEnabled(Bool enabled);
    Bool getAlternateMouseModeEnabled();
    Bool getRightMouseScrollWithAlternateMouseEnabled() const;
    // GeneralsX @feature fbraz3 20/11/2026 Option to enable/disable Command+Left-Click-Drag map panning on macOS
    Bool getCommandDragScrollEnabled() const;
    void setCommandDragScrollEnabled(Bool enabled);
    // GeneralsX @feature ClaudeCode 22/11/2026 Hor+ camera projection options for displays wider than 16:9
    Bool getUltrawideHorPlusEnabled() const;
    void setUltrawideHorPlusEnabled(Bool val);
    Real getUltrawideMaxHorizontalFOV() const;
    void setUltrawideMaxHorizontalFOV(Real val);
    // GeneralsX @feature ClaudeCode 22/11/2026 Centred 16:9 UI layout on displays wider than 16:9
    Bool getUltrawideUIEnabled() const;
    void setUltrawideUIEnabled(Bool val);
    Bool getRetaliationModeEnabled() const;  // GeneralsX @refactor fnc12 15/12/2026 const: it only reads.
    Bool getDoubleClickAttackMoveEnabled() const;  // GeneralsX @refactor fnc12 14/12/2026 const: it only reads.
    Int getJpegQuality() const;
    // GeneralsX @feature fnc12 07/12/2026 FrameHitchLogMs: frames longer than this go to FrameHitches.log (0: off).
    UnsignedInt getFrameHitchLogMilliseconds() const;
    // GeneralsX @feature fnc12 14/12/2026 MapDialogTab: the map dialog's tab the player chose last (GameClient/MapListTabs.h).
    std::optional<MapListTab> getMapDialogTab() const;
    void setMapDialogTab(MapListTab tab);
    // GeneralsX @feature fnc12 15/12/2026 UpdateCheck: "no" switches off the main menu's check for a newer END
    // (Common/UpdateCheck.h); on when the line is missing.
    Bool getUpdateCheckEnabled() const;
    Real getScrollFactor() const;  // GeneralsX @refactor fnc12 07/12/2026 const: it only reads.
    Bool getDrawScrollAnchor();
    Bool getMoveScrollAnchor();
    Bool getCursorCaptureEnabledInWindowedGame() const;
    Bool getCursorCaptureEnabledInWindowedMenu() const;
    Bool getCursorCaptureEnabledInFullscreenGame() const;
    Bool getCursorCaptureEnabledInFullscreenMenu() const;
    CursorCaptureMode getCursorCaptureMode() const;
    Bool getScreenEdgeScrollEnabledInWindowedApp() const;
    Bool getScreenEdgeScrollEnabledInFullscreenApp() const;
    ScreenEdgeScrollMode getScreenEdgeScrollMode() const;
    Int getFirewallBehavior();
    Short getFirewallPortAllocationDelta();
    UnsignedShort getFirewallPortOverride();
    Bool getFirewallNeedToRefresh();
    Bool usesSystemMapDir();
    AsciiString getPreferred3DProvider();
    AsciiString getSpeakerType();
    Real getSoundVolume();
    Real get3DSoundVolume();
    Real getSpeechVolume();
    Real getMusicVolume();
    Real getMoneyTransactionVolume() const;
    Bool saveCameraInReplays();
    Bool useCameraInReplays();
    Bool getPlayerObserverEnabled() const;
    Int getStaticGameDetail();
    Int getIdealStaticGameDetail();
    Real getGammaValue();
    Int getTextureReduction() const;  // GeneralsX @refactor fnc12 08/12/2026 const: it only reads.
    // GeneralsX @feature fnc12 08/12/2026 TerrainTextureMaxSize: the terrain atlases' width (2048, 4096 or 8192)
    // instead of the one the device can afford (Common/TerrainTextureSize.h); 0 when not set.
    Int getTerrainTextureMaxSize() const;
    void getResolution(Int* xres, Int* yres);
    Bool get3DShadowsEnabled();
    Bool get2DShadowsEnabled();
    Bool getCloudShadowsEnabled();
    Bool getLightmapEnabled();
    Bool getSmoothWaterEnabled();
    Bool getTreesEnabled();
    Bool getExtraAnimationsDisabled();
    Bool getUseHeatEffects();
    Bool getDynamicLODEnabled();
    Bool getFPSLimitEnabled();
    Bool getBuildingOcclusionEnabled();
    Int getParticleCap();

    Int getCampaignDifficulty();
    void setCampaignDifficulty(Int diff);

    Int getNetworkLatencyFontSize();
    Int getRenderFpsFontSize();
    Int getSystemTimeFontSize();
    Int getGameTimeFontSize();
    Int getPlayerInfoListFontSize();

    Real getResolutionFontAdjustment();

    Bool getShowMoneyPerMinute() const;

    Real getMaxCameraHeight() const;
    Real getMinCameraHeight() const;
    Real getCameraPitch() const;
    Real getTerrainDrawDistanceScale() const;
    // GeneralsX @feature fbraz3 14/10/2026 Camera height and terrain draw distance preference setters
    void setMaxCameraHeight(Real val);
    void setTerrainDrawDistanceScale(Real val);
    Real getGameWindowTransitionSpeedMultiplier() const;
    // GeneralsX @feature felipebraz 17/09/2026 Skirmish simulation tick rate configuration (#281)
    Int getSkirmishTickRate() const;

    // GeneralsX @feature fbraz3 08/10/2026 Enhanced graphics & lighting options
    Bool getAdvancedShadows(Bool defaultVal = TRUE) const;
    Bool getAdvancedLighting(Bool defaultVal = TRUE) const;
    Bool getUseShadowVolumesForSkins(Bool defaultVal = TRUE) const;
    Bool getExtendedShadowFrustumCulling(Bool defaultVal = TRUE) const;
    Bool getNaturalSunElevation(Bool defaultVal = TRUE) const;
    Bool getShadowsForProjectiles(Bool defaultVal = TRUE) const;
    Bool getShadowsForProps(Bool defaultVal = TRUE) const;
    Bool getBridgeShadows(Bool defaultVal = TRUE) const;
    Bool getWaterReflections(Bool defaultVal = TRUE) const;
    Bool getExplosionDynamicLights(Bool defaultVal = TRUE) const;
    Bool getVehicleHeadlights(Bool defaultVal = TRUE) const;
    Bool getEnablePostProcessing(Bool defaultVal = TRUE) const;
    Bool getPostProcessBloom(Bool defaultVal = TRUE) const;
    Bool getPostProcessHDR(Bool defaultVal = TRUE) const;
    Bool getPostProcessFXAA(Bool defaultVal = FALSE) const;
    // GeneralsX @feature Mr. Meeseeks 16/10/2026 Option to toggle air unit ground indicator
    Bool getAirUnitGroundIndicator(Bool defaultVal = TRUE) const;

    void setAdvancedShadows(Bool val);
    void setAdvancedLighting(Bool val);
    void setUseShadowVolumesForSkins(Bool val);
    void setExtendedShadowFrustumCulling(Bool val);
    void setNaturalSunElevation(Bool val);
    void setShadowsForProjectiles(Bool val);
    void setShadowsForProps(Bool val);
    void setBridgeShadows(Bool val);
    void setWaterReflections(Bool val);
    void setExplosionDynamicLights(Bool val);
    void setVehicleHeadlights(Bool val);
    void setEnablePostProcessing(Bool val);
    void setPostProcessBloom(Bool val);
    void setPostProcessHDR(Bool val);
    void setPostProcessFXAA(Bool val);
    void setAirUnitGroundIndicator(Bool val);
};
