#pragma once

#include "heights/commands/height_edit.h"
#include "heights/height_outcome.h"
#include "heights/height_stroke.h"
#include "heights/height_tool_state.h"
#include "map_document.h"
#include "polygons/commands/polygon_point.h"

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace end_editor {

    // Runs the height commands on the open map (HeightEdit but the tool itself, which MapEditor sets) and
    // the height tools' mouse strokes. Every change goes through MapDocument::changeTerrain (the undo step
    // keeps the 32 x 32 blocks it touches) and TerrainHeightWriter (the passability bits by the engine's
    // rule). A shape command is one undo step; a stroke is one too (MapEditor opens it at the press and
    // closes it at the release).
    class HeightEditor {
      public:
        // The tool's settings (and the tool, which MapEditor sets): true when `heightEdit` is one of them.
        bool configure(const HeightEdit& heightEdit, HeightToolState& heightToolState) const;

        // The shape commands (the settings too, as configure()).
        HeightOutcome run(const HeightEdit& heightEdit, MapDocument& document, HeightToolState& heightToolState) const;

        // A press of a brush tool (raise, lower, plateau, smooth): the stroke starts, and the brush is
        // applied where it is (WorldBuilder's mouseDown calls mouseMoved).
        void beginStroke(const MapDocument& document, HeightTool heightTool, HeightStroke& heightStroke) const;

        // The brush applied at a ground point. `now` is the editor's clock in milliseconds: raise and lower
        // apply at most once every 60 ms (MoundTool's MIN_DELAY_TIME), none: every time; plateau not twice
        // on the same sample in a row (BrushTool). True when it applied.
        bool applyBrush(MapDocument& document,
                        const HeightToolState& heightToolState,
                        HeightStroke& heightStroke,
                        const PolygonPoint& polygonPoint,
                        std::optional<std::int64_t> now) const;

        // The release: what the stroke changed, for the note.
        HeightOutcome endStroke(const MapDocument& document, const HeightStroke& heightStroke) const;

        // The ramp tool's release: the ramp from the press to the release at the tool's width, both ends at
        // the ground.
        HeightOutcome ramp(MapDocument& document,
                           const HeightToolState& heightToolState,
                           const PolygonPoint& startPolygonPoint,
                           const PolygonPoint& endPolygonPoint) const;

        // World units to the brush's whole samples (rounded): the width 1..51, the feather 0..20.
        std::int32_t brushSamples(float worldUnits, std::int32_t lowest, std::int32_t highest) const;

        // World units to whole height steps of 0.625 (rounded), within lowest..highest.
        std::int32_t heightSteps(float worldUnits, std::int32_t lowest, std::int32_t highest) const;

        // The note of a height edit: what changed between `heightsBefore` / `passabilityBefore` and the
        // terrain now, inside the rectangle (samples and cells).
        std::string describe(std::string_view what,
                             const MapTerrain& terrain,
                             const std::vector<std::uint8_t>& heightsBefore,
                             const std::vector<std::uint8_t>& passabilityBefore,
                             const TerrainRectangle& terrainRectangle) const;

      private:
        HeightOutcome rampBetween(MapDocument& document, const RampTerrain& rampTerrain) const;
    };
}
