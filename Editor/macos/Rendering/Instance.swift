import simd

struct Instance {
    var transform: simd_float4x4
    var color: SIMD4<Float>
    var tint = SIMD4<Float>(repeating: 1)
}
