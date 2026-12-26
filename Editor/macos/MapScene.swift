import Foundation

/// Everything of the open map but its models (those come later, see MapModelData).
struct MapScene {
    var key = ""  // changes when another map (or the same one again) is opened
    var name = ""
    var width = 0
    var height = 0
    var border = 0
    var playable = SIMD4<Float>(0, 0, 0, 0)
    var lighting = [Float](repeating: 0, count: 18)
    var heights = Data()
    var atlas: PreviewTexture?
    var waterTexture: PreviewTexture?
    var waterColor = SIMD4<Float>(0.5, 0.6, 1, 0.5)
    var waterRepeat: Float = 32
    /// Each chunk: its vertices, its triangles and the triangles of its impassable cells (the passability overlay).
    var terrain: [TerrainChunk] = []
    var terrainIds: [Int64] = []  // the map_terrain row of each chunk
    var terrainRevisions: [Int64] = []  // each chunk's revision (0: as opened)
    var terrainRevision: Int64 = -1  // grows when the ground changes: `heights` and some chunks are new
    var atlasRevision: Int64 = -1  // grows when `atlas` was made again (the map's texture classes changed)
    var water: [(vertices: Data, indices: Data)] = []
    var objects: [MapObjectItem] = []
    var links: [MapLink] = []
    var objectsRevision: Int64 = -1  // grows when edits change `objects` or `links`
    var polygonTriggers: [MapPolygonTrigger] = []
    var polygonRevision: Int64 = -1  // grows when edits change `polygonTriggers` or `water`

    var isEmpty: Bool { heights.isEmpty }

    /// World x/y range of the whole height map (border included).
    var extent: SIMD4<Float> {
        SIMD4(Float(-border) * 10, Float(-border) * 10, Float(width - 1 - border) * 10, Float(height - 1 - border) * 10)
    }

    /// Ground height at a world position (bilinear, like the core's groundHeight).
    func groundHeight(x: Float, y: Float) -> Float {
        guard width > 1, height > 1, heights.count >= width * height else { return 0 }
        let fx = min(max(x / 10 + Float(border), 0), Float(width - 1))
        let fy = min(max(y / 10 + Float(border), 0), Float(height - 1))
        let x0 = min(Int(fx), width - 2), y0 = min(Int(fy), height - 2)
        let tx = fx - Float(x0), ty = fy - Float(y0)
        func at(_ i: Int, _ j: Int) -> Float { Float(heights[heights.startIndex + j * width + i]) * 0.625 }
        let south = at(x0, y0) * (1 - tx) + at(x0 + 1, y0) * tx
        let north = at(x0, y0 + 1) * (1 - tx) + at(x0 + 1, y0 + 1) * tx
        return south * (1 - ty) + north * ty
    }
}
