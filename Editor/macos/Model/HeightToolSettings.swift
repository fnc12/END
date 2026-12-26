import Foundation

/// The height tools' settings of the core's map_editor row (world units), and the ramp being dragged.
struct HeightToolSettings: Equatable {
    var brushShape = "round"
    var brushWidth: Double = 30
    var brushFeather: Double = 30
    var strength: Double = 1.875
    var target: Double = 10
    var smoothRate = 2
    var smoothRadius = 1
    var rampWidth: Double = 40
    var ramp: [SIMD2<Float>]?  // from, to

    static let tools = ["raise", "lower", "plateau", "smooth", "ramp"]
}
