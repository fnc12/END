import Foundation

struct MapModelData {
    let id: Int64
    let name: String
    let ready: Bool
    let message: String
    let boundsMin: SIMD3<Float>
    let boundsMax: SIMD3<Float>
    let parts: [MapModelPart]
}
