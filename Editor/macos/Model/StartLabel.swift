import Foundation

/// A start waypoint's label ("Start 2") as the map view last drew it, in view points (origin top
/// left): `anchor` is the waypoint's top, the label's pointer touches it.
struct StartLabel: Equatable {
    let start: Int
    let object: Int64
    let color: UInt32
    let anchor: CGPoint
    let frame: CGRect
}
