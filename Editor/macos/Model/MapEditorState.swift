import Foundation

/// The core's map_editor row: the placement tool, what waits for input, the note. The client
/// shows it and sends commands; it decides nothing itself.
struct MapEditorState: Equatable {
    var tool = "object"
    var templateName = ""
    var roadType = ""
    var team = ""
    var angle: Double = 0
    var picker = false
    var pending: SIMD2<Float>?
    var roadStart: SIMD2<Float>?
    var note = ""
    var noteKind = ""
    var noteSerial: Int64 = 0
    var selectionRevision: Int64 = -1
    var selectionCount = 0
    var clipboardCount = 0
    var revision: Int64 = -1
    var heights = HeightToolSettings()
    var heightTool: Bool { HeightToolSettings.tools.contains(tool) }
    /// The Terrain.ini texture Paint and Fill use (map_editor.texture).
    var texture = ""
    var textureTool: Bool { Self.textureTools.contains(tool) }
    /// What the Passability brush paints, "passable" or "impassable" (map_editor.passability_mode).
    var passabilityMode = "impassable"
    /// The passability overlay's switch (map_editor.passability_shown) and whether the overlay is drawn: switched
    /// on, or the Passability brush is the tool (map_editor.passability_visible).
    var passabilityShown = false
    var passabilityVisible = false
    /// The side whose objects the view shows, "" every side (map_editor.side_shown, view.side).
    var sideShown = ""

    /// The tools of the Textures row: the texture tools, the Cliff texture tool and the Passability brush.
    static let textureTools = ["paint", "fill", "eyedropper", "blend", "cliff_texture", "passability"]
}
