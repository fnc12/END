#include "heights/height_help.h"

namespace end_editor {

    std::vector<EditorTermRow> HeightHelp::terms() const {
        return {
            EditorTermRow{0,
                          "terrain",
                          "height",
                          "Ground height",
                          "The map's HeightMapData: one byte per sample (0..255), a sample every 10 world units "
                          "(MAP_XY_FACTOR), a step of 0.625 world units (MAP_HEIGHT_SCALE), so the ground is 0 to "
                          "159.375 high. The game draws the ground through the samples and puts every object on it: "
                          "an object's own height is above the ground, so it follows when the ground moves."},
            EditorTermRow{0,
                          "terrain",
                          "raise",
                          "Raise",
                          "WorldBuilder's Mound tool: while the mouse is held, every 60 ms (MoundTool's "
                          "MIN_DELAY_TIME) each sample under the brush gets the strength more, the feather less, "
                          "never above 159.375. Undo takes back the whole stroke."},
            EditorTermRow{0,
                          "terrain",
                          "lower",
                          "Lower",
                          "WorldBuilder's Dig tool: like Raise, the other way, never below 0."},
            EditorTermRow{0,
                          "terrain",
                          "plateau",
                          "Plateau",
                          "WorldBuilder's Brush tool: pulls the ground under the brush to the height, the feather "
                          "part of the way. Going over the same place again does not undo what the stroke made: a "
                          "raise stays a raise."},
            EditorTermRow{0,
                          "terrain",
                          "smooth",
                          "Smooth",
                          "WorldBuilder's Feather tool: each sample under the brush moves towards the average of the "
                          "samples around it (the radius), a little more with every mouse move (the rate). Rounds "
                          "hills and softens cliffs."},
            EditorTermRow{0,
                          "terrain",
                          "ramp",
                          "Ramp",
                          "WorldBuilder's Ramp tool: press at one end, release at the other; the ground on a band of "
                          "the ramp's width between them becomes a straight slope from the ground's height at the "
                          "press to the ground's height at the release. Vehicles climb a cliff only where a ramp "
                          "makes it less steep than the passability rule."},
            EditorTermRow{0,
                          "terrain",
                          "brush",
                          "Brush",
                          "Round or square, its width in samples of 10 world units (WorldBuilder: 1 to 51). An even "
                          "width is centered between samples, an odd one on a sample, like WorldBuilder's "
                          "getCenterIndex."},
            EditorTermRow{0,
                          "terrain",
                          "feather",
                          "Feather",
                          "How many samples around the brush take less and less of it, down to nothing "
                          "(WorldBuilder's calcRoundBlendFactor: full inside half the width, then a straight fall over "
                          "the feather). 0 is a hard edge."},
            EditorTermRow{0,
                          "terrain",
                          "strength",
                          "Strength",
                          "How much Raise and Lower add or take away every 60 ms while the mouse is held: whole "
                          "steps of 0.625 world units, 1 to 21 (WorldBuilder's mound height; its default is 3)."},
            EditorTermRow{0,
                          "terrain",
                          "target",
                          "Plateau height",
                          "The height Plateau pulls the ground to, world units 0 to 159.375 (WorldBuilder's brush "
                          "height; its default is 16 steps, 10 world units)."},
            EditorTermRow{0,
                          "terrain",
                          "smoothing",
                          "Rate and radius",
                          "Smooth's rate (1 to 10): with every mouse move a sample takes 5 x rate / 255 more of the "
                          "average. The radius (1 to 5 samples) is how far around it is averaged. WorldBuilder's "
                          "feather options, default rate 2, radius 1."},
            EditorTermRow{0,
                          "terrain",
                          "ramp_width",
                          "Ramp width",
                          "How wide the ramp's band is, world units across. WorldBuilder's ramp option of 20 is the "
                          "band's half (BuildRectFromSegmentAndWidth goes that far on each side), so its default band "
                          "is 40 wide."},
            EditorTermRow{0,
                          "terrain",
                          "passability",
                          "Passability (cliff)",
                          "One bit per cell in the map's BlendTileData: set, the cell is a cliff, impassable for "
                          "the pathfinder (CELL_CLIFF), and nothing can be built on it. The game uses the stored "
                          "bit. Every height edit sets the bits of the cells it touches by the engine's rule, like "
                          "WorldBuilder's setHeight: a cell is a cliff when its highest and lowest corners differ by "
                          "more than 9.8 world units (PATHFIND_CLIFF_SLOPE_LIMIT_F), a step of 16 or more."},
        };
    }
}
