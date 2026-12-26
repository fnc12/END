import Foundation

/// What the renderer draws over the map besides the store's objects.
struct MapOverlay: Equatable {
    var selection: [Int64] = []
    var gesture = MapGesture()
    var roadStart: SIMD2<Float>?
    var pending: SIMD2<Float>?
    var polygons = PolygonTriggerEditorState()
    var brush: BrushFeedback?
    var ramp: [SIMD2<Float>]?  // the ramp being dragged: from, to
    var rampWidth: Float = 0
    var cells: CellOutline?  // a texture tool's cells under the cursor
    var passability = false  // the passability overlay: the chunks' impassable cells in red
}
