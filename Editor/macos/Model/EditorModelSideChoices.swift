// The sides the side pickers offer (MapSideFilter, ObjectForSidePicker).
import SwiftUI

extension EditorModel {
    /// The game's playable factions' sides, then the other sides the map's objects are for, each once.
    var sideChoices: [String] {
        var sides: [String] = []
        for side in factions.map(\.side) + mapScene.objects.map(\.side) where !side.isEmpty && !sides.contains(side) {
            sides.append(side)
        }
        return sides
    }
}
