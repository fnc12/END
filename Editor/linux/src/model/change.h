#pragma once

namespace end_editor::client {

    // What a read of the store changed; views refresh only what they show.
    enum class Change {
        status,
        objects,
        maps,
        // Another map (or none): scene, players, warnings.
        map,
        // Edits: objects, links.
        mapObjects,
        mapModels,
        // Undo and redo counts, edited, saved path, the map's state and loading progress.
        mapEdit,
        // map_editor: tool, note, picker...
        editor,
        selection,
        gesture,
        play,
        preview,
        saveConflict,
        // The open map's own objects: command sets, buttons, weapons, notes, map.ini.
        layer,
        // The open map's END triggers (map_trigger_*).
        triggers,
        // The polygon triggers, the layer, the selected one, the points being drawn.
        polygons,
        // The open map's properties and strings.
        properties,
        // The ground: heights, chunks built again, the terrain texture.
        terrain,
        // The texture palette (terrain_textures, its swatches) and the map's use of the terrain texture.
        textures,
    };
}
