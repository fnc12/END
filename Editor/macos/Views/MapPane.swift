import Foundation

/// What the Maps mode shows of the open map: the map itself, its END triggers or EA's scripts
/// (read-only, "Legacy scripts").
enum MapPane: String, CaseIterable, Identifiable {
    case map = "Map", triggers = "Triggers", scripts = "Scripts"
    var id: String { rawValue }
    var title: String { self == .scripts ? "Legacy scripts" : rawValue }
}
