import Foundation

/// The mouse gesture in progress (map_editor's gesture, drag_dx, drag_dy): kept apart from
/// MapEditorState so a drag does not re-render the bars and the inspector.
struct MapGesture: Equatable {
    var kind = ""
    var drag = SIMD2<Float>(0, 0)
}
