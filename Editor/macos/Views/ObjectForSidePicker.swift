// The inspector's "For side" picker: the selected objects' objectForSide property. An object of a start position
// is made in the game only for a player of that side; "Every side" removes the property.
import SwiftUI

struct ObjectForSidePicker: View {
    @Environment(EditorModel.self) private var editor
    let objects: [MapObjectItem]

    /// The tag when the selected objects are for different sides.
    private static let severalSides = "\u{1}several"

    var body: some View {
        let sameSide = objects.allSatisfy { $0.side == objects[0].side }
        Picker("For side", selection: Binding(get: { sameSide ? objects[0].side : Self.severalSides },
                                              set: { side in
                                                  if side.isEmpty {
                                                      editor.send(editorCommand("selection.unset", "objectForSide"))
                                                  } else if side != Self.severalSides {
                                                      editor.send(editorCommand("selection.property", "objectForSide",
                                                                                "string", side))
                                                  }
                                              })) {
            if !sameSide { Text("Several").tag(Self.severalSides) }
            Text("Every side").tag("")
            ForEach(editor.sideChoices, id: \.self) { side in Text(side).tag(side) }
        }
        .accessibilityIdentifier("inspector.forSide")
        .help("An object of a start position is made in the game only when the player who starts there is of "
              + "this side; Every side: always")
    }
}
