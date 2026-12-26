import Foundation

/// A player of the map's SidesList; placed objects are owned by its default team.
struct MapPlayer: Hashable, Identifiable {
    let name: String
    let displayName: String
    let team: String
    let color: UInt32
    let neutral: Bool
    /// A start position of a multiplayer map (1..: whoever starts there in the game owns the
    /// object), 0 a player of the map's SidesList.
    var start = 0
    var id: String { team }
    var label: String {
        if neutral { return "Neutral" }
        if start > 0 { return "Start \(start)" }
        return displayName.isEmpty || displayName == name ? name : "\(displayName) (\(name))"
    }
}
