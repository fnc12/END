import SwiftUI

/// The selection: one object with every field, or several with what they share. Every change is
/// a selection.* command; the core applies it to all of them as one undo step.
struct MapObjectInspector: View {
    @Environment(EditorModel.self) private var editor

    var body: some View {
        let objects = editor.mapSelection.compactMap { id in editor.mapScene.objects.first { $0.id == id } }
        if let first = objects.first {
            SelectionForm(objects: objects, properties: editor.mapObjectProperties(of: first.id),
                          others: objects.dropFirst().map { editor.mapObjectProperties(of: $0.id) })
        } else {
            Text("No object selected").foregroundStyle(.secondary)
        }
    }
}
