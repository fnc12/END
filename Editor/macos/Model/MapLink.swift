import Foundation

/// A line the map draws between two objects (map_links): a waypoint link, a road or bridge segment.
struct MapLink: Hashable {
    let kind: String
    let from: Int64
    let to: Int64
}
