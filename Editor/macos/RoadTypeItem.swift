import Foundation

struct RoadTypeItem: Hashable, Identifiable {
    let name: String
    let bridge: Bool
    var id: String { name }
}
