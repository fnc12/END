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

// FILE: W3DDisplay.h /////////////////////////////////////////////////////////
//
// W3D Implementation for the W3D Display which is responsible for creating
// and maintaining the entire visual display
//
// Author: Colin Day, April 2001
//
///////////////////////////////////////////////////////////////////////////////

#pragma once

#include "GameClient/Display.h"
#include "WW3D2/lightenvironment.h"
#include "W3DDevice/GameClient/W3DProfilerFrameCapture.h"
#include "W3DDevice/GameClient/W3DCrtPowerOffEffect.h"
#include "W3DDevice/GameClient/W3DModelCameoTextures.h"
#include "W3DDevice/GameClient/W3DShaderManagerResetHook.h"

#include <memory>

class VideoBuffer;
class W3DDebugDisplay;
class W3DPostProcess;
class DisplayString;
class W3DAssetManager;
class LightClass;
class Render2DClass;
class RTS3DScene;
class RTS2DScene;
class RTS3DInterfaceScene;
class TextureClass;
struct CrtPowerOffFrame;

// TheSuperHackers @info Number of quantized ticks per second. One tick is 1 s / 62500 = 16 microseconds.
// A 16 bit tick count therefore covers frame durations from 16 us up to 65535 ticks = ~1.049 s.
constexpr const Real QuantizedTicksPerSecond = 62500.0f;

// TheSuperHackers @info Stores a frame duration as a 16 bit count of 16 us ticks.
// Durations above ~1.049 s are clamped to 65535 ticks, and durations of zero or less to 1 tick.
class QuantizedUnsignedShort {
  public:
    QuantizedUnsignedShort() : m_value(0) {}
    explicit QuantizedUnsignedShort(UnsignedShort val) : m_value(val) {}

    static QuantizedUnsignedShort fromSeconds(Real seconds) {
        Int64 ticks = (Int64)(seconds * QuantizedTicksPerSecond + 0.5f);
        if (ticks >= 65535) {
            return QuantizedUnsignedShort(65535);
        }
        if (ticks <= 0) {
            return QuantizedUnsignedShort(1);
        }
        return QuantizedUnsignedShort((UnsignedShort)ticks);
    }

    UnsignedShort getValue() const {
        return m_value;
    }
    void setValue(UnsignedShort val) {
        m_value = val;
    }

    Real toFPS() const {
        return QuantizedTicksPerSecond / (Real)m_value;
    }
    Real toSeconds() const {
        return (Real)m_value / QuantizedTicksPerSecond;
    }

  private:
    UnsignedShort m_value;
};

//=============================================================================
/** W3D implementation of the game display which is responsible for creating
  * all interaction with the screen and updating the display
	*/
class W3DDisplay : public Display {

  public:
    W3DDisplay();
    ~W3DDisplay() override;

    void init() override;  ///< initialize or re-initialize the system
    void reset() override;  ///< Reset system

    void setWidth(UnsignedInt width) override;
    void setHeight(UnsignedInt height) override;
    Bool getViewportRect(Int& x, Int& y, Int& width, Int& height) const override;
    Bool setDisplayMode(UnsignedInt xres, UnsignedInt yres, UnsignedInt bitdepth, Bool windowed) override;
    Int getDisplayModeCount() override;  ///<return number of display modes/resolutions supported by video card.
    UnsignedInt getPresentedFrameCount() const override;
    UnsignedInt getFailedPresentCount() const override;
    void getDisplayModeDescription(Int modeIndex,
                                   Int* xres,
                                   Int* yres,
                                   Int* bitDepth) override;  ///<return description of mode
    void setGamma(Real gamma, Real bright, Real contrast, Bool calibrate) override;
    void doSmartAssetPurgeAndPreload(std::string_view usageText) override;
#if defined(RTS_DEBUG)
    void dumpAssetUsage(const char* mapname) override;
#endif

    //---------------------------------------------------------------------------
    // Drawing management
    void setClipRegion(IRegion2D* region) override;  ///< Set clip rectangle for 2D draw operations.
    Bool isClippingEnabled() override {
        return m_isClippedEnabled;
    }
    void enableClipping(Bool onoff) override {
        m_isClippedEnabled = onoff;
    }

    void update() override;  ///< Update the client state of the display
    void step() override;  ///< Do one fixed time step
    void draw() override;  ///< redraw the entire display
    void playCrtPowerOff() override;

    /// @todo Replace these light management routines with a LightManager singleton
    void createLightPulse(const Coord3D* pos,
                          const RGBColor* color,
                          Real innerRadius,
                          Real outerRadius,
                          UnsignedInt increaseFrameTime,
                          UnsignedInt decayFrameTime  //, Bool donut = FALSE
                          ) override;
    void setTimeOfDay(TimeOfDay tod) override;

    /// draw a line on the display in screen coordinates
    void drawLine(Int startX, Int startY, Int endX, Int endY, Real lineWidth, UnsignedInt lineColor) override;

    /// draw a line on the display in screen coordinates
    void drawLine(Int startX,
                  Int startY,
                  Int endX,
                  Int endY,
                  Real lineWidth,
                  UnsignedInt lineColor1,
                  UnsignedInt lineColor2) override;

    /// draw a rect border on the display in pixel coordinates with the specified color
    void drawOpenRect(Int startX, Int startY, Int width, Int height, Real lineWidth, UnsignedInt lineColor) override;

    /// draw a filled rect on the display in pixel coords with the specified color
    void drawFillRect(Int startX, Int startY, Int width, Int height, UnsignedInt color) override;

    /// Draw a percentage of a rectangle, much like a clock (0 to x%)
    void drawRectClock(Int startX, Int startY, Int width, Int height, Int percent, UnsignedInt color) override;

    /// Draw's the remaining percentage of a rectangle (x% to 100)
    void drawRemainingRectClock(Int startX, Int startY, Int width, Int height, Int percent, UnsignedInt color) override;

    /// draw an image fit within the screen coordinates
    void drawImage(const Image* image,
                   Int startX,
                   Int startY,
                   Int endX,
                   Int endY,
                   Color color = 0xFFFFFFFF,
                   DrawImageMode mode = DRAW_IMAGE_ALPHA) override;

    /// draw a video buffer fit within the screen coordinates
    void drawScaledVideoBuffer(VideoBuffer* buffer, VideoStreamInterface* stream) override;
    void drawVideoBuffer(VideoBuffer* buffer, Int startX, Int startY, Int endX, Int endY) override;

    VideoBuffer* createVideoBuffer() override;  ///< Create a video buffer that can be used for this display

    void takeScreenShot(ScreenshotFormat format,
                        Int jpegQuality) override;  //save screenshot in specified format
    void toggleMovieCapture() override;  //enable AVI or frame capture mode.

    void toggleLetterBox() override;  ///<enabled letter-boxed display
    void enableLetterBox(Bool enable) override;  ///<forces letter-boxed display on/off

    Bool isLetterBoxFading() override;  ///<returns true while letterbox fades in/out
    Bool isLetterBoxed() override;

    void clearShroud() override;
    void setShroudLevel(Int x, Int y, CellShroudStatus setting) override;
    void setBorderShroudLevel(UnsignedByte level) override;  ///<color that will appear in unused border terrain.
#if defined(RTS_DEBUG)
    void dumpModelAssets(const char* path) override;  ///< dump all used models/textures to a file.
#endif
    void preloadModelAssets(AsciiString model) override;  ///< preload model asset
    Int getAnimationFrameCount(const AsciiString& animationName) override;
    void preloadTextureAssets(AsciiString texture) override;  ///< preload texture asset

    /// @todo Need a scene abstraction
    static RTS3DScene* m_3DScene;  ///< our 3d scene representation
    static RTS2DScene* m_2DScene;  ///< our 2d scene representation
    static RTS3DInterfaceScene*
        m_3DInterfaceScene;  ///< our 3d interface scene that draws last (for 3d mouse cursor, etc)
    static W3DAssetManager* m_assetManager;  ///< W3D asset manager

    void drawFPSStats();  ///< draw the fps on the screen
    Real getAverageFPS() override;  ///< return the average FPS.
    Real getLow1PercentFPS() override;  ///< return the 1% low FPS.
    Real getCurrentFPS() override;  ///< return the current FPS.
    Int getLastFrameDrawCalls() override;  ///< returns the number of draw calls issued in the previous frame

  protected:
    void initAssets();  ///< init assets for WW3D
    void init3DScene();  ///< init 3D scene for WW3D
    void init2DScene();  ///< init 2D scene for WW3D
    void gatherDebugStats();  ///< compute debug stats
    void drawDebugStats();  ///< display debug stats
    void drawCurrentDebugDisplay();  ///< draws current debug display
    void calculateTerrainLOD();  ///< Calculate terrain LOD.
    void renderLetterBox(UnsignedInt time);  ///< draw letter box border
    void updatePerformanceMetrics();  ///< update the average and 1% low fps metrics.
    void addFpsSample(Real elapsedSeconds);  ///< add a new sample to the history buffer.
    Real calculateAverageFPS(Real timeWindowSeconds);  ///< calculate average FPS over a time window.
    Real calculateLow1PercentFPS(Real timeWindowSeconds);  ///< calculate 1% low FPS over a time window.
    void setup2DRenderState(TextureClass* tex, DrawImageMode mode, Bool grayscale);
    // False while the window is minimized or hidden: the switch-off is not shown then.
    bool isWindowShown() const;
    // One frame of the switch-off, presented.
    void drawCrtPowerOffFrame(const CrtPowerOffFrame& crtPowerOffFrame);
    void onBeginBatch() override;
    void onEndBatch() override;
    void onFlush() override;

    Byte m_initialized;  ///< TRUE when system is initialized
    LightClass* m_myLight[LightEnvironmentClass::MAX_LIGHTS];  ///< light hack for now
    Render2DClass* m_2DRender;  ///< interface for common 2D functions
    IRegion2D m_clipRegion;  ///< the clipping region for images
    Bool m_isClippedEnabled;  ///<used by 2D drawing operations to define clip re
    Real m_averageFPS;  ///< average fps over the last 1.0s.
    Real m_low1PercentFPS;  ///<1% low fps.
    Real m_currentFPS;  ///<current fps value.

    enum {
        FPS_HISTORY_SIZE = 4096
    };  ///< fps time windows cover at most this many frames, so at very high frame rates they span less time
    QuantizedUnsignedShort m_durationHistory[FPS_HISTORY_SIZE];
    Int m_historyOffset;
    Int m_historyCount;
    Int64 m_lastUpdateTime64;
    UnsignedInt m_lastLow1PercentUpdateMs;

    // The textures of the images drawn from models (ModelCameo blocks).
    W3DModelCameoTextures m_modelCameoTextures;

    // The old TV's switch-off that closes the game: the last frame and the star.
    W3DCrtPowerOffEffect crtPowerOffEffect;

    TextureClass* m_batchTexture;
    DrawImageMode m_batchMode;
    Bool m_batchGrayscale;
    Bool m_batchNeedsInit;

#if defined(RTS_DEBUG)
    Int64 m_timerAtCumuFPSStart;
#endif

#ifdef PROFILER_ENABLED
    W3DProfilerFrameCapture* m_profilerFrameCapture;
#endif

    // The shader manager's resources across a device reset, with or without terrain.
    W3DShaderManagerResetHook shaderManagerResetHook;

    // The bloom, tone curve and FXAA pass over the 3D world, made by init() when not headless; null otherwise.
    std::unique_ptr<W3DPostProcess> w3dPostProcess;

    enum {
        FPS,  ///< debug display frames per second
        Frame,  ///< debug display current frame
        Polygons,  ///< debug display polygons
        Vertices,  ///< debug display vertices
        VideoRam,  ///< debug display for video ram used
        DebugInfo,  ///< miscellaneous debug info string
        KEY_MOUSE_STATES,  ///< keyboard modifier and mouse button states.
        MousePosition,  ///< debug display mouse position
        Particles,  ///< debug display particles
        TerrainParticles,  ///< debug display for terrain-conforming particles
        Objects,  ///< debug display total number of objects
        NetIncoming,  ///< debug display network incoming stats
        NetOutgoing,  ///< debug display network outgoing stats
        NetStats,  ///< debug display network performance stats.
        NetFPSAverages,  ///< debug display all players' average fps.
        SelectedInfo,  ///< debug display for the selected object in the UI
        TerrainStats,  ///< debug display for the terrain renderer

        DisplayStringCount
    };

    DisplayString* m_displayStrings[DisplayStringCount];
    DisplayString* m_benchmarkDisplayString;
    DisplayString* m_cinematicDisplayString;

    W3DDebugDisplay* m_nativeDebugDisplay;  ///< W3D specific debug display interface
};
