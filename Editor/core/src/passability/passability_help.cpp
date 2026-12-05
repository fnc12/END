#include "passability/passability_help.h"

namespace end_editor {

    std::vector<EditorTermRow> PassabilityHelp::terms() const {
        return {
            EditorTermRow{0,
                          "terrain",
                          "passability_brush",
                          "Passability brush",
                          "WorldBuilder's Tile and Big Tile tools with \"Painting pathing info\" on: every cell under "
                          "the brush (round or square, its width in cells) gets its passability bit set (impassable) "
                          "or cleared (passable), whatever its slope. The game's pathfinder reads the stored bit, so "
                          "an impassable line on flat ground is a wall no ground unit crosses, and a passable steep "
                          "slope can be climbed. A later height edit over those cells sets their bits by the engine's "
                          "rule again, as WorldBuilder's does. The whole stroke is one undo step."},
            EditorTermRow{0,
                          "terrain",
                          "passability_mode",
                          "Passable / Impassable",
                          "What the Passability brush paints: Impassable sets the bit (the cell becomes a cliff for "
                          "the pathfinder, CELL_CLIFF: no ground unit enters it and nothing is built on it), "
                          "Passable clears it. WorldBuilder's two buttons; Impassable at first, as there. The "
                          "terrain.passability command also takes auto: the engine's rule from the heights."},
            EditorTermRow{0,
                          "terrain",
                          "passability_overlay",
                          "Passability overlay",
                          "Draws every cell whose stored bit is set (impassable) in red: what the game uses, painted "
                          "or made by the heights. WorldBuilder's View > Show Impassable Areas (which colors by "
                          "slope as well). It is shown while the Passability brush is the tool, and with this switch "
                          "for the other tools."},
        };
    }
}
