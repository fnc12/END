import Foundation

/// The cells a texture tool acts on under the cursor (world units): Paint's brush, `cells` across around the cell
/// the core takes as its middle (BrushFalloff::centerIndex: an even width on the corner between cells), square
/// or round; the one cell clicked for Fill, Eyedropper and Blend.
struct CellOutline: Equatable {
    var minimum: SIMD2<Float>
    var maximum: SIMD2<Float>
    var round: Bool

    init(at point: SIMD2<Float>, cells: Int, round: Bool) {
        let width = max(1, cells)
        let shift: Float = width % 2 == 0 ? 5 : 0
        let centerX = Int(((point.x + shift) / 10).rounded(.down))
        let centerY = Int(((point.y + shift) / 10).rounded(.down))
        minimum = SIMD2(Float(centerX - width / 2), Float(centerY - width / 2)) * 10
        maximum = minimum + Float(width) * 10
        self.round = round && width > 3  // up to 3 cells across a round brush covers the whole square
    }
}
