import Foundation

/// A terrain chunk of the store (map_terrain): its 56-byte vertices (position first), its uint32 triangles and the
/// triangles of its cells whose stored passability bit is set (impassable_indices, into the same vertices).
struct TerrainChunk {
    var vertices: Data
    var indices: Data
    var impassable: Data
}
