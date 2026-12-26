import Foundation

/// A height tool's brush under the cursor (world units): full inside `radius`, fading to `radius` + `feather`.
struct BrushFeedback: Equatable {
    var center: SIMD2<Float>
    var radius: Float
    var feather: Float
    var square: Bool
}
