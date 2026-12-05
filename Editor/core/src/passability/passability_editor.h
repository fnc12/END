#pragma once

#include "heights/height_tool_state.h"
#include "map_document.h"
#include "passability/commands/passability_edit.h"
#include "passability/passability_outcome.h"
#include "passability/passability_stroke.h"
#include "passability/passability_tool_state.h"
#include "polygons/commands/polygon_point.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace end_editor {

    // Runs the passability commands on the open map and the Passability brush's strokes. A cell's stored bit is
    // what the game's pathfinder reads (getCliffState: CELL_CLIFF), so painting "impassable" on flat ground
    // makes a wall no ground unit crosses, and "passable" on a steep slope lets them climb it (the owner's
    // decision 4). A later height edit over a painted cell gives it the engine's rule again (WorldBuilder's
    // setHeight). Every change is one undo step through MapDocument::changeTerrain.
    class PassabilityEditor {
      public:
        // The settings (SetPassabilityMode, ShowPassability): true when `passabilityEdit` is one of them.
        bool configure(const PassabilityEdit& passabilityEdit, PassabilityToolState& passabilityToolState) const;

        // The command an AI uses (terrain.passability); the settings too, as configure().
        PassabilityOutcome run(const PassabilityEdit& passabilityEdit,
                               MapDocument& document,
                               PassabilityToolState& passabilityToolState) const;

        // The press: the stroke starts with the tool's mode (the document's step is open).
        void beginStroke(const PassabilityToolState& passabilityToolState, PassabilityStroke& passabilityStroke) const;

        // The brush applied from where it was last to the ground point (TileTool's mouseMoved: every half cell
        // on the way, each cell under the brush, WorldBuilder's setCliff). True when a bit changed.
        bool applyBrush(MapDocument& document,
                        const HeightToolState& heightToolState,
                        PassabilityStroke& passabilityStroke,
                        const PolygonPoint& polygonPoint) const;

        // The release: the note of what the stroke changed.
        PassabilityOutcome endStroke(const PassabilityStroke& passabilityStroke) const;

      private:
        // Every cell whose middle is in the shape gets the mode.
        PassabilityOutcome paint(MapDocument& document, const PaintPassability& paintPassability) const;

        // "<what>: N cells became impassable (cliff), M passable".
        std::string describe(std::string_view what, std::int64_t madeImpassable, std::int64_t madePassable) const;
    };
}
