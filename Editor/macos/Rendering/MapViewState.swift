import Combine
import Foundation
import simd

/// Camera and display options shared by the SwiftUI controls, the view and the renderer.
final class MapViewState: ObservableObject {
    @Published var showModels = true
    @Published var showMarkers = true
    @Published var showWater = true
    var target = SIMD3<Float>(0, 0, 0)
    var yaw: Float = -.pi / 2     // camera south of the target, looking north
    var pitch: Float = 0.85
    var distance: Float = 1000
    let fovY: Float = 0.8
    var eye: SIMD3<Float> {
        target + distance * SIMD3(cos(pitch) * cos(yaw), cos(pitch) * sin(yaw), sin(pitch))
    }

    func viewProjection(aspect: Float) -> simd_float4x4 {
        let view = mapLookAt(eye: eye, center: target, up: SIMD3(0, 0, 1))
        let projection = mapPerspective(fovY: fovY, aspect: aspect, near: max(distance * 0.02, 1),
                                        far: distance * 6 + 5000)
        return projection * view
    }

    /// Frames the playable area from the south.
    func frame(_ scene: MapScene, top: Bool = false) {
        var rect = scene.playable
        if rect.z <= rect.x || rect.w <= rect.y {
            rect = SIMD4(0, 0, Float(max(scene.width - 1 - 2 * scene.border, 1)) * 10,
                         Float(max(scene.height - 1 - 2 * scene.border, 1)) * 10)
        }
        let center = SIMD2((rect.x + rect.z) / 2, (rect.y + rect.w) / 2)
        target = SIMD3(center.x, center.y, scene.groundHeight(x: center.x, y: center.y))
        yaw = -.pi / 2
        pitch = top ? 1.5 : 0.85
        let size = max(rect.z - rect.x, rect.w - rect.y)
        distance = size * 0.5 / tan(fovY / 2) * (top ? 1.05 : 1.15)
    }

    /// Frames a polygon trigger from the south (the list's Frame, a double click on its row).
    func frame(_ polygon: MapPolygonTrigger, scene: MapScene) {
        let center = polygon.center
        target = SIMD3(center.x, center.y, scene.groundHeight(x: center.x, y: center.y))
        yaw = -.pi / 2
        pitch = 1.1
        let size = max(polygon.bounds.z - polygon.bounds.x, polygon.bounds.w - polygon.bounds.y, 60)
        distance = min(max(size * 0.5 / tan(fovY / 2) * 1.6, 40), 30000)
    }

    /// Drag in view points: the ground under the cursor follows it.
    func pan(dx: Float, dy: Float, viewHeight: Float) {
        let scale = 2 * distance * tan(fovY / 2) / max(viewHeight, 1)
        let forward = SIMD3(-cos(yaw), -sin(yaw), 0)
        let right = SIMD3(forward.y, -forward.x, 0)
        target -= right * dx * scale
        target += forward * dy * scale / max(sin(pitch), 0.35)
    }

    func rotate(dx: Float, dy: Float) {
        yaw -= dx * 0.01
        pitch = min(max(pitch + dy * 0.01, 0.15), 1.53)
    }

    func zoom(by factor: Float) {
        distance = min(max(distance * factor, 40), 30000)
    }

    /// Zoom around the ground under `point` (view, origin top left): it stays under the cursor,
    /// like in every map app. Off the terrain it zooms around the middle of the view.
    func zoom(by factor: Float, at point: CGPoint, size: CGSize, scene: MapScene) {
        guard let before = groundPoint(at: point, size: size, scene: scene) else { return zoom(by: factor) }
        zoom(by: factor)
        // The ray through the point now meets the level of that ground point elsewhere; moving the
        // camera sideways by the difference brings it back exactly (even where the ray, zoomed out,
        // would leave the map).
        let (origin, direction) = ray(at: point, size: size)
        guard abs(direction.z) > 1e-4 else { return }
        let after = origin + direction * ((before.z - origin.z) / direction.z)
        target.x += before.x - after.x
        target.y += before.y - after.y
    }

    /// Where the ray through a point of the view (origin top left) meets the terrain: marched in
    /// steps over the height map, then refined by bisection. Nil when it misses the map.
    func groundPoint(at point: CGPoint, size: CGSize, scene: MapScene) -> SIMD3<Float>? {
        guard !scene.isEmpty else { return nil }
        let (origin, direction) = ray(at: point, size: size)
        func above(_ t: Float) -> Bool {
            let p = origin + direction * t
            return p.z > scene.groundHeight(x: p.x, y: p.y)
        }
        let step = max(distance / 400, 2)
        var t: Float = 0
        var hit: Float?
        while t < distance * 8 + 5000 {
            if !above(t + step) {
                hit = t + step
                break
            }
            t += step
        }
        guard var high = hit else { return nil }
        var low = t
        for _ in 0..<24 {
            let middle = (low + high) / 2
            if above(middle) { low = middle } else { high = middle }
        }
        let p = origin + direction * high
        let extent = scene.extent
        guard p.x >= extent.x, p.y >= extent.y, p.x <= extent.z, p.y <= extent.w else { return nil }
        return SIMD3(p.x, p.y, scene.groundHeight(x: p.x, y: p.y))
    }

    /// Where a world point shows in the view (origin top left); nil behind the camera.
    func viewPoint(of world: SIMD3<Float>, size: CGSize) -> CGPoint? {
        let p = viewProjection(aspect: Float(size.width / max(size.height, 1))) * SIMD4(world, 1)
        guard p.w > 0 else { return nil }
        return CGPoint(x: CGFloat((p.x / p.w + 1) / 2) * size.width, y: CGFloat((1 - p.y / p.w) / 2) * size.height)
    }

    /// World ray through a point of the view (origin top left).
    func ray(at point: CGPoint, size: CGSize) -> (origin: SIMD3<Float>, direction: SIMD3<Float>) {
        let x = Float(point.x / max(size.width, 1)) * 2 - 1
        let y = 1 - Float(point.y / max(size.height, 1)) * 2
        let inverse = viewProjection(aspect: Float(size.width / max(size.height, 1))).inverse
        func unproject(_ z: Float) -> SIMD3<Float> {
            let p = inverse * SIMD4(x, y, z, 1)
            return SIMD3(p.x, p.y, p.z) / p.w
        }
        let near = unproject(0), far = unproject(1)
        return (near, simd_normalize(far - near))
    }
}

private func mapLookAt(eye: SIMD3<Float>, center: SIMD3<Float>, up: SIMD3<Float>) -> simd_float4x4 {
    let forward = simd_normalize(center - eye)
    let side = simd_normalize(simd_cross(forward, up))
    let upward = simd_cross(side, forward)
    return simd_float4x4(columns: (
        SIMD4(side.x, upward.x, -forward.x, 0),
        SIMD4(side.y, upward.y, -forward.y, 0),
        SIMD4(side.z, upward.z, -forward.z, 0),
        SIMD4(-simd_dot(side, eye), -simd_dot(upward, eye), simd_dot(forward, eye), 1)))
}

/// Right-handed perspective with Metal's 0...1 depth range.
private func mapPerspective(fovY: Float, aspect: Float, near: Float, far: Float) -> simd_float4x4 {
    let y = 1 / tan(fovY * 0.5)
    let x = y / aspect
    let z = far / (near - far)
    return simd_float4x4(columns: (
        SIMD4(x, 0, 0, 0),
        SIMD4(0, y, 0, 0),
        SIMD4(0, 0, z, -1),
        SIMD4(0, 0, z * near, 0)))
}
