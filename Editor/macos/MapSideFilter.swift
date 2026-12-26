// The "Side" picker under the map: the core's side filter (view.side, map_editor.side_shown). It shows the objects
// for one side and those for every side; the core hides the others, and they are neither drawn nor picked.
import SwiftUI

struct MapSideFilter: View {
    @Environment(EditorModel.self) private var editor

    var body: some View {
        let sideShown = editor.mapEditor.sideShown
        Picker("Side", selection: Binding(get: { sideShown }, set: { editor.send(editorCommand("view.side", $0)) })) {
            Text("All sides").tag("")
            ForEach(editor.sideChoices, id: \.self) { side in Text(side).tag(side) }
            if !sideShown.isEmpty && !editor.sideChoices.contains(sideShown) {
                Text(sideShown).tag(sideShown)
            }
        }
        .fixedSize()
        .accessibilityIdentifier("map.sideShown")
        .help("Show only the objects for one side (their For side) and the objects for every side")
    }
}
