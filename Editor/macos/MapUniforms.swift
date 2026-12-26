import simd

struct MapUniforms {
    var viewProjection: simd_float4x4
    var terrainToLight: SIMD4<Float>
    var terrainAmbient: SIMD4<Float>
    var terrainDiffuse: SIMD4<Float>
    var objectToLight: SIMD4<Float>
    var objectAmbient: SIMD4<Float>
    var objectDiffuse: SIMD4<Float>
    var playable: SIMD4<Float>
    var water: SIMD4<Float>
    var params: SIMD4<Float>
}
