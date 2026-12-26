import Foundation

struct MapObjectItem: Identifiable, Hashable {
    let id: Int64
    let templateName: String
    let kind: String        // "model", "marker", "waypoint", "road", "bridge"
    let position: SIMD3<Float>
    let height: Float       // above the ground
    let angle: Float
    let flags: Int
    let modelId: Int64
    let owner: String
    let color: UInt32       // 0xRRGGBB; a start waypoint's is its start position's color
    /// A start waypoint ("Player_<n>_Start"): n, the start position it marks; else 0.
    var start = 0
    /// Its template's Scale and ColorTint on this map (the map's map.ini first).
    var scale: Float = 1
    var tint = SIMD3<Float>(repeating: 1)
    /// The side it is for (objectForSide, "" every side), and whether the view's side filter (view.side) hides it:
    /// a hidden object is neither drawn nor picked.
    var side = ""
    var hidden = false

    func at(_ position: SIMD3<Float>) -> MapObjectItem {
        MapObjectItem(id: id, templateName: templateName, kind: kind, position: position, height: height, angle: angle,
                      flags: flags, modelId: modelId, owner: owner, color: color, start: start, scale: scale, tint: tint,
                      side: side, hidden: hidden)
    }
}
