import Foundation

struct MapModelPart {
    let texture: String
    let blend: Int
    let houseColor: Int
    let vertices: Data  // 36-byte records, bind pose
    let indices: Data
}
