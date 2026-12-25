#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace end_editor::agent {

    // The user's tool, selection, clipboard, note and polygon triggers and water tool (the map_editor row): "editor" of a state.
    struct MapEditorState {
        std::string tool;
        std::string templateName;
        std::string roadType;
        std::string team;
        double angle = 0;
        bool picker = false;
        bool pending = false;
        std::string note;
        std::string noteKind;
        std::int64_t noteSerial = 0;
        int selectionCount = 0;
        int clipboardCount = 0;
        bool polygonsShown = false;  // the layer (polygon.show)
        bool polygonsVisible = false;  // drawn: the layer or the polygon tool
        std::optional<std::int64_t> polygon;  // the selected polygon trigger's id
        int polygonPoint = -1;
        int draftCount = 0;
        bool waterAreasVisible = false;  // their outlines drawn: every polygon trigger is, or the water tool
        std::string waterMode;  // the water tool's right click: "area" | "fill"
        int waterHeight = 0;  // the height the water tool gives a new water area
        // The height tools' settings (world units): the brush ("round" | "square"), width, feather, raise and
        // lower's strength, plateau's height, smooth's rate and radius (samples), the ramp's width.
        std::string brushShape;
        double brushWidth = 0;
        double brushFeather = 0;
        double heightStrength = 0;
        double heightTarget = 0;
        int smoothRate = 0;
        int smoothRadius = 0;
        double rampWidth = 0;
        std::string texture;  // the texture tools': the Terrain.ini texture Paint and Fill use
        // The Passability brush: what it paints ("passable" | "impassable"); the overlay switched on
        // (terrain.passability_overlay) and drawn (on, or the brush is the tool).
        std::string passabilityMode;
        bool passabilityShown = false;
        bool passabilityVisible = false;
        std::string sideShown;  // view.side: the side whose objects the view shows, "" every side

        bool operator==(const MapEditorState&) const = default;
    };
}
