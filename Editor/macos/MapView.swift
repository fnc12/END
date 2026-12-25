// Map view: draws the open map from the core's map_* tables with Metal. The core already built
// the terrain mesh (atlas coordinates and blend weights per corner), the water polygons and the
// models in their bind pose, so the renderer uploads and instances them.
import AppKit
import MetalKit
import SwiftUI
import simd

struct MapListItem: Identifiable, Hashable {
    let id: Int64
    let path: String
    let name: String
    let source: String
}

struct MapObjectItem: Identifiable, Hashable {
    let id: Int64
    let templateName: String
    let kind: String        // "model", "marker", "waypoint", "road", "bridge"
    let position: SIMD3<Float>
    let height: Float       // above the ground
    let angle: Float
    let flags: Int
    let modelId: Int64
    let owner: String
    let color: UInt32       // 0xRRGGBB; a start waypoint's is its start position's color
    /// A start waypoint ("Player_<n>_Start"): n, the start position it marks; else 0.
    var start = 0
    /// Its template's Scale and ColorTint on this map (the map's map.ini first).
    var scale: Float = 1
    var tint = SIMD3<Float>(repeating: 1)
    /// The side it is for (objectForSide, "" every side), and whether the view's side filter (view.side) hides it:
    /// a hidden object is neither drawn nor picked.
    var side = ""
    var hidden = false

    func at(_ position: SIMD3<Float>) -> MapObjectItem {
        MapObjectItem(id: id, templateName: templateName, kind: kind, position: position, height: height, angle: angle,
                      flags: flags, modelId: modelId, owner: owner, color: color, start: start, scale: scale, tint: tint,
                      side: side, hidden: hidden)
    }
}

/// A start waypoint's label ("Start 2") as the map view last drew it, in view points (origin top
/// left): `anchor` is the waypoint's top, the label's pointer touches it.
struct StartLabel: Equatable {
    let start: Int
    let object: Int64
    let color: UInt32
    let anchor: CGPoint
    let frame: CGRect
}

/// A line the map draws between two objects (map_links): a waypoint link, a road or bridge segment.
struct MapLink: Hashable {
    let kind: String
    let from: Int64
    let to: Int64
}

/// The open map's editing state (map row columns).
struct MapEditState: Equatable {
    var objectRevision: Int64 = -1
    var undoCount = 0
    var redoCount = 0
    var edited = false
    var lastObject: Int64 = 0
    var message = ""
    var savedPath = ""
    var polygonRevision: Int64 = -1  // grows when the polygon triggers (and the water areas) change
    var terrainRevision: Int64 = -1  // grows when the ground changes (a height tool, its undo)
    var atlasRevision: Int64 = -1  // grows when the terrain texture is made again (the map's texture classes changed)
    var saveName = ""  // what Save As offers: "<name> (my edit)" for one of END's official maps (read only)
}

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

/// The core's map_editor row: the placement tool, what waits for input, the note. The client
/// shows it and sends commands; it decides nothing itself.
struct MapEditorState: Equatable {
    var tool = "object"
    var templateName = ""
    var roadType = ""
    var team = ""
    var angle: Double = 0
    var picker = false
    var pending: SIMD2<Float>?
    var roadStart: SIMD2<Float>?
    var note = ""
    var noteKind = ""
    var noteSerial: Int64 = 0
    var selectionRevision: Int64 = -1
    var selectionCount = 0
    var clipboardCount = 0
    var revision: Int64 = -1
    var heights = HeightToolSettings()
    var heightTool: Bool { HeightToolSettings.tools.contains(tool) }
    /// The Terrain.ini texture Paint and Fill use (map_editor.texture).
    var texture = ""
    var textureTool: Bool { Self.textureTools.contains(tool) }
    /// What the Passability brush paints, "passable" or "impassable" (map_editor.passability_mode).
    var passabilityMode = "impassable"
    /// The passability overlay's switch (map_editor.passability_shown) and whether the overlay is drawn: switched
    /// on, or the Passability brush is the tool (map_editor.passability_visible).
    var passabilityShown = false
    var passabilityVisible = false
    /// The side whose objects the view shows, "" every side (map_editor.side_shown, view.side).
    var sideShown = ""

    /// The tools of the Textures row: the texture tools, the Cliff texture tool and the Passability brush.
    static let textureTools = ["paint", "fill", "eyedropper", "blend", "cliff_texture", "passability"]
}

/// The mouse gesture in progress (map_editor's gesture, drag_dx, drag_dy): kept apart from
/// MapEditorState so a drag does not re-render the bars and the inspector.
struct MapGesture: Equatable {
    var kind = ""
    var drag = SIMD2<Float>(0, 0)
}

/// A height tool's brush under the cursor (world units): full inside `radius`, fading to `radius` + `feather`.
struct BrushFeedback: Equatable {
    var center: SIMD2<Float>
    var radius: Float
    var feather: Float
    var square: Bool
}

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

/// What the renderer draws over the map besides the store's objects.
struct MapOverlay: Equatable {
    var selection: [Int64] = []
    var gesture = MapGesture()
    var roadStart: SIMD2<Float>?
    var pending: SIMD2<Float>?
    var polygons = PolygonTriggerEditorState()
    var brush: BrushFeedback?
    var ramp: [SIMD2<Float>]?  // the ramp being dragged: from, to
    var rampWidth: Float = 0
    var cells: CellOutline?  // a texture tool's cells under the cursor
    var passability = false  // the passability overlay: the chunks' impassable cells in red
}

struct RoadTypeItem: Hashable, Identifiable {
    let name: String
    let bridge: Bool
    var id: String { name }
}

/// A player of the map's SidesList; placed objects are owned by its default team.
struct MapPlayer: Hashable, Identifiable {
    let name: String
    let displayName: String
    let team: String
    let color: UInt32
    let neutral: Bool
    /// A start position of a multiplayer map (1..: whoever starts there in the game owns the
    /// object), 0 a player of the map's SidesList.
    var start = 0
    var id: String { team }
    var label: String {
        if neutral { return "Neutral" }
        if start > 0 { return "Start \(start)" }
        return displayName.isEmpty || displayName == name ? name : "\(displayName) (\(name))"
    }
}

struct MapObjectProperty: Hashable {
    let key: String
    let type: String
    let value: String
}

struct MapModelPart {
    let texture: String
    let blend: Int
    let houseColor: Int
    let vertices: Data  // 36-byte records, bind pose
    let indices: Data
}

struct MapModelData {
    let id: Int64
    let name: String
    let ready: Bool
    let message: String
    let boundsMin: SIMD3<Float>
    let boundsMax: SIMD3<Float>
    let parts: [MapModelPart]
}

/// A terrain chunk of the store (map_terrain): its 56-byte vertices (position first), its uint32 triangles and the
/// triangles of its cells whose stored passability bit is set (impassable_indices, into the same vertices).
struct TerrainChunk {
    var vertices: Data
    var indices: Data
    var impassable: Data
}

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

private let mapShaderSource = """
#include <metal_stdlib>
using namespace metal;

struct Uniforms {
    float4x4 viewProjection;
    float4 terrainToLight;
    float4 terrainAmbient;
    float4 terrainDiffuse;
    float4 objectToLight;
    float4 objectAmbient;
    float4 objectDiffuse;
    float4 playable;  // x0 y0 x1 y1
    float4 water;     // rgb tint, a opacity
    float4 params;    // x: world units per water texture repeat
};

struct PartUniforms {
    uint4 flags;      // x: textured, y: alpha test, z: lit, w: player color (1 texture alpha, 2 tint)
    float4 baseColor;
};

struct Instance {
    float4x4 transform;
    float4 color;
    float4 tint;  // the template's ColorTint: multiplies the lit color
};

struct TerrainIn {
    float3 position [[attribute(0)]];
    float3 normal [[attribute(1)]];
    float2 uv [[attribute(2)]];
    float2 blendUv [[attribute(3)]];
    float2 extraUv [[attribute(4)]];
    float2 alpha [[attribute(5)]];
};

struct TerrainOut {
    float4 position [[position]];
    float3 world;
    float3 normal;
    float2 uv;
    float2 blendUv;
    float2 extraUv;
    float2 alpha;
};

vertex TerrainOut terrainVertex(TerrainIn in [[stage_in]], constant Uniforms &u [[buffer(1)]]) {
    TerrainOut out;
    out.position = u.viewProjection * float4(in.position, 1.0);
    out.world = in.position;
    out.normal = in.normal;
    out.uv = in.uv;
    out.blendUv = in.blendUv;
    out.extraUv = in.extraUv;
    out.alpha = in.alpha;
    return out;
}

fragment float4 terrainFragment(TerrainOut in [[stage_in]], constant Uniforms &u [[buffer(1)]],
                                texture2d<float> atlas [[texture(0)]], sampler s [[sampler(0)]]) {
    float3 color = atlas.sample(s, in.uv).rgb;
    color = mix(color, atlas.sample(s, in.blendUv).rgb, in.alpha.x);
    color = mix(color, atlas.sample(s, in.extraUv).rgb, in.alpha.y);
    float light = max(dot(normalize(in.normal), u.terrainToLight.xyz), 0.0);
    color *= u.terrainAmbient.rgb + u.terrainDiffuse.rgb * light;
    // Outside the playable area, as WorldBuilder shades the border.
    if (in.world.x < u.playable.x || in.world.y < u.playable.y || in.world.x > u.playable.z || in.world.y > u.playable.w) {
        color *= 0.55;
    }
    return float4(color, 1.0);
}

struct ModelIn {
    float3 position [[attribute(0)]];
    float3 normal [[attribute(1)]];
    float2 uv [[attribute(2)]];
};

struct ModelOut {
    float4 position [[position]];
    float3 normal;
    float2 uv;
    float4 color;
    float4 tint;
};

vertex ModelOut modelVertex(ModelIn in [[stage_in]], constant Uniforms &u [[buffer(1)]],
                            device const Instance *instances [[buffer(2)]], uint instance [[instance_id]]) {
    Instance item = instances[instance];
    ModelOut out;
    out.position = u.viewProjection * (item.transform * float4(in.position, 1.0));
    out.normal = (item.transform * float4(in.normal, 0.0)).xyz;
    out.uv = in.uv;
    out.color = item.color;
    out.tint = item.tint;
    return out;
}

fragment float4 modelFragment(ModelOut in [[stage_in]], constant Uniforms &u [[buffer(1)]],
                              constant PartUniforms &part [[buffer(3)]],
                              texture2d<float> colorTexture [[texture(0)]], sampler s [[sampler(0)]]) {
    float4 color = part.baseColor;
    if (part.flags.x != 0) {
        color = colorTexture.sample(s, in.uv);
    }
    if (part.flags.w == 1) {
        color = float4(mix(in.color.rgb, color.rgb, color.a), 1.0);
    } else if (part.flags.w == 2) {
        color.rgb *= in.color.rgb;
    }
    if (part.flags.y != 0 && color.a < 0.375) discard_fragment();
    if (part.flags.z != 0) {
        float light = abs(dot(normalize(in.normal), u.objectToLight.xyz));
        color.rgb *= u.objectAmbient.rgb + u.objectDiffuse.rgb * light;
    }
    color.rgb *= in.tint.rgb;
    return color;
}

struct WaterOut {
    float4 position [[position]];
    float2 uv;
};

vertex WaterOut waterVertex(uint id [[vertex_id]], device const packed_float3 *points [[buffer(0)]],
                            constant Uniforms &u [[buffer(1)]]) {
    float3 p = float3(points[id]);
    WaterOut out;
    out.position = u.viewProjection * float4(p, 1.0);
    out.uv = p.xy / u.params.x;
    return out;
}

fragment float4 waterFragment(WaterOut in [[stage_in]], constant Uniforms &u [[buffer(1)]],
                              constant PartUniforms &part [[buffer(3)]],
                              texture2d<float> waterTexture [[texture(0)]], sampler s [[sampler(0)]]) {
    float3 color = part.flags.x != 0 ? waterTexture.sample(s, in.uv).rgb : float3(0.25, 0.4, 0.6);
    color *= u.water.rgb * (u.terrainAmbient.rgb + u.terrainDiffuse.rgb);
    return float4(color, u.water.a);
}

vertex float4 lineVertex(uint id [[vertex_id]], device const packed_float3 *points [[buffer(0)]],
                         constant Uniforms &u [[buffer(1)]]) {
    return u.viewProjection * float4(float3(points[id]), 1.0);
}

fragment float4 lineFragment(constant PartUniforms &part [[buffer(3)]]) {
    return part.baseColor;
}

// The passability overlay: a chunk's impassable triangles index its 56-byte terrain vertices (position first),
// drawn on the terrain with its depth (less or equal), pulled a hair towards the camera.
vertex float4 passabilityVertex(uint id [[vertex_id]], device const float *vertices [[buffer(0)]],
                                constant Uniforms &u [[buffer(1)]]) {
    device const float *point = vertices + id * 14;
    float4 position = u.viewProjection * float4(point[0], point[1], point[2], 1.0);
    position.z -= 0.00002 * position.w;
    return position;
}

// A label drawn in view space: corners x0 y0 x1 y1 in clip space, premultiplied texture.
struct LabelOut {
    float4 position [[position]];
    float2 uv;
};

vertex LabelOut labelVertex(uint id [[vertex_id]], constant float4 &rect [[buffer(0)]]) {
    float2 uv = float2(id & 1, id >> 1);
    LabelOut out;
    out.position = float4(mix(rect.x, rect.z, uv.x), mix(rect.y, rect.w, uv.y), 0, 1);
    out.uv = uv;
    return out;
}

fragment float4 labelFragment(LabelOut in [[stage_in]], texture2d<float> label [[texture(0)]],
                              sampler s [[sampler(0)]]) {
    return label.sample(s, in.uv);
}
"""

private struct MapUniforms {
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

private struct PartUniforms {
    var flags: SIMD4<UInt32>
    var baseColor: SIMD4<Float>
}

private struct Instance {
    var transform: simd_float4x4
    var color: SIMD4<Float>
    var tint = SIMD4<Float>(repeating: 1)
}

final class MapRenderer: NSObject, MTKViewDelegate {
    let device: MTLDevice
    let state: MapViewState
    private let queue: MTLCommandQueue
    private var terrainPipeline: MTLRenderPipelineState!
    private var waterPipeline: MTLRenderPipelineState!
    private var linePipeline: MTLRenderPipelineState!
    private var fillPipeline: MTLRenderPipelineState!
    private var passabilityPipeline: MTLRenderPipelineState!
    private var labelPipeline: MTLRenderPipelineState!
    private var labelSampler: MTLSamplerState!
    private var modelPipelines: [Int: MTLRenderPipelineState] = [:]  // by blend mode
    private var depthState: MTLDepthStencilState!
    private var readOnlyDepthState: MTLDepthStencilState!
    private var overlayDepthState: MTLDepthStencilState!
    private var passabilityDepthState: MTLDepthStencilState!
    private var sampler: MTLSamplerState!
    private var terrainSampler: MTLSamplerState!

    private struct GPUMesh {
        let vertices: MTLBuffer
        let indices: MTLBuffer
        let indexCount: Int
    }
    /// A terrain chunk: its mesh and the triangles of its impassable cells (nil: none), drawn with its vertices.
    private struct GPUChunk {
        let mesh: GPUMesh
        let impassable: MTLBuffer?
        let impassableCount: Int
    }
    private struct GPUPart {
        let mesh: GPUMesh
        let texture: MTLTexture?
        let blend: Int
        let houseColor: Int
    }
    private struct GPUModel {
        let parts: [GPUPart]
        let boundsMin: SIMD3<Float>
        let boundsMax: SIMD3<Float>
    }
    private var sceneKey = ""
    private(set) var scene = MapScene()
    private var atlas: MTLTexture?
    private var waterTexture: MTLTexture?
    private var terrain: [GPUChunk?] = []  // one per chunk of the scene (nil: a chunk without cells)
    private var water: [GPUMesh] = []
    private var models: [Int64: GPUModel] = [:]
    private var failedModels: Set<Int64> = []
    private var modelTextures: [String: MTLTexture] = [:]
    private var batches: [(model: Int64, instances: MTLBuffer, count: Int)] = []
    private var markerInstances: MTLBuffer?
    private var markerCount = 0
    private var marker: GPUMesh?
    private var batchesDirty = true {
        didSet { if batchesDirty { contentGeneration += 1 } }
    }
    private var batchOptions = (models: true, markers: true)
    /// Selection, gesture and points waiting for input, from the store (the editor model);
    /// asked for every frame. Without a source (snapshots), `overlay` is used as it is.
    var overlaySource: (@MainActor () -> MapOverlay)?
    var overlay = MapOverlay() {
        didSet {
            if overlay.selection != oldValue.selection || overlay.gesture != oldValue.gesture { batchesDirty = true }
            selectionSet = Set(overlay.selection)
        }
    }
    private var selectionSet: Set<Int64> = []
    private struct LabelKey: Hashable {
        let start: Int
        let color: UInt32
        let scale: CGFloat
    }
    /// A start label's picture (premultiplied RGBA, `scale` pixels per point) and its size in points.
    private var labelTextures: [LabelKey: (texture: MTLTexture, size: CGSize)] = [:]
    /// The start labels of the last frame drawn in the view (not of snapshots), what the UI check reads.
    private(set) var startLabels: [StartLabel] = []
    private struct NameKey: Hashable {
        let text: String
        let color: UInt32
        let scale: CGFloat
    }
    /// A polygon trigger's name label, like labelTextures.
    private var nameTextures: [NameKey: (texture: MTLTexture, size: CGSize)] = [:]
    /// The polygon trigger name labels of the last frame drawn in the view: (id, frame), what the UI
    /// check reads.
    private(set) var polygonLabels: [(id: Int64, frame: CGRect)] = []
    /// Grows whenever what is drawn changes other than the camera (scene, models, batches).
    private var contentGeneration = 0
    /// What the last presented frame showed; a frame that would look the same is not drawn.
    private var presented: FrameKey?

    private struct FrameKey: Equatable {
        var generation: Int
        var overlay: MapOverlay
        var showModels: Bool, showMarkers: Bool, showWater: Bool
        var target: SIMD3<Float>
        var yaw: Float, pitch: Float, distance: Float
        var size: CGSize
    }

    init?(state: MapViewState) {
        guard let device = MTLCreateSystemDefaultDevice(), let queue = device.makeCommandQueue() else { return nil }
        self.device = device
        self.queue = queue
        self.state = state
        super.init()
        do {
            try makePipelines()
        } catch {
            NSLog("END Editor: map shaders failed: \(error)")
            return nil
        }
        marker = makeMarkerMesh()
    }

    private func makePipelines() throws {
        let library = try device.makeLibrary(source: mapShaderSource, options: nil)
        func descriptor(_ vertex: String, _ fragment: String, layout: MTLVertexDescriptor?) -> MTLRenderPipelineDescriptor {
            let descriptor = MTLRenderPipelineDescriptor()
            descriptor.vertexFunction = library.makeFunction(name: vertex)
            descriptor.fragmentFunction = library.makeFunction(name: fragment)
            descriptor.colorAttachments[0].pixelFormat = .bgra8Unorm
            descriptor.depthAttachmentPixelFormat = .depth32Float
            descriptor.vertexDescriptor = layout
            return descriptor
        }
        func layout(_ formats: [(MTLVertexFormat, Int)], stride: Int) -> MTLVertexDescriptor {
            let layout = MTLVertexDescriptor()
            for (index, (format, offset)) in formats.enumerated() {
                layout.attributes[index].format = format
                layout.attributes[index].offset = offset
                layout.attributes[index].bufferIndex = 0
            }
            layout.layouts[0].stride = stride
            return layout
        }
        func alphaBlend(_ descriptor: MTLRenderPipelineDescriptor) -> MTLRenderPipelineDescriptor {
            let attachment = descriptor.colorAttachments[0]!
            attachment.isBlendingEnabled = true
            attachment.sourceRGBBlendFactor = .sourceAlpha
            attachment.destinationRGBBlendFactor = .oneMinusSourceAlpha
            attachment.sourceAlphaBlendFactor = .zero
            attachment.destinationAlphaBlendFactor = .one
            return descriptor
        }
        terrainPipeline = try device.makeRenderPipelineState(descriptor: descriptor(
            "terrainVertex", "terrainFragment",
            layout: layout([(.float3, 0), (.float3, 12), (.float2, 24), (.float2, 32), (.float2, 40), (.float2, 48)],
                           stride: 56)))
        waterPipeline = try device.makeRenderPipelineState(descriptor: alphaBlend(descriptor("waterVertex", "waterFragment",
                                                                                             layout: nil)))
        linePipeline = try device.makeRenderPipelineState(descriptor: descriptor("lineVertex", "lineFragment", layout: nil))
        let fill = descriptor("lineVertex", "lineFragment", layout: nil)
        let fillAttachment = fill.colorAttachments[0]!
        fillAttachment.isBlendingEnabled = true
        fillAttachment.sourceRGBBlendFactor = .sourceAlpha
        fillAttachment.destinationRGBBlendFactor = .oneMinusSourceAlpha
        fillAttachment.sourceAlphaBlendFactor = .zero
        fillAttachment.destinationAlphaBlendFactor = .one
        fillPipeline = try device.makeRenderPipelineState(descriptor: fill)
        passabilityPipeline = try device.makeRenderPipelineState(descriptor: alphaBlend(descriptor(
            "passabilityVertex", "lineFragment", layout: nil)))
        let label = descriptor("labelVertex", "labelFragment", layout: nil)
        let labelAttachment = label.colorAttachments[0]!
        labelAttachment.isBlendingEnabled = true
        labelAttachment.sourceRGBBlendFactor = .one
        labelAttachment.destinationRGBBlendFactor = .oneMinusSourceAlpha
        labelAttachment.sourceAlphaBlendFactor = .zero
        labelAttachment.destinationAlphaBlendFactor = .one
        labelPipeline = try device.makeRenderPipelineState(descriptor: label)
        let modelLayout = layout([(.float3, 0), (.float3, 12), (.float2, 24)], stride: 36)
        for blend in 0...4 {
            let model = descriptor("modelVertex", "modelFragment", layout: modelLayout)
            let attachment = model.colorAttachments[0]!
            attachment.isBlendingEnabled = blend >= 2
            switch blend {
            case 2:
                attachment.sourceRGBBlendFactor = .sourceAlpha
                attachment.destinationRGBBlendFactor = .oneMinusSourceAlpha
            case 3:
                attachment.sourceRGBBlendFactor = .one
                attachment.destinationRGBBlendFactor = .one
            case 4:
                attachment.sourceRGBBlendFactor = .zero
                attachment.destinationRGBBlendFactor = .sourceColor
            default:
                break
            }
            attachment.sourceAlphaBlendFactor = .zero
            attachment.destinationAlphaBlendFactor = .one
            modelPipelines[blend] = try device.makeRenderPipelineState(descriptor: model)
        }
        let depth = MTLDepthStencilDescriptor()
        depth.depthCompareFunction = .less
        depth.isDepthWriteEnabled = true
        depthState = device.makeDepthStencilState(descriptor: depth)
        depth.isDepthWriteEnabled = false
        readOnlyDepthState = device.makeDepthStencilState(descriptor: depth)
        depth.depthCompareFunction = .lessEqual
        passabilityDepthState = device.makeDepthStencilState(descriptor: depth)
        depth.depthCompareFunction = .always
        overlayDepthState = device.makeDepthStencilState(descriptor: depth)

        let samplerDescriptor = MTLSamplerDescriptor()
        samplerDescriptor.minFilter = .linear
        samplerDescriptor.magFilter = .linear
        samplerDescriptor.mipFilter = .linear
        samplerDescriptor.sAddressMode = .repeat
        samplerDescriptor.tAddressMode = .repeat
        sampler = device.makeSamplerState(descriptor: samplerDescriptor)
        // The atlas has 4 px borders between texture classes: small mips only, so they do not bleed.
        samplerDescriptor.sAddressMode = .clampToEdge
        samplerDescriptor.tAddressMode = .clampToEdge
        samplerDescriptor.lodMaxClamp = 2
        terrainSampler = device.makeSamplerState(descriptor: samplerDescriptor)
        // Labels are drawn texel for pixel.
        let labelSamplerDescriptor = MTLSamplerDescriptor()
        labelSamplerDescriptor.minFilter = .nearest
        labelSamplerDescriptor.magFilter = .nearest
        labelSampler = device.makeSamplerState(descriptor: labelSamplerDescriptor)
    }

    // MARK: Uploads

    private func buffer(_ data: Data) -> MTLBuffer? {
        guard !data.isEmpty else { return nil }
        return data.withUnsafeBytes { device.makeBuffer(bytes: $0.baseAddress!, length: $0.count, options: .storageModeShared) }
    }

    private func mesh(_ vertices: Data, _ indices: Data) -> GPUMesh? {
        guard let vertexBuffer = buffer(vertices), let indexBuffer = buffer(indices) else { return nil }
        return GPUMesh(vertices: vertexBuffer, indices: indexBuffer, indexCount: indices.count / 4)
    }

    private func chunk(_ chunk: TerrainChunk) -> GPUChunk? {
        guard let gpu = mesh(chunk.vertices, chunk.indices) else { return nil }
        return GPUChunk(mesh: gpu, impassable: buffer(chunk.impassable), impassableCount: chunk.impassable.count / 4)
    }

    private func texture(_ image: PreviewTexture) -> MTLTexture? {
        guard image.width > 0, image.height > 0, image.rgba.count >= image.width * image.height * 4 else { return nil }
        let descriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .rgba8Unorm, width: image.width,
                                                                  height: image.height, mipmapped: true)
        descriptor.usage = .shaderRead
        guard let texture = device.makeTexture(descriptor: descriptor) else { return nil }
        image.rgba.withUnsafeBytes {
            texture.replace(region: MTLRegionMake2D(0, 0, image.width, image.height), mipmapLevel: 0,
                            withBytes: $0.baseAddress!, bytesPerRow: image.width * 4)
        }
        return texture
    }

    private func generateMipmaps(_ textures: [MTLTexture]) {
        guard !textures.isEmpty, let commands = queue.makeCommandBuffer(),
              let blit = commands.makeBlitCommandEncoder() else { return }
        for texture in textures { blit.generateMipmaps(for: texture) }
        blit.endEncoding()
        commands.commit()
        commands.waitUntilCompleted()
    }

    /// Takes a newly opened map (models are dropped until `add(models:)` brings them again).
    func show(_ newScene: MapScene) {
        guard newScene.key != sceneKey else {
            if newScene.objectsRevision != scene.objectsRevision {
                batchesDirty = true
            }
            if newScene.polygonRevision != scene.polygonRevision {
                // A water area's points moved: its water follows (a few small meshes).
                water = newScene.water.compactMap { mesh($0.vertices, $0.indices) }
                batchesDirty = true
            }
            if newScene.terrainRevision != scene.terrainRevision && terrain.count == newScene.terrain.count {
                // The ground changed: only the chunks built again are uploaded again.
                for index in newScene.terrain.indices
                where index >= scene.terrainRevisions.count || newScene.terrainRevisions[index] != scene.terrainRevisions[index] {
                    terrain[index] = chunk(newScene.terrain[index])
                }
                batchesDirty = true  // drawn again (the objects on that ground moved too)
            }
            if newScene.atlasRevision != scene.atlasRevision {
                // A texture class came or went: the terrain texture is new (its chunks came with it above).
                uploadAtlas(newScene.atlas)
            }
            scene = newScene
            return
        }
        sceneKey = newScene.key
        scene = newScene
        atlas = newScene.atlas.flatMap(texture)
        waterTexture = newScene.waterTexture.flatMap(texture)
        generateMipmaps([atlas, waterTexture].compactMap { $0 })
        terrain = newScene.terrain.map(chunk)
        water = newScene.water.compactMap { mesh($0.vertices, $0.indices) }
        atlasUploads = 0
        models = [:]
        failedModels = []
        modelTextures = [:]
        batchesDirty = true
        state.frame(newScene)
    }

    /// Adds models (and the textures they use) that finished loading in the core.
    func add(models newModels: [MapModelData], textures: [String: PreviewTexture]) {
        var fresh: [MTLTexture] = []
        for (name, image) in textures where modelTextures[name] == nil {
            if let uploaded = texture(image) {
                modelTextures[name] = uploaded
                fresh.append(uploaded)
            }
        }
        generateMipmaps(fresh)
        for model in newModels where models[model.id] == nil && !failedModels.contains(model.id) {
            let parts = model.parts.compactMap { part -> GPUPart? in
                guard let gpu = mesh(part.vertices, part.indices) else { return nil }
                return GPUPart(mesh: gpu, texture: modelTextures[part.texture], blend: part.blend,
                               houseColor: part.houseColor)
            }
            if model.ready && !parts.isEmpty {
                models[model.id] = GPUModel(parts: parts, boundsMin: model.boundsMin, boundsMax: model.boundsMax)
            } else {
                failedModels.insert(model.id)
            }
            batchesDirty = true
        }
    }

    /// The terrain texture made again by the core, uploaded in place of the old one.
    private func uploadAtlas(_ image: PreviewTexture?) {
        atlas = image.flatMap(texture)
        generateMipmaps([atlas].compactMap { $0 })
        atlasUploads += 1
        batchesDirty = true
    }

    /// How many times the terrain texture was uploaded again since the map was opened (the UI checks read it).
    private(set) var atlasUploads = 0

    var loadedModelCount: Int { models.count + failedModels.count }
    /// The map whose terrain the view draws (present(_:) uploads it first).
    var shownSceneKey: String { sceneKey }

    // MARK: Uploads off the main thread (the window's map view)

    /// A big map's terrain, atlas and model textures took 100 ms and more on the main thread: the
    /// window's view has them made on this queue instead (an MTLDevice makes buffers and textures
    /// on any thread) and takes them on the main thread when they are ready. One serial queue: a
    /// map's models come after its terrain. Snapshots keep using show(_:) and add(models:).
    private let uploadQueue = DispatchQueue(label: "studio.fnc.end-editor.map-uploads", qos: .userInitiated)
    private var uploadKey = ""  // the map asked for last
    private var pendingScene: MapScene?  // its newest store data while it uploads
    private var uploadingModels: Set<Int64> = []
    private var uploadingTextures: Set<String> = []
    private var uploadedTextures: [String: MTLTexture] = [:]  // the upload queue's own

    private struct UploadedScene {
        let atlas: MTLTexture?, waterTexture: MTLTexture?, terrain: [GPUChunk?], water: [GPUMesh]
    }

    /// show(_:) without stopping the main thread: a new map is drawn once its terrain is uploaded.
    func present(_ newScene: MapScene) {
        if newScene.key == sceneKey && uploadKey == sceneKey {
            show(newScene)  // the same map: new objects, no upload
            return
        }
        if newScene.key == uploadKey {
            pendingScene = newScene
            return
        }
        uploadKey = newScene.key
        pendingScene = newScene
        uploadingModels = []
        uploadingTextures = []
        let key = newScene.key
        uploadQueue.async { [self] in
            uploadedTextures = [:]
            let atlas = newScene.atlas.flatMap(texture)
            let waterTexture = newScene.waterTexture.flatMap(texture)
            generateMipmaps([atlas, waterTexture].compactMap { $0 })
            let uploaded = UploadedScene(atlas: atlas, waterTexture: waterTexture,
                                         terrain: newScene.terrain.map(chunk),
                                         water: newScene.water.compactMap { mesh($0.vertices, $0.indices) })
            DispatchQueue.main.async { [self] in
                guard uploadKey == key, let scene = pendingScene else { return }
                pendingScene = nil
                sceneKey = key
                self.scene = scene
                self.atlas = uploaded.atlas
                self.waterTexture = uploaded.waterTexture
                terrain = uploaded.terrain
                water = uploaded.water
                atlasUploads = 0
                if scene.atlasRevision != newScene.atlasRevision { uploadAtlas(scene.atlas) }  // made again meanwhile
                models = [:]
                failedModels = []
                modelTextures = [:]
                batchesDirty = true
                state.frame(scene)
            }
        }
    }

    /// add(models:) without stopping the main thread.
    func present(models newModels: [MapModelData], textures: [String: PreviewTexture]) {
        let fresh = newModels.filter { !uploadingModels.contains($0.id) }
        guard !fresh.isEmpty else { return }
        uploadingModels.formUnion(fresh.map(\.id))
        let freshTextures = textures.filter { !uploadingTextures.contains($0.key) }
        uploadingTextures.formUnion(freshTextures.keys)
        let key = uploadKey
        uploadQueue.async { [self] in
            var made: [String: MTLTexture] = [:]
            for (name, image) in freshTextures {
                if let uploaded = texture(image) { made[name] = uploaded }
            }
            generateMipmaps(Array(made.values))
            uploadedTextures.merge(made) { old, _ in old }
            let gpuModels = fresh.map { model -> (Int64, GPUModel?) in
                let parts = model.parts.compactMap { part -> GPUPart? in
                    guard let gpu = mesh(part.vertices, part.indices) else { return nil }
                    return GPUPart(mesh: gpu, texture: uploadedTextures[part.texture], blend: part.blend,
                                   houseColor: part.houseColor)
                }
                let ready = model.ready && !parts.isEmpty
                return (model.id, ready ? GPUModel(parts: parts, boundsMin: model.boundsMin, boundsMax: model.boundsMax) : nil)
            }
            DispatchQueue.main.async { [self] in
                guard uploadKey == key, sceneKey == key else { return }
                modelTextures.merge(made) { old, _ in old }
                for (id, model) in gpuModels {
                    if let model { models[id] = model } else { failedModels.insert(id) }
                }
                batchesDirty = true
            }
        }
    }

    // MARK: Instances

    /// The object as drawn: a selected object being dragged shows where it goes, at its height
    /// above the ground there.
    private func displayed(_ object: MapObjectItem) -> MapObjectItem {
        guard overlay.gesture.kind == "move", selectionSet.contains(object.id) else { return object }
        let xy = SIMD2(object.position.x, object.position.y) + overlay.gesture.drag
        return object.at(SIMD3(xy.x, xy.y, scene.groundHeight(x: xy.x, y: xy.y) + object.height))
    }

    func object(_ id: Int64) -> MapObjectItem? {
        scene.objects.first { $0.id == id }.map(displayed)
    }

    private static func transform(of object: MapObjectItem) -> simd_float4x4 {
        let c = cos(object.angle), s = sin(object.angle)
        return simd_float4x4(columns: (SIMD4(c, s, 0, 0), SIMD4(-s, c, 0, 0), SIMD4(0, 0, 1, 0),
                                       SIMD4(object.position.x, object.position.y, object.position.z, 1)))
    }

    /// How its model is drawn: turned, at its place, scaled by its template's Scale (about its origin,
    /// like the game).
    private static func modelTransform(of object: MapObjectItem) -> simd_float4x4 {
        transform(of: object) * simd_float4x4(diagonal: SIMD4(object.scale, object.scale, object.scale, 1))
    }

    private static func playerColor(_ object: MapObjectItem) -> SIMD4<Float> {
        SIMD4(Float((object.color >> 16) & 0xFF) / 255, Float((object.color >> 8) & 0xFF) / 255,
              Float(object.color & 0xFF) / 255, 1)
    }

    /// Markers: objects without a (loaded) model, colored by kind.
    private func markerColor(_ object: MapObjectItem) -> SIMD4<Float> {
        switch object.kind {
        case "waypoint": return object.start > 0 ? Self.playerColor(object) : SIMD4(1, 0.85, 0.2, 1)
        case "road": return SIMD4(0.55, 0.55, 0.55, 1)
        case "bridge": return SIMD4(0.65, 0.45, 0.3, 1)
        case "model": return failedModels.contains(object.modelId) ? SIMD4(0.95, 0.3, 0.3, 1) : SIMD4(0.85, 0.85, 0.85, 1)
        default: return SIMD4(0.3, 0.8, 0.95, 1)
        }
    }

    func drawsModel(_ object: MapObjectItem) -> Bool {
        object.kind == "model" && models[object.modelId] != nil
    }

    private func rebuildBatches() {
        let options = (models: state.showModels, markers: state.showMarkers)
        guard batchesDirty || options != batchOptions else { return }
        batchesDirty = false
        batchOptions = options
        var byModel: [Int64: [Instance]] = [:]
        var markers: [Instance] = []
        for stored in scene.objects where !stored.hidden {
            let object = displayed(stored)
            if drawsModel(object) {
                if options.models {
                    byModel[object.modelId, default: []].append(Instance(transform: Self.modelTransform(of: object),
                                                                         color: Self.playerColor(object),
                                                                         tint: SIMD4(object.tint, 1)))
                }
            } else if options.markers || (object.kind == "model" && options.models) {
                markers.append(Instance(transform: Self.transform(of: object), color: markerColor(object)))
            }
        }
        batches = byModel.keys.sorted().compactMap { id in
            let instances = byModel[id]!
            guard let buffer = instances.withUnsafeBytes({
                device.makeBuffer(bytes: $0.baseAddress!, length: $0.count, options: .storageModeShared)
            }) else { return nil }
            return (id, buffer, instances.count)
        }
        markerCount = markers.count
        markerInstances = markers.isEmpty ? nil : markers.withUnsafeBytes {
            device.makeBuffer(bytes: $0.baseAddress!, length: $0.count, options: .storageModeShared)
        }
    }

    /// A small upright diamond (ModelVertex layout), 12 units tall.
    private func makeMarkerMesh() -> GPUMesh? {
        let points: [SIMD3<Float>] = [SIMD3(0, 0, 12), SIMD3(4, 0, 6), SIMD3(0, 4, 6), SIMD3(-4, 0, 6), SIMD3(0, -4, 6),
                                      SIMD3(0, 0, 0)]
        let faces: [(Int, Int, Int)] = [(0, 1, 2), (0, 2, 3), (0, 3, 4), (0, 4, 1), (5, 2, 1), (5, 3, 2), (5, 4, 3), (5, 1, 4)]
        var vertices = Data()
        var indices = Data()
        for (a, b, c) in faces {
            let normal = simd_normalize(simd_cross(points[b] - points[a], points[c] - points[a]))
            for index in [a, b, c] {
                var record: [Float] = [points[index].x, points[index].y, points[index].z, normal.x, normal.y, normal.z, 0, 0]
                var bone: UInt32 = 0
                vertices.append(Data(bytes: &record, count: 32))
                vertices.append(Data(bytes: &bone, count: 4))
                var position = UInt32(indices.count / 4)
                indices.append(Data(bytes: &position, count: 4))
            }
        }
        return mesh(vertices, indices)
    }

    /// Bounds of an object in its own space (rotated with it): the model's, or the marker's.
    private func localBounds(_ object: MapObjectItem) -> (SIMD3<Float>, SIMD3<Float>) {
        if drawsModel(object), let model = models[object.modelId] {
            // Thin models (signs, fences) stay clickable.
            let low = model.boundsMin * object.scale, high = model.boundsMax * object.scale
            let pad = simd_max(SIMD3<Float>(repeating: 2) - (high - low) / 2, .zero)
            return (low - pad, high + pad)
        }
        return (SIMD3(-5, -5, 0), SIMD3(5, 5, 13))
    }

    private func isShown(_ object: MapObjectItem) -> Bool {
        if object.hidden { return false }
        return drawsModel(object) ? state.showModels : (state.showMarkers || (object.kind == "model" && state.showModels))
    }

    /// Where a ray enters an object's box (in its own space), nil when it misses.
    private func hitDistance(_ object: MapObjectItem, _ ray: (origin: SIMD3<Float>, direction: SIMD3<Float>)) -> Float? {
        let (low, high) = localBounds(object)
        let c = cos(-object.angle), s = sin(-object.angle)
        func local(_ v: SIMD3<Float>) -> SIMD3<Float> { SIMD3(c * v.x - s * v.y, s * v.x + c * v.y, v.z) }
        let origin = local(ray.origin - object.position)
        let direction = local(ray.direction)
        var near: Float = 0, far = Float.greatestFiniteMagnitude
        for axis in 0..<3 {
            if abs(direction[axis]) < 1e-6 {
                if origin[axis] < low[axis] || origin[axis] > high[axis] { return nil }
                continue
            }
            var t0 = (low[axis] - origin[axis]) / direction[axis]
            var t1 = (high[axis] - origin[axis]) / direction[axis]
            if t0 > t1 { swap(&t0, &t1) }
            near = max(near, t0)
            far = min(far, t1)
            if near > far { return nil }
        }
        return near
    }

    /// The objects under a point of the view (origin top left), nearest to the camera first.
    func hits(at point: CGPoint, size: CGSize) -> [Int64] {
        let ray = state.ray(at: point, size: size)
        var found: [(Int64, Float)] = []
        for stored in scene.objects where isShown(stored) {
            if let near = hitDistance(displayed(stored), ray) { found.append((stored.id, near)) }
        }
        return found.sorted { $0.1 < $1.1 }.map(\.0)
    }

    /// The object under a point of the view, nearest to the camera.
    func pick(at point: CGPoint, size: CGSize) -> Int64? { hits(at: point, size: size).first }

    /// Shown objects whose middle is inside a rectangle of the view (origin top left).
    func objects(in rect: CGRect, size: CGSize) -> [Int64] {
        scene.objects.filter { stored in
            guard isShown(stored) else { return false }
            let object = displayed(stored)
            let (low, high) = localBounds(object)
            guard let point = state.viewPoint(of: object.position + SIMD3(0, 0, (low.z + high.z) / 2), size: size)
            else { return false }
            return rect.contains(point)
        }.map(\.id)
    }

    // MARK: Drawing

    func mtkView(_ view: MTKView, drawableSizeWillChange size: CGSize) {}

    func draw(in view: MTKView) {
        // The view's display link calls this every vsync. Drawing an unchanged frame is not only
        // wasted: asking for a drawable blocks the main thread until the GPU frees one, which
        // starves everything else on it (scrolling the map list, SwiftUI updates).
        if let overlaySource {
            let fresh = overlaySource()
            if fresh != overlay { overlay = fresh }
        }
        let key = FrameKey(generation: contentGeneration, overlay: overlay, showModels: state.showModels,
                           showMarkers: state.showMarkers, showWater: state.showWater, target: state.target,
                           yaw: state.yaw, pitch: state.pitch, distance: state.distance, size: view.drawableSize)
        guard key != presented else { return }
        guard let pass = view.currentRenderPassDescriptor, let drawable = view.currentDrawable,
              let commands = queue.makeCommandBuffer(),
              let encoder = commands.makeRenderCommandEncoder(descriptor: pass) else { return }
        let started = CACurrentMediaTime()
        let size = view.drawableSize
        encode(encoder, aspect: Float(size.width / max(size.height, 1)), viewSize: view.bounds.size,
               scale: size.width / max(view.bounds.width, 1), recordLabels: true)
        encoder.endEncoding()
        commands.present(drawable)
        commands.commit()
        presented = key
        PerfRecorder.shared?.mapFrame(encode: CACurrentMediaTime() - started)
    }

    /// Renders the current view into an image without a window (for `--map-snapshot`).
    func renderImage(width: Int, height: Int) -> CGImage? {
        let colorDescriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .bgra8Unorm, width: width,
                                                                       height: height, mipmapped: false)
        colorDescriptor.usage = [.renderTarget, .shaderRead]
        colorDescriptor.storageMode = .shared
        let depthDescriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .depth32Float, width: width,
                                                                       height: height, mipmapped: false)
        depthDescriptor.usage = .renderTarget
        depthDescriptor.storageMode = .private
        guard let color = device.makeTexture(descriptor: colorDescriptor),
              let depth = device.makeTexture(descriptor: depthDescriptor),
              let commands = queue.makeCommandBuffer() else { return nil }
        let pass = MTLRenderPassDescriptor()
        pass.colorAttachments[0].texture = color
        pass.colorAttachments[0].loadAction = .clear
        pass.colorAttachments[0].clearColor = MTLClearColor(red: 0.12, green: 0.13, blue: 0.15, alpha: 1)
        pass.colorAttachments[0].storeAction = .store
        pass.depthAttachment.texture = depth
        pass.depthAttachment.loadAction = .clear
        pass.depthAttachment.clearDepth = 1
        guard let encoder = commands.makeRenderCommandEncoder(descriptor: pass) else { return nil }
        encode(encoder, aspect: Float(width) / Float(height), viewSize: CGSize(width: width, height: height), scale: 1)
        encoder.endEncoding()
        commands.commit()
        commands.waitUntilCompleted()
        var pixels = [UInt8](repeating: 0, count: width * height * 4)
        color.getBytes(&pixels, bytesPerRow: width * 4, from: MTLRegionMake2D(0, 0, width, height), mipmapLevel: 0)
        let info = CGBitmapInfo(rawValue: CGImageAlphaInfo.noneSkipFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue)
        guard let provider = CGDataProvider(data: Data(pixels) as CFData) else { return nil }
        return CGImage(width: width, height: height, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: width * 4,
                       space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: info, provider: provider, decode: nil,
                       shouldInterpolate: false, intent: .defaultIntent)
    }

    private func uniforms(aspect: Float) -> MapUniforms {
        let l = scene.lighting.count >= 18 ? scene.lighting : [Float](repeating: 0.5, count: 18)
        // The map stores where the light shines to; shading needs the way to the light.
        func toLight(_ i: Int) -> SIMD4<Float> {
            let direction = SIMD3(l[i], l[i + 1], l[i + 2])
            let length = simd_length(direction)
            return length > 0 ? SIMD4(-direction / length, 0) : SIMD4(0, 0, 1, 0)
        }
        func color(_ i: Int) -> SIMD4<Float> { SIMD4(l[i], l[i + 1], l[i + 2], 1) }
        return MapUniforms(viewProjection: state.viewProjection(aspect: aspect),
                           terrainToLight: toLight(6), terrainAmbient: color(0), terrainDiffuse: color(3),
                           objectToLight: toLight(15), objectAmbient: color(9), objectDiffuse: color(12),
                           playable: scene.playable, water: scene.waterColor,
                           params: SIMD4(max(scene.waterRepeat, 1) * 10, 0, 0, 0))
    }

    /// `viewSize`: the view in points; `scale`: pixels per point (labels are drawn at that size).
    private func encode(_ encoder: MTLRenderCommandEncoder, aspect: Float, viewSize: CGSize, scale: CGFloat,
                        recordLabels: Bool = false) {
        guard !terrain.isEmpty else { return }
        rebuildBatches()
        var u = uniforms(aspect: aspect)
        encoder.setCullMode(.none)

        // Terrain.
        encoder.setRenderPipelineState(terrainPipeline)
        encoder.setDepthStencilState(depthState)
        encoder.setVertexBytes(&u, length: MemoryLayout<MapUniforms>.stride, index: 1)
        encoder.setFragmentBytes(&u, length: MemoryLayout<MapUniforms>.stride, index: 1)
        encoder.setFragmentTexture(atlas, index: 0)
        encoder.setFragmentSamplerState(terrainSampler, index: 0)
        for case let chunk? in terrain {
            encoder.setVertexBuffer(chunk.mesh.vertices, offset: 0, index: 0)
            encoder.drawIndexedPrimitives(type: .triangle, indexCount: chunk.mesh.indexCount, indexType: .uint32,
                                          indexBuffer: chunk.mesh.indices, indexBufferOffset: 0)
        }
        // The passability overlay: the cells whose stored bit is set (what the game's pathfinder reads), red.
        if overlay.passability {
            encoder.setRenderPipelineState(passabilityPipeline)
            encoder.setDepthStencilState(passabilityDepthState)
            var color = PartUniforms(flags: SIMD4(0, 0, 0, 0), baseColor: SIMD4(1, 0.1, 0.05, 0.45))
            encoder.setFragmentBytes(&color, length: MemoryLayout<PartUniforms>.stride, index: 3)
            for case let chunk? in terrain {
                guard let impassable = chunk.impassable, chunk.impassableCount > 0 else { continue }
                encoder.setVertexBuffer(chunk.mesh.vertices, offset: 0, index: 0)
                encoder.drawIndexedPrimitives(type: .triangle, indexCount: chunk.impassableCount, indexType: .uint32,
                                              indexBuffer: impassable, indexBufferOffset: 0)
            }
        }

        // Models: solid parts, then markers; see-through parts after the water.
        encoder.setFragmentSamplerState(sampler, index: 0)
        func drawParts(_ solid: Bool) {
            for batch in batches {
                guard let model = models[batch.model] else { continue }
                for part in model.parts where (part.blend <= 1) == solid {
                    guard let pipeline = modelPipelines[part.blend] ?? modelPipelines[0] else { continue }
                    encoder.setRenderPipelineState(pipeline)
                    encoder.setDepthStencilState(part.blend > 1 ? readOnlyDepthState : depthState)
                    var flags = PartUniforms(flags: SIMD4(part.texture == nil ? 0 : 1, part.blend == 1 || part.blend == 2 ? 1 : 0,
                                                          part.blend <= 2 ? 1 : 0, UInt32(part.houseColor)),
                                             baseColor: SIMD4(0.62, 0.64, 0.66, 1))
                    encoder.setVertexBuffer(part.mesh.vertices, offset: 0, index: 0)
                    encoder.setVertexBuffer(batch.instances, offset: 0, index: 2)
                    encoder.setFragmentBytes(&flags, length: MemoryLayout<PartUniforms>.stride, index: 3)
                    encoder.setFragmentTexture(part.texture, index: 0)
                    encoder.drawIndexedPrimitives(type: .triangle, indexCount: part.mesh.indexCount, indexType: .uint32,
                                                  indexBuffer: part.mesh.indices, indexBufferOffset: 0,
                                                  instanceCount: batch.count)
                }
            }
        }
        drawParts(true)
        if let marker, let markerInstances, markerCount > 0 {
            encoder.setRenderPipelineState(modelPipelines[0]!)
            encoder.setDepthStencilState(depthState)
            var flags = PartUniforms(flags: SIMD4(0, 0, 1, 2), baseColor: SIMD4(1, 1, 1, 1))
            encoder.setVertexBuffer(marker.vertices, offset: 0, index: 0)
            encoder.setVertexBuffer(markerInstances, offset: 0, index: 2)
            encoder.setFragmentBytes(&flags, length: MemoryLayout<PartUniforms>.stride, index: 3)
            encoder.drawIndexedPrimitives(type: .triangle, indexCount: marker.indexCount, indexType: .uint32,
                                          indexBuffer: marker.indices, indexBufferOffset: 0, instanceCount: markerCount)
        }

        // Water: flat see-through surfaces.
        if state.showWater && !water.isEmpty {
            encoder.setRenderPipelineState(waterPipeline)
            encoder.setDepthStencilState(readOnlyDepthState)
            var flags = PartUniforms(flags: SIMD4(waterTexture == nil ? 0 : 1, 0, 0, 0), baseColor: SIMD4(1, 1, 1, 1))
            encoder.setFragmentBytes(&flags, length: MemoryLayout<PartUniforms>.stride, index: 3)
            encoder.setFragmentTexture(waterTexture, index: 0)
            for area in water {
                encoder.setVertexBuffer(area.vertices, offset: 0, index: 0)
                encoder.drawIndexedPrimitives(type: .triangle, indexCount: area.indexCount, indexType: .uint32,
                                              indexBuffer: area.indices, indexBufferOffset: 0)
            }
        }
        drawParts(false)

        // Waypoint links and road segments, then the selected objects' boxes and the points
        // waiting for input, over everything.
        encoder.setRenderPipelineState(linePipeline)
        encoder.setDepthStencilState(overlayDepthState)
        func lines(_ points: [SIMD3<Float>], _ color: SIMD4<Float>) {
            guard !points.isEmpty else { return }
            var values = points.flatMap { [$0.x, $0.y, $0.z] }
            var flags = PartUniforms(flags: .zero, baseColor: color)
            values.withUnsafeMutableBytes { bytes in
                if bytes.count <= 4096 {
                    encoder.setVertexBytes(bytes.baseAddress!, length: bytes.count, index: 0)
                } else if let buffer = device.makeBuffer(bytes: bytes.baseAddress!, length: bytes.count) {
                    encoder.setVertexBuffer(buffer, offset: 0, index: 0)
                }
            }
            encoder.setFragmentBytes(&flags, length: MemoryLayout<PartUniforms>.stride, index: 3)
            encoder.drawPrimitives(type: .line, vertexStart: 0, vertexCount: points.count)
        }
        if state.showMarkers && !scene.links.isEmpty {
            var byKind: [String: [SIMD3<Float>]] = [:]
            let positions = Dictionary(uniqueKeysWithValues: scene.objects.filter { !$0.hidden }.map { ($0.id, $0) })
            for link in scene.links {
                guard let a = positions[link.from].map(displayed), let b = positions[link.to].map(displayed) else { continue }
                byKind[link.kind, default: []] += [a.position + SIMD3(0, 0, 3), b.position + SIMD3(0, 0, 3)]
            }
            lines(byKind["waypoint"] ?? [], SIMD4(1, 0.85, 0.2, 1))
            lines(byKind["road"] ?? [], SIMD4(0.8, 0.8, 0.8, 1))
            lines(byKind["bridge"] ?? [], SIMD4(0.75, 0.5, 0.3, 1))
        }
        var boxes: [SIMD3<Float>] = []
        for id in overlay.selection {
            guard let object = object(id) else { continue }
            let (low, high) = localBounds(object)
            let transform = Self.transform(of: object)
            var corners: [SIMD3<Float>] = []
            for i in 0..<8 {
                let p = SIMD3(i & 1 == 0 ? low.x : high.x, i & 2 == 0 ? low.y : high.y, i & 4 == 0 ? low.z : high.z)
                let w = transform * SIMD4(p, 1)
                corners.append(SIMD3(w.x, w.y, w.z))
            }
            boxes += [0, 1, 1, 3, 3, 2, 2, 0, 4, 5, 5, 7, 7, 6, 6, 4, 0, 4, 1, 5, 2, 6, 3, 7].map { corners[$0] }
        }
        lines(boxes, SIMD4(1, 0.9, 0.2, 1))
        // A road's first point and a right click waiting for an object: a post with a cross.
        var points: [SIMD3<Float>] = []
        for point in [overlay.roadStart, overlay.pending].compactMap({ $0 }) {
            let ground = SIMD3(point.x, point.y, scene.groundHeight(x: point.x, y: point.y))
            points += [ground, ground + SIMD3(0, 0, 20), ground + SIMD3(-6, 0, 1), ground + SIMD3(6, 0, 1),
                       ground + SIMD3(0, -6, 1), ground + SIMD3(0, 6, 1)]
        }
        lines(points, SIMD4(0.3, 1, 0.5, 1))
        drawHeightToolFeedback(lines: lines)

        let names = drawPolygonTriggers(encoder, viewSize: viewSize, scale: scale, lines: lines)
        if recordLabels { polygonLabels = names.map { ($0.id, $0.frame) } }

        let labels = state.showMarkers ? placeStartLabels(viewSize: viewSize, scale: scale) : []
        if recordLabels { startLabels = labels }
        drawStartLabels(labels, encoder: encoder, viewSize: viewSize, scale: scale)
    }

    // MARK: Height tools

    /// The brush under the cursor (its full part and the feather's edge, on the ground) and the ramp being
    /// dragged (its band), like WorldBuilder's brush and ramp feedback.
    private func drawHeightToolFeedback(lines: ([SIMD3<Float>], SIMD4<Float>) -> Void) {
        func onGround(_ xy: SIMD2<Float>) -> SIMD3<Float> { SIMD3(xy.x, xy.y, scene.groundHeight(x: xy.x, y: xy.y) + 1) }
        func outline(_ corners: [SIMD2<Float>]) -> [SIMD3<Float>] {
            corners.indices.flatMap { [onGround(corners[$0]), onGround(corners[($0 + 1) % corners.count])] }
        }
        if let brush = overlay.brush {
            for (radius, color) in [(brush.radius, SIMD4<Float>(1, 0.85, 0.2, 1)),
                                    (brush.radius + brush.feather, SIMD4<Float>(1, 0.85, 0.2, 0.45))] where radius > 0 {
                let corners: [SIMD2<Float>]
                if brush.square {
                    corners = [SIMD2(-1, -1), SIMD2(1, -1), SIMD2(1, 1), SIMD2(-1, 1)].map { brush.center + $0 * radius }
                } else {
                    corners = (0..<48).map { index in
                        let angle = Float(index) / 48 * 2 * .pi
                        return brush.center + SIMD2(cos(angle), sin(angle)) * radius
                    }
                }
                lines(outline(corners), color)
            }
        }
        if let cells = overlay.cells {
            // A texture tool's cells: their square along the cell lines (each side in cell steps, so it follows
            // the ground), and for a round brush the circle the core keeps the cells' middles inside.
            let color = SIMD4<Float>(0.4, 1, 0.6, 1)
            let size = cells.maximum - cells.minimum
            let steps = max(1, Int((size.x / 10).rounded()))
            let corners = [cells.minimum, SIMD2(cells.maximum.x, cells.minimum.y), cells.maximum,
                           SIMD2(cells.minimum.x, cells.maximum.y)]
            let square = corners.indices.flatMap { side in
                (0..<steps).map { corners[side] + (corners[(side + 1) % 4] - corners[side]) * Float($0) / Float(steps) }
            }
            lines(outline(square), cells.round ? SIMD4(0.4, 1, 0.6, 0.4) : color)
            if cells.round {
                let middle = (cells.minimum + cells.maximum) / 2
                lines(outline((0..<48).map { index in
                    let angle = Float(index) / 48 * 2 * .pi
                    return middle + SIMD2(cos(angle), sin(angle)) * size.x / 2
                }), color)
            }
        }
        if let ramp = overlay.ramp, ramp.count == 2, simd_distance(ramp[0], ramp[1]) > 0.5 {
            let along = simd_normalize(ramp[1] - ramp[0])
            let across = SIMD2(-along.y, along.x) * overlay.rampWidth / 2
            lines(outline([ramp[0] - across, ramp[1] - across, ramp[1] + across, ramp[0] + across]), SIMD4(0.3, 0.9, 1, 1))
            lines([onGround(ramp[0]), onGround(ramp[1])], SIMD4(0.3, 0.9, 1, 1))
        }
    }

    // MARK: Polygon triggers

    /// A polygon trigger as drawn: the selected one being dragged shows where it goes (a point, a
    /// point inserted on an edge, the whole polygon), like an object being moved.
    private func displayedPoints(_ polygon: MapPolygonTrigger) -> [SIMD3<Float>] {
        let polygons = overlay.polygons
        let gesture = overlay.gesture
        guard polygons.selected == polygon.id, gesture.kind.hasPrefix("polygon_") else { return polygon.points }
        var points = polygon.points
        let drag = gesture.drag
        func onGround(_ xy: SIMD2<Float>, _ old: Float) -> SIMD3<Float> {
            SIMD3(xy.x, xy.y, polygon.water ? old : scene.groundHeight(x: xy.x, y: xy.y))
        }
        switch gesture.kind {
        case "polygon_point" where points.indices.contains(polygons.point):
            let p = points[polygons.point]
            points[polygons.point] = onGround(SIMD2(p.x, p.y) + drag, p.z)
        case "polygon_insert" where polygons.point >= 0 && polygons.point <= points.count:
            points.insert(onGround(polygons.press + drag, points.first?.z ?? 0), at: polygons.point)
        case "polygon_move":
            points = points.map { SIMD3($0.x + drag.x, $0.y + drag.y, $0.z) }
        default:
            break
        }
        return points
    }

    /// The layer (polygon.show) or the polygon tool (the core's polygons_visible): every polygon trigger's
    /// outline and name, an area filled see-through;
    /// water areas and rivers keep their water and get a blue outline. Purple: added or changed in this
    /// session. The selected one (shown also with the layer off) brighter, with handles on its points;
    /// the polygon tool's points being drawn. Returns the name labels drawn.
    private func drawPolygonTriggers(_ encoder: MTLRenderCommandEncoder, viewSize: CGSize, scale: CGFloat,
                                     lines: ([SIMD3<Float>], SIMD4<Float>) -> Void) -> [(id: Int64, frame: CGRect)] {
        let polygons = overlay.polygons
        let lift = SIMD3<Float>(0, 0, 1.5)
        var names: [(id: Int64, text: String, color: UInt32, anchor: SIMD3<Float>)] = []
        for polygon in scene.polygonTriggers {
            let selected = polygons.selected == polygon.id
            guard polygons.visible || selected || (polygons.waterVisible && polygon.water), polygon.points.count >= 2 else {
                continue
            }
            let points = displayedPoints(polygon)
            let water = polygon.kind != "area"
            let base: SIMD4<Float> = polygon.changed ? SIMD4(0.62, 0.32, 0.95, 1)
                : water ? SIMD4(0.35, 0.7, 1, 1) : SIMD4(1, 0.78, 0.25, 1)
            if !water && points.count >= 3 {
                // The core's triangles while the points are as stored; a dragged one as a fan.
                var triangles: [SIMD3<Float>] = []
                if points.count == polygon.points.count && !overlay.gesture.kind.hasPrefix("polygon_") || !selected {
                    triangles = polygon.indices.compactMap { points.indices.contains(Int($0)) ? points[Int($0)] + lift : nil }
                } else {
                    for i in 1..<(points.count - 1) { triangles += [points[0], points[i], points[i + 1]].map { $0 + lift } }
                }
                if !triangles.isEmpty {
                    encoder.setRenderPipelineState(fillPipeline)
                    var values = triangles.flatMap { [$0.x, $0.y, $0.z] }
                    var flags = PartUniforms(flags: .zero, baseColor: SIMD4(base.x, base.y, base.z, selected ? 0.32 : 0.18))
                    values.withUnsafeMutableBytes { bytes in
                        if bytes.count <= 4096 {
                            encoder.setVertexBytes(bytes.baseAddress!, length: bytes.count, index: 0)
                        } else if let buffer = device.makeBuffer(bytes: bytes.baseAddress!, length: bytes.count) {
                            encoder.setVertexBuffer(buffer, offset: 0, index: 0)
                        }
                    }
                    encoder.setFragmentBytes(&flags, length: MemoryLayout<PartUniforms>.stride, index: 3)
                    encoder.drawPrimitives(type: .triangle, vertexStart: 0, vertexCount: triangles.count)
                    encoder.setRenderPipelineState(linePipeline)
                }
            }
            var outline: [SIMD3<Float>] = []
            for i in points.indices {
                outline += [points[i] + lift, points[(i + 1) % points.count] + lift]
            }
            lines(outline, selected ? SIMD4(1, 1, 1, 1) : base)
            if selected {
                // Handles: a small cross on each point, the selected point's taller.
                var handles: [SIMD3<Float>] = []
                for (index, point) in points.enumerated() {
                    let size: Float = index == polygons.point ? 7 : 4
                    let p = point + lift
                    handles += [p + SIMD3(-size, 0, 0), p + SIMD3(size, 0, 0), p + SIMD3(0, -size, 0), p + SIMD3(0, size, 0),
                                p, p + SIMD3(0, 0, index == polygons.point ? 16 : 8)]
                }
                lines(handles, SIMD4(1, 0.9, 0.2, 1))
            }
            let center = polygon.center
            let label = polygon.name + (polygon.kind == "water" ? " (water)" : polygon.kind == "river" ? " (river)" : "")
            let color: UInt32 = polygon.changed ? 0x9E52F2 : water ? 0x59B3FF : 0xFFC740
            names.append((polygon.id, label, color, SIMD3(center.x, center.y, scene.groundHeight(x: center.x, y: center.y) + 4)))
        }
        // The polygon tool's points so far, joined, the first one marked.
        if !polygons.draft.isEmpty {
            let draft = polygons.draft.map { SIMD3($0.x, $0.y, scene.groundHeight(x: $0.x, y: $0.y)) + lift }
            var path: [SIMD3<Float>] = []
            for i in 0..<(draft.count - 1) { path += [draft[i], draft[i + 1]] }
            let first = draft[0]
            path += [first, first + SIMD3(0, 0, 14), first + SIMD3(-5, 0, 0), first + SIMD3(5, 0, 0)]
            lines(path, SIMD4(0.3, 1, 0.5, 1))
        }
        // Their names over everything, farther ones first.
        encoder.setRenderPipelineState(labelPipeline)
        encoder.setFragmentSamplerState(labelSampler, index: 0)
        var drawn: [(id: Int64, frame: CGRect)] = []
        let eye = state.eye
        for name in names.sorted(by: { simd_distance(eye, $0.anchor) > simd_distance(eye, $1.anchor) }) {
            guard viewSize.width > 0, viewSize.height > 0, let point = state.viewPoint(of: name.anchor, size: viewSize),
                  let (texture, size) = nameTexture(text: name.text, color: name.color, scale: scale) else { continue }
            let anchor = CGPoint(x: (point.x * scale).rounded() / scale, y: (point.y * scale).rounded() / scale)
            let f = CGRect(x: anchor.x - size.width / 2, y: anchor.y - size.height / 2, width: size.width, height: size.height)
            var rect = SIMD4(Float(f.minX / viewSize.width) * 2 - 1, 1 - Float(f.minY / viewSize.height) * 2,
                             Float(f.maxX / viewSize.width) * 2 - 1, 1 - Float(f.maxY / viewSize.height) * 2)
            encoder.setVertexBytes(&rect, length: MemoryLayout<SIMD4<Float>>.stride, index: 0)
            encoder.setFragmentTexture(texture, index: 0)
            encoder.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: 4)
            drawn.append((name.id, f))
        }
        encoder.setRenderPipelineState(linePipeline)
        return drawn
    }

    /// A polygon trigger's name: dark see-through pill, the text in its layer color.
    private func nameTexture(text: String, color: UInt32, scale: CGFloat) -> (texture: MTLTexture, size: CGSize)? {
        let key = NameKey(text: text, color: color, scale: scale)
        if let cached = nameTextures[key] { return cached }
        let ink = NSColor(srgbRed: CGFloat((color >> 16) & 0xFF) / 255, green: CGFloat((color >> 8) & 0xFF) / 255,
                          blue: CGFloat(color & 0xFF) / 255, alpha: 1)
        let string = NSAttributedString(string: text.isEmpty ? "(no name)" : text, attributes: [
            .font: NSFont.systemFont(ofSize: 12, weight: .semibold), .foregroundColor: ink])
        let textSize = string.size()
        let size = CGSize(width: ceil(textSize.width) + 12, height: 20)
        let width = Int(ceil(size.width * scale)), height = Int(ceil(size.height * scale))
        guard width > 0, height > 0,
              let context = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: width * 4,
                                      space: CGColorSpace(name: CGColorSpace.sRGB)!,
                                      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue | CGBitmapInfo.byteOrder32Big.rawValue)
        else { return nil }
        context.scaleBy(x: scale, y: scale)
        let body = CGRect(origin: .zero, size: size)
        context.addPath(CGPath(roundedRect: body, cornerWidth: 6, cornerHeight: 6, transform: nil))
        context.setFillColor(NSColor(white: 0, alpha: 0.6).cgColor)
        context.fillPath()
        NSGraphicsContext.saveGraphicsState()
        NSGraphicsContext.current = NSGraphicsContext(cgContext: context, flipped: false)
        string.draw(at: CGPoint(x: 6, y: body.midY - textSize.height / 2))
        NSGraphicsContext.restoreGraphicsState()
        guard let pixels = context.data else { return nil }
        let descriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .rgba8Unorm, width: width, height: height,
                                                                  mipmapped: false)
        descriptor.usage = .shaderRead
        guard let texture = device.makeTexture(descriptor: descriptor) else { return nil }
        texture.replace(region: MTLRegionMake2D(0, 0, width, height), mipmapLevel: 0, withBytes: pixels, bytesPerRow: width * 4)
        let result = (texture, CGSize(width: CGFloat(width) / scale, height: CGFloat(height) / scale))
        nameTextures[key] = result
        return result
    }

    // MARK: Start labels

    /// Where each start waypoint's label goes this frame: over the waypoint's marker, from the same
    /// camera as the frame (so it moves with the map, not after it); none behind the camera.
    /// Farther ones first, so nearer labels cover them.
    private func placeStartLabels(viewSize: CGSize, scale: CGFloat) -> [StartLabel] {
        var placed: [(depth: Float, label: StartLabel)] = []
        let eye = state.eye
        for stored in scene.objects where stored.start > 0 && !stored.hidden {
            let object = displayed(stored)
            let top = object.position + SIMD3(0, 0, 13)
            guard let point = state.viewPoint(of: top, size: viewSize),
                  let size = labelTexture(start: object.start, color: object.color, scale: scale)?.size else { continue }
            // Whole pixels: the texture is drawn texel for pixel.
            let anchor = CGPoint(x: (point.x * scale).rounded() / scale, y: (point.y * scale).rounded() / scale)
            let frame = CGRect(x: anchor.x - size.width / 2, y: anchor.y - size.height, width: size.width, height: size.height)
            placed.append((simd_distance(eye, top),
                           StartLabel(start: object.start, object: object.id, color: object.color, anchor: anchor, frame: frame)))
        }
        return placed.sorted { $0.depth > $1.depth }.map(\.label)
    }

    private func drawStartLabels(_ labels: [StartLabel], encoder: MTLRenderCommandEncoder, viewSize: CGSize, scale: CGFloat) {
        guard !labels.isEmpty, viewSize.width > 0, viewSize.height > 0 else { return }
        encoder.setRenderPipelineState(labelPipeline)
        encoder.setDepthStencilState(overlayDepthState)
        encoder.setFragmentSamplerState(labelSampler, index: 0)
        for label in labels {
            guard let texture = labelTexture(start: label.start, color: label.color, scale: scale)?.texture else { continue }
            let f = label.frame
            var rect = SIMD4(Float(f.minX / viewSize.width) * 2 - 1, 1 - Float(f.minY / viewSize.height) * 2,
                             Float(f.maxX / viewSize.width) * 2 - 1, 1 - Float(f.maxY / viewSize.height) * 2)
            encoder.setVertexBytes(&rect, length: MemoryLayout<SIMD4<Float>>.stride, index: 0)
            encoder.setFragmentTexture(texture, index: 0)
            encoder.drawPrimitives(type: .triangleStrip, vertexStart: 0, vertexCount: 4)
        }
    }

    /// The label of start position `start`: a pill in its color with "Start" and a big number, and a
    /// pointer down to the waypoint. Drawn once per start, color and scale.
    private func labelTexture(start: Int, color: UInt32, scale: CGFloat) -> (texture: MTLTexture, size: CGSize)? {
        let key = LabelKey(start: start, color: color, scale: scale)
        if let cached = labelTextures[key] { return cached }
        let fill = NSColor(srgbRed: CGFloat((color >> 16) & 0xFF) / 255, green: CGFloat((color >> 8) & 0xFF) / 255,
                           blue: CGFloat(color & 0xFF) / 255, alpha: 1)
        let luminance = 0.299 * fill.redComponent + 0.587 * fill.greenComponent + 0.114 * fill.blueComponent
        let ink = luminance > 0.6 ? NSColor(white: 0.08, alpha: 1) : NSColor.white
        let text = NSMutableAttributedString(string: "Start ", attributes: [
            .font: NSFont.systemFont(ofSize: 12, weight: .semibold), .foregroundColor: ink])
        text.append(NSAttributedString(string: String(start), attributes: [
            .font: NSFont.systemFont(ofSize: 19, weight: .heavy), .foregroundColor: ink]))
        let textSize = text.size()
        let pill = CGSize(width: ceil(textSize.width) + 18, height: 26)
        let pointer: CGFloat = 7, outline: CGFloat = 1.5
        let size = CGSize(width: pill.width + 2 * outline, height: pill.height + pointer + 2 * outline)
        let width = Int(ceil(size.width * scale)), height = Int(ceil(size.height * scale))
        guard let context = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: width * 4,
                                      space: CGColorSpace(name: CGColorSpace.sRGB)!,
                                      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue | CGBitmapInfo.byteOrder32Big.rawValue)
        else { return nil }
        context.scaleBy(x: scale, y: scale)
        // Origin bottom left: the pointer's tip at the bottom middle, the pill above it.
        let body = CGRect(x: outline, y: outline + pointer, width: pill.width, height: pill.height)
        let shape = CGMutablePath()
        shape.addRoundedRect(in: body, cornerWidth: pill.height / 2, cornerHeight: pill.height / 2)
        shape.move(to: CGPoint(x: size.width / 2 - 6, y: body.minY + 1))
        shape.addLine(to: CGPoint(x: size.width / 2, y: outline))
        shape.addLine(to: CGPoint(x: size.width / 2 + 6, y: body.minY + 1))
        shape.closeSubpath()
        context.addPath(shape)
        context.setStrokeColor(NSColor(white: 0, alpha: 0.75).cgColor)
        context.setLineWidth(outline * 2)
        context.setLineJoin(.round)
        context.strokePath()
        context.addPath(shape)
        context.setFillColor(fill.cgColor)
        context.fillPath()
        NSGraphicsContext.saveGraphicsState()
        NSGraphicsContext.current = NSGraphicsContext(cgContext: context, flipped: false)
        text.draw(at: CGPoint(x: body.midX - textSize.width / 2, y: body.midY - textSize.height / 2))
        NSGraphicsContext.restoreGraphicsState()
        guard let pixels = context.data else { return nil }
        let descriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .rgba8Unorm, width: width, height: height,
                                                                  mipmapped: false)
        descriptor.usage = .shaderRead
        guard let texture = device.makeTexture(descriptor: descriptor) else { return nil }
        texture.replace(region: MTLRegionMake2D(0, 0, width, height), mipmapLevel: 0, withBytes: pixels,
                        bytesPerRow: width * 4)
        let result = (texture, CGSize(width: CGFloat(width) / scale, height: CGFloat(height) / scale))
        labelTextures[key] = result
        return result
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

/// MTKView that turns mouse and key input into core commands (`map.press`, `map.drag`,
/// `map.release`, `map.click_right`, `edit.*`) with what needs the camera: the ground point under
/// the cursor, the objects under it and those inside a rubber band. What an input means (select,
/// move, place, pan) is the core's decision; the view moves its camera when the store's gesture
/// says "pan" or "orbit". Scroll and pinch zoom and the rotate gesture turn the camera directly.
final class MapMTKView: MTKView {
    var state: MapViewState?
    weak var renderer: MapRenderer?
    weak var editor: EditorModel?
    private var downPoint: NSPoint?
    private var lastPoint: NSPoint?
    private var dragged = false
    /// The core has run this press (its answer came): the store's gesture is this press's. Until
    /// then a drag keeps its camera movement and a release waits.
    private var pressRun = false
    private var pressSerial = 0
    private var heldMoves: [SIMD2<Float>] = []

    /// The gesture is the core's answer to the press: a pan or a turn waits for it, then takes the
    /// moves one by one, as they came (the camera clamps its tilt at each). "move": the renderer
    /// draws the selection where the store says.
    private func moveCamera() {
        guard let state else { return }
        for delta in heldMoves {
            switch editor?.mapGesture.kind {
            case "pan": state.pan(dx: delta.x, dy: delta.y, viewHeight: Float(bounds.height))
            case "orbit": state.rotate(dx: delta.x, dy: delta.y)
            default: break
            }
        }
        heldMoves.removeAll()
    }
    private var heldRelease: (() -> Void)?
    private let band = CAShapeLayer()
    private var tracking: NSTrackingArea?

    override var acceptsFirstResponder: Bool { true }

    override func viewDidMoveToWindow() {
        super.viewDidMoveToWindow()
        // Mouse moves reach the view as the first responder too, not only through its tracking
        // area (whose idea of where the pointer is can lag after a layout change).
        window?.acceptsMouseMovedEvents = true
    }

    /// A point of the view with the origin top left, as MapViewState takes it.
    private func viewPoint(_ point: NSPoint) -> CGPoint { CGPoint(x: point.x, y: bounds.height - point.y) }
    private func viewPoint(_ event: NSEvent) -> CGPoint { viewPoint(convert(event.locationInWindow, from: nil)) }

    private func ground(_ event: NSEvent) -> SIMD2<Float>? {
        guard let state, let renderer,
              let point = state.groundPoint(at: viewPoint(event), size: bounds.size, scene: renderer.scene) else { return nil }
        return SIMD2(point.x, point.y)
    }

    /// "x\ty" of the ground under the cursor, "\t" when it is off the map.
    private func groundArgument(_ event: NSEvent) -> String {
        guard let point = ground(event) else { return "\t" }
        return EditorModel.number(point.x) + "\t" + EditorModel.number(point.y)
    }

    /// "\t<radius>": how far 8 points of the view reach on the ground under the cursor (world units),
    /// what counts as on a polygon trigger's point or edge; "" off the map.
    private func pickRadiusArgument(_ event: NSEvent) -> String {
        guard let state, let renderer else { return "" }
        let point = viewPoint(event)
        guard let here = state.groundPoint(at: point, size: bounds.size, scene: renderer.scene),
              let there = state.groundPoint(at: CGPoint(x: point.x + 8, y: point.y), size: bounds.size, scene: renderer.scene)
        else { return "" }
        return "\t" + EditorModel.number(max(simd_distance(here, there), 1))
    }

    private func hitsArgument(_ event: NSEvent) -> String {
        (renderer?.hits(at: viewPoint(event), size: bounds.size) ?? []).map(String.init).joined(separator: ",")
    }

    private static func modifiers(_ event: NSEvent) -> String {
        var names: [String] = []
        if event.modifierFlags.contains(.shift) { names.append("shift") }
        if event.modifierFlags.contains(.option) { names.append("alt") }
        if event.modifierFlags.contains(.command) { names.append("cmd") }
        return names.joined(separator: ",")
    }

    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        if let tracking { removeTrackingArea(tracking) }
        let area = NSTrackingArea(rect: bounds, options: [.mouseMoved, .mouseEnteredAndExited, .activeInKeyWindow, .inVisibleRect],
                                  owner: self, userInfo: nil)
        addTrackingArea(area)
        tracking = area
    }

    override func mouseMoved(with event: NSEvent) {
        // Where ⌘V pastes; nil while the pointer is over another view.
        let inside = bounds.contains(convert(event.locationInWindow, from: nil))
        editor?.cursorGround = inside ? ground(event) : nil
    }

    override func mouseExited(with event: NSEvent) {
        editor?.cursorGround = nil
    }

    override func mouseDown(with event: NSEvent) {
        window?.makeFirstResponder(self)
        if event.modifierFlags.contains(.control) {
            rightMouseDown(with: event)
            return
        }
        downPoint = convert(event.locationInWindow, from: nil)
        lastPoint = downPoint
        dragged = false
        if let release = heldRelease {  // the press before is still not answered: it ends first
            heldRelease = nil
            release()
        }
        pressRun = false
        pressSerial += 1
        let serial = pressSerial
        heldMoves.removeAll()
        editor?.send("map.press\t" + groundArgument(event) + "\t" + Self.modifiers(event) + "\t" + hitsArgument(event)
                     + pickRadiusArgument(event)) {
            [weak self] _ in
            guard let self, serial == self.pressSerial else { return }
            self.pressRun = true
            self.moveCamera()
            if let release = self.heldRelease {
                self.heldRelease = nil
                release()
            }
        }
    }

    override func mouseDragged(with event: NSEvent) {
        guard let state, let editor, let downPoint else { return }
        // Deltas from the locations, not event.deltaX/Y (not every event source fills those).
        let point = convert(event.locationInWindow, from: nil)
        let dx = Float(point.x - (lastPoint ?? point).x)
        let dy = Float((lastPoint ?? point).y - point.y)  // down is positive, like NSEvent.deltaY
        lastPoint = point
        if !dragged {
            dragged = hypot(point.x - downPoint.x, point.y - downPoint.y) > 3
            guard dragged else { return }
        }
        editor.cursorGround = ground(event)  // the brush under the cursor follows the drag
        editor.send("map.drag\t" + groundArgument(event))
        heldMoves.append(SIMD2(dx, dy))
        guard pressRun else { return }
        moveCamera()
        if editor.mapGesture.kind == "band" { showBand(from: downPoint, to: point) }
    }

    override func mouseUp(with event: NSEvent) {
        defer { downPoint = nil; lastPoint = nil; band.removeFromSuperlayer() }
        guard let editor, let downPoint else { return }
        let point = convert(event.locationInWindow, from: nil)
        // A rubber band needs the press's gesture: before the core ran the press, the release waits.
        let release = { [weak self, weak editor] in
            guard let self, let editor else { return }
            var inside = ""
            if editor.mapGesture.kind == "band", let renderer = self.renderer {
                let a = self.viewPoint(downPoint), b = self.viewPoint(point)
                let rect = CGRect(x: min(a.x, b.x), y: min(a.y, b.y), width: abs(a.x - b.x), height: abs(a.y - b.y))
                inside = renderer.objects(in: rect, size: self.bounds.size).map(String.init).joined(separator: ",")
            }
            editor.send("map.release\t" + inside)
        }
        if pressRun { release() } else { heldRelease = release }
    }

    private func showBand(from a: NSPoint, to b: NSPoint) {
        if band.superlayer == nil, let layer {
            band.fillColor = NSColor.controlAccentColor.withAlphaComponent(0.15).cgColor
            band.strokeColor = NSColor.controlAccentColor.cgColor
            band.lineWidth = 1
            layer.addSublayer(band)
        }
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        band.frame = bounds
        band.path = CGPath(rect: CGRect(x: min(a.x, b.x), y: min(a.y, b.y), width: abs(a.x - b.x), height: abs(a.y - b.y)),
                           transform: nil)
        CATransaction.commit()
    }

    override func rightMouseDown(with event: NSEvent) {
        window?.makeFirstResponder(self)
        editor?.send("map.click_right\t" + groundArgument(event) + "\t" + hitsArgument(event) + pickRadiusArgument(event))
    }

    override func keyDown(with event: NSEvent) {
        guard let editor else { return super.keyDown(with: event) }
        switch event.keyCode {
        case 51, 117: editor.send("edit.delete")  // Delete, Forward Delete
        case 53: editor.send("edit.cancel")       // Esc
        case 36, 76 where editor.mapEditor.tool == "polygon" || editor.mapEditor.tool == "water":
            editor.send("polygon.close")  // Return, Enter
        default:
            switch event.charactersIgnoringModifiers {  // with ⇧ these are { and } on most layouts
            case "[": editor.send("edit.rotate\t-15")
            case "]": editor.send("edit.rotate\t15")
            case "{": editor.send("edit.rotate\t-1")
            case "}": editor.send("edit.rotate\t1")
            default: super.keyDown(with: event)
            }
        }
    }

    // Like every Mac app with a canvas: a two-finger trackpad swipe moves the map (the deltas
    // already follow the user's natural-scrolling setting), a pinch zooms (magnify below).
    // A mouse wheel, which only has lines, zooms; so does ⌘ with either.
    override func scrollWheel(with event: NSEvent) {
        guard let state else { return }
        if event.hasPreciseScrollingDeltas && !event.modifierFlags.contains(.command) {
            state.pan(dx: Float(event.scrollingDeltaX), dy: Float(event.scrollingDeltaY),
                      viewHeight: Float(bounds.height))
        } else {
            let lines = event.hasPreciseScrollingDeltas ? event.scrollingDeltaY * 0.1 : event.scrollingDeltaY
            zoom(by: 1 + Float(lines) * -0.1, at: event)
        }
    }

    override func magnify(with event: NSEvent) {
        zoom(by: 1 - Float(event.magnification), at: event)
    }

    private func zoom(by factor: Float, at event: NSEvent) {
        guard let state else { return }
        guard let renderer else { return state.zoom(by: factor) }
        state.zoom(by: factor, at: viewPoint(event), size: bounds.size, scene: renderer.scene)
    }

    override func rotate(with event: NSEvent) {
        state?.rotate(dx: Float(event.rotation) * 2, dy: 0)
    }
}

struct MapMetalView: NSViewRepresentable {
    let scene: MapScene
    let models: [MapModelData]
    let textures: [String: PreviewTexture]
    let editor: EditorModel
    @ObservedObject var state: MapViewState

    func makeCoordinator() -> MapRenderer? { MapRenderer(state: state) }

    func makeNSView(context: Context) -> NSView {
        guard let renderer = context.coordinator else {
            let label = NSTextField(labelWithString: "Metal is not available")
            label.alignment = .center
            return label
        }
        let view = MapMTKView(frame: .zero, device: renderer.device)
        view.state = state
        view.renderer = renderer
        view.editor = editor
        view.colorPixelFormat = .bgra8Unorm
        view.depthStencilPixelFormat = .depth32Float
        view.clearColor = MTLClearColor(red: 0.12, green: 0.13, blue: 0.15, alpha: 1)
        view.preferredFramesPerSecond = 60
        view.delegate = renderer
        // Read every frame, outside SwiftUI: a drag changes it with every mouse move.
        renderer.overlaySource = { [weak editor] in editor?.mapOverlay ?? MapOverlay() }
        update(renderer)
        return view
    }

    func updateNSView(_ view: NSView, context: Context) {
        if let renderer = context.coordinator { update(renderer) }
    }

    private func update(_ renderer: MapRenderer) {
        renderer.present(scene)
        renderer.present(models: models, textures: textures)
    }
}

/// The map being opened: its name, how far it is and what the core is writing. The UI stays usable
/// meanwhile (the core works on its own queue): another map can be chosen, the newest one wins.
struct MapLoading: View {
    @Environment(EditorModel.self) private var editor

    var body: some View {
        VStack(spacing: 6) {
            Text("Opening \(editor.mapLoadingName)…").font(.headline)
            ProgressView(value: min(max(editor.mapProgress, 0), 1))
                .frame(width: 260)
                .accessibilityIdentifier("map.progress")
            Text(editor.mapMessage).font(.caption).foregroundStyle(.secondary).lineLimit(1)
        }
        .padding(14)
        .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 8))
    }
}

/// What the Maps mode shows of the open map: the map itself, its END triggers or EA's scripts
/// (read-only, "Legacy scripts").
enum MapPane: String, CaseIterable, Identifiable {
    case map = "Map", triggers = "Triggers", scripts = "Scripts"
    var id: String { rawValue }
    var title: String { self == .scripts ? "Legacy scripts" : rawValue }
}

/// The map with its controls, the placement bar and the selection's inspector; or its scripts.
struct MapScreen: View {
    @Environment(EditorModel.self) private var editor
    @StateObject private var state = MapViewState()
    @AppStorage("mapPane") private var pane = MapPane.map

    var body: some View {
        VStack(spacing: 0) {
            HStack {
                Picker("Show", selection: $pane) {
                    ForEach(MapPane.allCases) { Text($0.title).tag($0) }
                }
                .pickerStyle(.segmented)
                .labelsHidden()
                .frame(width: 330)
                .accessibilityIdentifier("map.pane")
                if pane == .scripts && editor.mapState == "ready" {
                    Text("scripts: \(editor.mapScripts.nodes.filter { !$0.isGroup }.count), read-only")
                        .font(.caption).foregroundStyle(.secondary)
                }
                Spacer()
            }
            .padding(.horizontal, 10)
            .padding(.vertical, 5)
            ZStack {
                // The map view stays (hidden under the scripts): its GPU resources are kept.
                MapMetalView(scene: editor.mapScene, models: editor.mapModels, textures: editor.mapModelTextures,
                             editor: editor, state: state)
                if pane == .scripts && editor.mapState == "ready" {
                    ScriptsScreen().background(Color(nsColor: .windowBackgroundColor))
                }
                if pane == .triggers && editor.mapState == "ready" {
                    TriggersScreen().background(Color(nsColor: .windowBackgroundColor))
                }
                switch editor.mapState {
                case "loading": MapLoading()
                case "error": Text(editor.mapMessage).foregroundStyle(.secondary).padding()
                case "idle": Text("Choose a map").foregroundStyle(.secondary)
                default: EmptyView()
                }
            }
            if pane == .map {
                PlacementBar().disabled(!editor.canEditMap)
                HStack(spacing: 12) {
                    Toggle("Models", isOn: $state.showModels).toggleStyle(.checkbox)
                        .accessibilityIdentifier("map.showModels")
                    Toggle("Markers", isOn: $state.showMarkers).toggleStyle(.checkbox)
                        .accessibilityIdentifier("map.showMarkers")
                        .help("Waypoints and their links, roads, sounds and objects whose model is missing")
                    Toggle("Water", isOn: $state.showWater).toggleStyle(.checkbox)
                        .accessibilityIdentifier("map.showWater")
                    // The passability overlay for every tool (the Passability brush shows it anyway): the core's switch.
                    Toggle("Passability", isOn: Binding(get: { editor.mapEditor.passabilityShown }, set: {
                        editor.send("terrain.passability_overlay\t" + ($0 ? "1" : "0"))
                    }))
                    .toggleStyle(.checkbox)
                    .accessibilityIdentifier("map.showPassability")
                    HelpMark(text: editor.editorTerms["terrain/passability_overlay"]?.help ?? "",
                             id: "map.help.passability_overlay")
                    Toggle("Polygon triggers", isOn: Binding(get: { editor.polygonTriggerEditor.shown },
                                                             set: { editor.send("polygon.show\t" + ($0 ? "1" : "0")) }))
                        .toggleStyle(.checkbox)
                        .accessibilityIdentifier("map.showPolygons")
                    PolygonTriggerHelpMark(term: "polygon_trigger", id: "polygon.help.layer")
                    // The core's side filter (view.side): the objects for one side, and those for every side.
                    Picker("Side", selection: Binding(get: { editor.mapEditor.sideShown },
                                                      set: { editor.send(editorCommand("view.side", $0)) })) {
                        Text("All sides").tag("")
                        ForEach(editor.sideChoices, id: \.self) { side in Text(side).tag(side) }
                        if !editor.mapEditor.sideShown.isEmpty && !editor.sideChoices.contains(editor.mapEditor.sideShown) {
                            Text(editor.mapEditor.sideShown).tag(editor.mapEditor.sideShown)
                        }
                    }
                    .fixedSize()
                    .accessibilityIdentifier("map.sideShown")
                    .help("Show only the objects for one side (their For side) and the objects for every side")
                    Spacer()
                    if editor.mapModelCount > 0 && editor.mapModelsLoaded < editor.mapModelCount {
                        ProgressView(value: Double(editor.mapModelsLoaded), total: Double(editor.mapModelCount))
                            .frame(width: 100)
                        Text("Models \(editor.mapModelsLoaded)/\(editor.mapModelCount)").font(.caption)
                    }
                    Text(editor.mapMessage).font(.caption).foregroundStyle(.secondary).lineLimit(1)
                        .help(editor.mapWarnings.joined(separator: "\n"))
                }
                .padding(.horizontal, 10)
                .padding(.vertical, 6)
                Text("Drag or two-finger swipe to pan, ⌥-drag to turn, pinch or mouse wheel to zoom at the cursor, click to select, ⇧-click or ⇧-drag to add. "
                     + "Right-click places, drag the selection to move it, [ ] turn it, Delete removes it, "
                     + "⌘C ⌘V ⌘D copy, paste, duplicate, ⌘Z undoes. \"Start N\" marks start positions")
                    .font(.caption2).foregroundStyle(.tertiary).padding(.bottom, 4)
            }
        }
        .inspector(isPresented: Binding(get: {
            pane == .map && (!editor.mapSelection.isEmpty || editor.polygonTriggerEditor.visible
                             || editor.polygonTriggerEditor.waterVisible || editor.polygonTriggerEditor.selected != nil)
        }, set: { if !$0 { editor.send("selection.set\t"); editor.send("polygon.show\t0") } })) {
            Group {
                if editor.mapSelection.isEmpty {
                    PolygonTriggerPanel { polygon in state.frame(polygon, scene: editor.mapScene) }
                } else {
                    MapObjectInspector()
                }
            }
            .inspectorColumnWidth(min: 280, ideal: 340)
        }
    }
}

/// The placement tool (object, waypoint, road, bridge, polygon trigger, water, heights, textures) with what it places;
/// undo, redo, save and the core's note. Two rows like the Windows bar: the tools with the note and the
/// actions (PlacementToolRowLayout: the actions wrap under the tools when both do not fit, the tools split
/// into rows when even they alone do not), then the tool's options on a row of their own. Nothing in it
/// asks for more width than the map's column has next to the map list and the inspector.
struct PlacementBar: View {
    @Environment(EditorModel.self) private var editor
    /// How many tools one picker holds (all eight, four, three or two): chosen from the bar's width, which the map's
    /// column gives it and the tools never change (see toolsPerRow).
    @State private var toolsPerRow = PlacementBar.tools.count

    private static let tools = [("Object", "object"), ("Waypoint", "waypoint"), ("Road", "road"), ("Bridge", "bridge"),
                                ("Polygon Trigger", "polygon"), ("Water", "water"), ("Heights", "heights"),
                                ("Textures", "textures")]
    private static let horizontalPadding: CGFloat = 10

    /// The width the tools need with `perRow` of them in a picker: the widest picker, measured as AppKit
    /// draws it (a SwiftUI segmented picker is an NSSegmentedControl with equally wide segments).
    private static let toolRowWidths: [Int: CGFloat] = Dictionary(uniqueKeysWithValues: [tools.count, 4, 3, 2].map { perRow in
        let widths = stride(from: 0, to: tools.count, by: perRow).map { start in
            let control = NSSegmentedControl(labels: tools[start..<min(start + perRow, tools.count)].map(\.0),
                                             trackingMode: .selectOne, target: nil, action: nil)
            control.segmentDistribution = .fillEqually
            return control.intrinsicContentSize.width
        }
        return (perRow, widths.max() ?? 0)
    })

    /// The most tools per picker that fit in a bar `width` wide: all eight in one, else rows of four, of three,
    /// else of two.
    /// Decided here from the bar's own width, never inside a layout pass: a ViewThatFits picked another
    /// child for each size it was asked about (the window's minimum size asks with no width at all), so
    /// every Update Constraints pass changed the view tree and asked for one more, until AppKit stopped
    /// the app ("needing another Update Constraints in Window pass", seen when a modal panel opened).
    private static func toolsPerRow(width: CGFloat) -> Int {
        let available = width - 2 * horizontalPadding
        return [tools.count, 4, 3].first { (toolRowWidths[$0] ?? .infinity) <= available } ?? 2
    }

    var body: some View {
        let state = editor.mapEditor
        VStack(alignment: .leading, spacing: 4) {
            PlacementToolRowLayout {
                toolPicker
                Text(state.note).font(.caption)
                    .foregroundStyle(state.noteKind == "error" ? .red : state.noteKind == "warning" ? .orange : .secondary)
                    .lineLimit(1).truncationMode(.middle).help(state.note)
                    .accessibilityIdentifier("placement.note")
                actions
            }
            HStack(spacing: 10) {
                toolOptions
                Spacer(minLength: 0)
            }
        }
        .padding(.horizontal, Self.horizontalPadding)
        .padding(.top, 6)
        // The bar is as wide as the map's column (its rows ask for no more than they are offered), so the
        // tools' rows change only when the column does, and changing them changes only the bar's height.
        .onGeometryChange(for: Int.self) { Self.toolsPerRow(width: $0.size.width) } action: { toolsPerRow = $0 }
    }

    /// The tools as segmented pickers: one row when it fits, else rows of three, then of two, so every
    /// tool stays whole on a narrow window.
    private var toolPicker: some View {
        toolRows(perRow: toolsPerRow)
            .accessibilityIdentifier("placement.tool")
            .help("What a right click on the map places")
    }

    private func toolRows(perRow: Int) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            ForEach(Array(stride(from: 0, to: Self.tools.count, by: perRow)), id: \.self) { start in
                let row = Array(Self.tools[start..<min(start + perRow, Self.tools.count)])
                // A row whose tools are all off shows none chosen (the store's tool is in another row).
                Picker("Place", selection: Binding<String?>(get: {
                    let state = editor.mapEditor
                    let tool = state.heightTool ? "heights" : state.textureTool ? "textures" : state.tool
                    return row.contains { $0.1 == tool } ? tool : nil
                }, set: { if let tool = $0 { editor.chooseTool(tool) } })) {
                    ForEach(row, id: \.1) { label, value in Text(label).tag(Optional(value)) }
                }
                .pickerStyle(.segmented)
                .labelsHidden()
                .fixedSize()
            }
        }
    }

    @ViewBuilder private var toolOptions: some View {
        let state = editor.mapEditor
        switch state.tool {
        case "object":
            Button(state.templateName.isEmpty ? "Choose an object…" : state.templateName) { editor.send("placement.pick") }
                .accessibilityIdentifier("placement.template")
                .popover(isPresented: Binding(get: { state.picker },
                                              set: { if !$0 && editor.mapEditor.picker { editor.send("placement.cancel") } }),
                         arrowEdge: .top) {
                    TemplatePicker { name in editor.send(editorCommand("placement.template", name)) }
                }
            Picker("Owner", selection: Binding(get: { state.team }, set: { editor.send(editorCommand("placement.owner", $0)) })) {
                ForEach(editor.mapPlayers) { player in Text(player.label).tag(player.team) }
            }
            .frame(maxWidth: 200)
            .accessibilityIdentifier("placement.owner")
            .help("Placed objects belong to this player's default team")
            Stepper(value: Binding(get: { state.angle }, set: { editor.send("placement.angle\t\($0)") }),
                    in: -180...180, step: 15) {
                Text(String(format: "%.0f°", state.angle)).monospacedDigit().frame(width: 40, alignment: .trailing)
            }
            .help("Angle of placed objects")
            .accessibilityIdentifier("placement.angle")
        case "road", "bridge":
            let bridge = state.tool == "bridge"
            Picker(bridge ? "Bridge" : "Road", selection: Binding(get: { state.roadType }, set: {
                editor.send(editorCommand(bridge ? "placement.bridge" : "placement.road", $0))
            })) {
                ForEach(editor.roadTypes.filter { $0.bridge == bridge }) { type in Text(type.name).tag(type.name) }
            }
            .frame(maxWidth: 260)
            .accessibilityIdentifier("placement.road")
            Text(state.roadStart == nil ? "Right-click the start, then the end" : "Right-click the end, Esc cancels")
                .font(.caption).foregroundStyle(.secondary)
        case "polygon":
            PolygonTriggerHelpMark(term: "polygon_trigger", id: "polygon.help.tool")
            let draft = editor.polygonTriggerEditor.draft.count
            Text(draft == 0 ? "Right-click the points of a new polygon trigger"
                 : "\(draft) points: right-click the next, or the first one (Return) to close it; Esc cancels")
                .font(.caption).foregroundStyle(.secondary).lineLimit(1)
            Button("Close") { editor.send("polygon.close") }.disabled(draft < 3)
                .accessibilityIdentifier("placement.polygonClose")
        case "water":
            let water = editor.polygonTriggerEditor
            PolygonTriggerHelpMark(term: "water_tool", id: "water.help.tool")
            Picker("Water", selection: Binding(get: { water.waterMode }, set: { editor.send("water.mode\t" + $0) })) {
                Text("Area").tag("area")
                Text("Fill").tag("fill")
            }
            .pickerStyle(.segmented)
            .fixedSize()
            .accessibilityIdentifier("water.mode")
            if water.waterMode == "fill" { PolygonTriggerHelpMark(term: "water_fill", id: "water.help.fill") }
            Text("Height")
            CommitField(title: "Water height", value: "\(water.waterHeight)", identifier: "water.height") { height in
                editor.send(editorCommand("water.tool_height", height))
            }
            .frame(width: 60)
            PolygonTriggerHelpMark(term: "water_height", id: "water.help.height")
            if water.waterMode == "fill" {
                Text("Right-click ground under that height: the water area is traced where the water meets it")
                    .font(.caption).foregroundStyle(.secondary).lineLimit(1)
            } else {
                let draft = water.draft.count
                Text(draft == 0 ? "Right-click the points of a new water area"
                     : "\(draft) points: right-click the next, or the first one (Return) to close it; Esc cancels")
                    .font(.caption).foregroundStyle(.secondary).lineLimit(1)
                Button("Close") { editor.send("polygon.close") }.disabled(draft < 3)
                    .accessibilityIdentifier("water.close")
            }
        case "raise", "lower", "plateau", "smooth", "ramp":
            HeightToolOptions()
        case "paint", "fill", "eyedropper", "blend", "cliff_texture", "passability":
            TextureToolOptions()
        default:
            Text("Right-click places a waypoint linked from the selected one; right-click a waypoint to link it")
                .font(.caption).foregroundStyle(.secondary).lineLimit(1)
    }
    }

    private var actions: some View {
        HStack(spacing: 10) {
            Button { editor.send("map.undo") } label: { Image(systemName: "arrow.uturn.backward") }
                .disabled(editor.mapEdit.undoCount == 0).help("Undo (⌘Z)")
                .accessibilityIdentifier("placement.undo")
            Button { editor.send("map.redo") } label: { Image(systemName: "arrow.uturn.forward") }
                .disabled(editor.mapEdit.redoCount == 0).help("Redo (⇧⌘Z)")
                .accessibilityIdentifier("placement.redo")
            Button("Save As…") { editor.saveMapAs() }.help("Save the map with its edits and preview (⇧⌘S)")
                .accessibilityIdentifier("placement.saveAs")
            if editor.mapEdit.edited { Text("Edited").font(.caption).foregroundStyle(.orange) }
        }
        .fixedSize()
    }
}

/// The height tools' row of the placement bar: which tool (Raise, Lower, Plateau, Smooth, Ramp, WorldBuilder's
/// mound, dig, brush, feather and ramp tools), the brush (round or square, width and feather in world units)
/// and the tool's own setting, each with the core's "?" (editor_terms, subject "terrain"). Every change is a
/// terrain.* command; the core keeps the settings (map_editor) and rounds them like WorldBuilder.
struct HeightToolOptions: View {
    @Environment(EditorModel.self) private var editor

    private func help(_ term: String) -> String { editor.editorTerms[term]?.help ?? "" }

    private static func number(_ value: Double) -> String {
        value == value.rounded() ? String(Int(value)) : String(format: "%g", value)
    }

    var body: some View {
        let state = editor.mapEditor
        let heights = state.heights
        Picker("Height tool", selection: Binding(get: { state.tool }, set: { editor.chooseTool($0) })) {
            Text("Raise").tag("raise")
            Text("Lower").tag("lower")
            Text("Plateau").tag("plateau")
            Text("Smooth").tag("smooth")
            Text("Ramp").tag("ramp")
        }
        .pickerStyle(.segmented)
        .labelsHidden()
        .fixedSize()
        .accessibilityIdentifier("heights.tool")
        HelpMark(text: help(state.tool), id: "heights.help.tool")
        if state.tool == "ramp" {
            Text("Width")
            CommitField(title: "Ramp width", value: Self.number(heights.rampWidth), identifier: "heights.rampWidth") {
                editor.send(editorCommand("terrain.ramp_width", $0))
            }
            .frame(width: 50)
            HelpMark(text: help("ramp_width"), id: "heights.help.rampWidth")
        } else {
            Picker("Brush", selection: Binding(get: { heights.brushShape }, set: {
                editor.send("terrain.brush\t\($0)\t\(Self.number(heights.brushWidth))\t\(Self.number(heights.brushFeather))")
            })) {
                Text("Round").tag("round")
                Text("Square").tag("square")
            }
            .pickerStyle(.segmented)
            .labelsHidden()
            .fixedSize()
            .accessibilityIdentifier("heights.brushShape")
            Text("Width")
            CommitField(title: "Brush width", value: Self.number(heights.brushWidth), identifier: "heights.width") {
                editor.send("terrain.brush\t\(heights.brushShape)\t\($0)\t\(Self.number(heights.brushFeather))")
            }
            .frame(width: 45)
            HelpMark(text: help("brush"), id: "heights.help.brush")
            Text("Feather")
            CommitField(title: "Feather", value: Self.number(heights.brushFeather), identifier: "heights.feather") {
                editor.send("terrain.brush\t\(heights.brushShape)\t\(Self.number(heights.brushWidth))\t\($0)")
            }
            .frame(width: 45)
            HelpMark(text: help("feather"), id: "heights.help.feather")
            switch state.tool {
            case "raise", "lower":
                Text("Strength")
                CommitField(title: "Strength", value: Self.number(heights.strength), identifier: "heights.strength") {
                    editor.send(editorCommand("terrain.strength", $0))
                }
                .frame(width: 55)
                HelpMark(text: help("strength"), id: "heights.help.strength")
            case "plateau":
                Text("Height")
                CommitField(title: "Plateau height", value: Self.number(heights.target), identifier: "heights.target") {
                    editor.send(editorCommand("terrain.target", $0))
                }
                .frame(width: 60)
                HelpMark(text: help("target"), id: "heights.help.target")
            default:
                Text("Rate")
                CommitField(title: "Rate", value: "\(heights.smoothRate)", identifier: "heights.rate") {
                    editor.send("terrain.smoothing\t\($0)\t\(heights.smoothRadius)")
                }
                .frame(width: 35)
                Text("Radius")
                CommitField(title: "Radius", value: "\(heights.smoothRadius)", identifier: "heights.radius") {
                    editor.send("terrain.smoothing\t\(heights.smoothRate)\t\($0)")
                }
                .frame(width: 35)
                HelpMark(text: help("smoothing"), id: "heights.help.smoothing")
            }
        }
        HelpMark(text: help("passability"), id: "heights.help.passability")
    }
}

/// The placement bar's first row (PlacementToolRow in the Windows client), its subviews the tools, the
/// core's note and the actions. One line when the tools and the actions fit side by side, the note
/// between them getting what is left (cut in the middle); otherwise the actions go to a line of their
/// own under the tools, the note before them. It asks for no more width than it is offered, so the bar
/// never pushes the map's column wider than the window.
struct PlacementToolRowLayout: Layout {
    private let spacing: CGFloat = 10
    private let lineSpacing: CGFloat = 4

    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        let tools = subviews[0].sizeThatFits(.unspecified)
        let actions = subviews[2].sizeThatFits(.unspecified)
        let oneLine = tools.width + spacing + actions.width
        let width = proposal.width ?? oneLine
        if oneLine <= width {
            let note = subviews[1].sizeThatFits(ProposedViewSize(width: max(0, width - oneLine - spacing), height: nil))
            return CGSize(width: width, height: max(tools.height, actions.height, note.height))
        }
        let wrapped = subviews[0].sizeThatFits(ProposedViewSize(width: width, height: nil))
        let note = subviews[1].sizeThatFits(ProposedViewSize(width: max(0, width - actions.width - spacing), height: nil))
        return CGSize(width: width, height: wrapped.height + lineSpacing + max(actions.height, note.height))
    }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        let tools = subviews[0].sizeThatFits(.unspecified)
        let actions = subviews[2].sizeThatFits(.unspecified)
        let oneLine = tools.width + spacing + actions.width
        if oneLine <= bounds.width {
            subviews[0].place(at: CGPoint(x: bounds.minX, y: bounds.midY), anchor: .leading, proposal: ProposedViewSize(tools))
            subviews[2].place(at: CGPoint(x: bounds.maxX, y: bounds.midY), anchor: .trailing, proposal: ProposedViewSize(actions))
            subviews[1].place(at: CGPoint(x: bounds.maxX - actions.width - spacing, y: bounds.midY), anchor: .trailing,
                              proposal: ProposedViewSize(width: max(0, bounds.width - oneLine - spacing), height: nil))
            return
        }
        let wrapped = subviews[0].sizeThatFits(ProposedViewSize(width: bounds.width, height: nil))
        subviews[0].place(at: CGPoint(x: bounds.minX, y: bounds.minY), anchor: .topLeading,
                          proposal: ProposedViewSize(width: bounds.width, height: nil))
        let line = (bounds.minY + wrapped.height + lineSpacing + bounds.maxY) / 2
        subviews[2].place(at: CGPoint(x: bounds.maxX, y: line), anchor: .trailing, proposal: ProposedViewSize(actions))
        subviews[1].place(at: CGPoint(x: bounds.maxX - actions.width - spacing, y: line), anchor: .trailing,
                          proposal: ProposedViewSize(width: max(0, bounds.width - actions.width - spacing), height: nil))
    }
}

/// A searchable list of the object templates to place.
struct TemplatePicker: View {
    @Environment(EditorModel.self) private var editor
    @State private var search = ""
    let choose: (String) -> Void

    private var shown: [ObjectItem] {
        let all = editor.objects
        guard !search.isEmpty else { return all }
        return all.filter { $0.name.localizedCaseInsensitiveContains(search) || $0.side.localizedCaseInsensitiveContains(search) }
    }

    var body: some View {
        VStack(spacing: 6) {
            TextField("Name or side", text: $search).textFieldStyle(.roundedBorder)
                .accessibilityIdentifier("picker.search")
            List(shown) { item in
                Button { choose(item.name) } label: {
                    HStack {
                        Text(item.name)
                        Spacer()
                        Text(item.side).foregroundStyle(.secondary).font(.caption)
                    }
                    .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                .accessibilityIdentifier("picker.item." + item.name)
            }
            .frame(width: 340, height: 420)
        }
        .padding(8)
    }
}

/// A text field that sends its value when Return is pressed and shows the store's value otherwise.
/// Its title is only its accessibility label: the row it sits in (a LabeledContent) shows the label,
/// and a Form would draw the title again, squeezed next to the value ("Heigh t").
struct CommitField: View {
    let title: String
    let value: String
    let identifier: String
    let commit: (String) -> Void
    @State private var text = ""

    var body: some View {
        TextField(title, text: $text)
            .labelsHidden()
            .accessibilityLabel(title)
            .multilineTextAlignment(.trailing)
            .onAppear { text = value }
            .onChange(of: value) { _, fresh in text = fresh }
            .onSubmit { commit(text) }
            .accessibilityIdentifier(identifier)
    }
}

extension EditorModel {
    /// The sides the side pickers offer: the game's playable factions' sides, then the other sides the map's
    /// objects are for, each once.
    var sideChoices: [String] {
        var sides: [String] = []
        for side in factions.map(\.side) + mapScene.objects.map(\.side) where !side.isEmpty && !sides.contains(side) {
            sides.append(side)
        }
        return sides
    }
}

/// The selection: one object with every field, or several with what they share. Every change is
/// a selection.* command; the core applies it to all of them as one undo step.
struct MapObjectInspector: View {
    @Environment(EditorModel.self) private var editor

    var body: some View {
        let objects = editor.mapSelection.compactMap { id in editor.mapScene.objects.first { $0.id == id } }
        if let first = objects.first {
            SelectionForm(objects: objects, properties: editor.mapObjectProperties(of: first.id),
                          others: objects.dropFirst().map { editor.mapObjectProperties(of: $0.id) })
        } else {
            Text("No object selected").foregroundStyle(.secondary)
        }
    }
}

/// The inspector's form for the selected objects (the first one's properties, and the others').
private struct SelectionForm: View {
    @Environment(EditorModel.self) private var editor
    let objects: [MapObjectItem]
    let properties: [MapObjectProperty]
    let others: [[MapObjectProperty]]
    @State private var newKey = ""
    @State private var newType = "string"
    @State private var newValue = ""

    private static let flags: [(String, String)] = [
        ("objectEnabled", "Enabled"), ("objectIndestructible", "Indestructible"), ("objectUnsellable", "Unsellable"),
        ("objectPowered", "Powered"), ("objectTargetable", "Targetable"), ("objectRecruitableAI", "Recruitable by AI"),
    ]

    /// A property every selected object has with the same value.
    private func shared(_ key: String) -> MapObjectProperty? {
        guard let mine = properties.first(where: { $0.key == key }) else { return nil }
        return others.allSatisfy({ $0.contains(mine) }) ? mine : nil
    }

    private func set(_ key: String, _ type: String, _ value: String) {
        editor.send(editorCommand("selection.property", key, type, value))
    }

    var body: some View {
        let first = objects[0]
        let single = objects.count == 1
        Form {
            Section(single ? first.templateName : "\(objects.count) objects") {
                if single {
                    if first.start > 0 {
                        // A start waypoint: which start position it is, in its label's color.
                        LabeledContent("Start position") {
                            HStack(spacing: 6) {
                                Circle().fill(Self.color(first.color)).frame(width: 12, height: 12)
                                    .overlay(Circle().stroke(.black.opacity(0.6), lineWidth: 1))
                                Text("Start \(first.start)").font(.title3.bold())
                            }
                            .accessibilityElement(children: .combine)
                            .accessibilityIdentifier("inspector.start")
                        }
                        .help("Player_\(first.start)_Start: whoever starts at start position \(first.start) begins here "
                              + "and owns the objects of Start \(first.start)")
                    }
                    LabeledContent("Kind", value: first.start > 0 ? "waypoint, Start \(first.start)" : first.kind)
                    LabeledContent("Position", value: String(format: "%.1f, %.1f (ground + %.1f)", first.position.x,
                                                              first.position.y, first.height))
                    if let model = editor.mapModels.first(where: { $0.id == first.modelId }) {
                        LabeledContent("Model", value: model.ready ? model.name : "\(model.name) (\(model.message))")
                    }
                    if first.flags != 0 { LabeledContent("Flags", value: String(format: "0x%X", first.flags)) }
                }
                LabeledContent("Angle") {
                    HStack(spacing: 4) {
                        CommitField(title: "Angle", value: objects.allSatisfy { $0.angle == first.angle }
                                    ? Self.degrees(first.angle) : "", identifier: "inspector.angle") {
                            editor.send(editorCommand("selection.angle", $0.replacingOccurrences(of: ",", with: ".")))
                        }
                        .frame(width: 60)
                        Text("°")
                        Stepper("", onIncrement: { editor.send("edit.rotate\t15") },
                                onDecrement: { editor.send("edit.rotate\t-15") }).labelsHidden()
                            .accessibilityIdentifier("inspector.angleStep")
                    }
                }
                LabeledContent("Height") {
                    CommitField(title: "Height", value: objects.allSatisfy { $0.height == first.height }
                                ? String(format: "%.1f", first.height) : "", identifier: "inspector.height") {
                        editor.send(editorCommand("selection.height", $0.replacingOccurrences(of: ",", with: ".")))
                    }
                    .frame(width: 80)
                }
                Picker("Owner", selection: Binding(get: { objects.allSatisfy { $0.owner == first.owner } ? first.owner : "" },
                                                   set: { editor.send(editorCommand("selection.owner", $0)) })) {
                    if !objects.allSatisfy({ $0.owner == first.owner }) { Text("Several").tag("") }
                    ForEach(editor.mapPlayers) { player in Text(player.label).tag(player.team) }
                    if !first.owner.isEmpty && !editor.mapPlayers.contains(where: { $0.team == first.owner }) {
                        Text(first.owner).tag(first.owner)
                    }
                }
                .accessibilityIdentifier("inspector.owner")
                // objectForSide: an object of a start position is made in the game only for a player of that side.
                Picker("For side", selection: Binding(get: { objects.allSatisfy { $0.side == first.side } ? first.side : Self.severalSides },
                                                      set: { side in
                                                          if side.isEmpty {
                                                              editor.send(editorCommand("selection.unset", "objectForSide"))
                                                          } else if side != Self.severalSides {
                                                              set("objectForSide", "string", side)
                                                          }
                                                      })) {
                    if !objects.allSatisfy({ $0.side == first.side }) { Text("Several").tag(Self.severalSides) }
                    Text("Every side").tag("")
                    ForEach(editor.sideChoices, id: \.self) { side in Text(side).tag(side) }
                }
                .accessibilityIdentifier("inspector.forSide")
                .help("An object of a start position is made in the game only when the player who starts there is of "
                      + "this side; Every side: always")
                LabeledContent("Name") {
                    CommitField(title: "Name", value: shared("objectName")?.value ?? "", identifier: "inspector.name") {
                        set("objectName", shared("objectName")?.type == "unicode" ? "unicode" : "string", $0)
                    }
                }
                LabeledContent("Script") {
                    CommitField(title: "Script", value: shared("objectScriptAttachment")?.value ?? "",
                                identifier: "inspector.script") { set("objectScriptAttachment", "string", $0) }
                }
                LabeledContent("Health %") {
                    CommitField(title: "Health", value: shared("objectInitialHealth")?.value ?? "",
                                identifier: "inspector.health") { set("objectInitialHealth", "int", $0) }
                    .frame(width: 60)
                }
                ForEach(Self.flags, id: \.0) { key, label in
                    Toggle(label, isOn: Binding(get: { shared(key)?.value == "true" },
                                                set: { set(key, "bool", $0 ? "true" : "false") }))
                        .accessibilityIdentifier("inspector.flag." + key)
                }
                HStack {
                    if objects.count == 2 && objects.allSatisfy({ $0.kind == "waypoint" }) {
                        Button("Link Waypoints") { editor.send("waypoint.link") }
                            .accessibilityIdentifier("inspector.link")
                    }
                    Button("Delete", role: .destructive) { editor.send("edit.delete") }
                        .accessibilityIdentifier("inspector.delete")
                }
            }
            Section(single ? "Properties" : "Properties of \(first.templateName)") {
                ForEach(properties, id: \.self) { property in
                    LabeledContent(property.key) {
                        HStack(spacing: 4) {
                            CommitField(title: property.type, value: property.value,
                                        identifier: "inspector.property." + property.key) {
                                set(property.key, property.type, $0)
                            }
                            .help(property.type)
                            Button { editor.send(editorCommand("selection.unset", property.key)) } label: {
                                Image(systemName: "minus.circle")
                            }
                            .buttonStyle(.borderless).help("Remove \(property.key)")
                            .accessibilityIdentifier("inspector.remove." + property.key)
                        }
                    }
                }
                HStack(spacing: 4) {
                    TextField("key", text: $newKey).frame(width: 110).accessibilityIdentifier("inspector.newKey")
                    Picker("", selection: $newType) {
                        ForEach(["string", "int", "real", "bool", "unicode"], id: \.self) { Text($0).tag($0) }
                    }
                    .labelsHidden().frame(width: 80)
                    .accessibilityIdentifier("inspector.newType")
                    TextField("value", text: $newValue).accessibilityIdentifier("inspector.newValue")
                    Button("Add") {
                        set(newKey, newType, newValue)
                        newKey = ""
                        newValue = ""
                    }
                    .disabled(newKey.isEmpty)
                    .accessibilityIdentifier("inspector.add")
                }
            }
        }
        .formStyle(.grouped)
    }

    /// The "For side" picker's tag when the selected objects are for different sides.
    private static let severalSides = "\u{1}several"

    private static func degrees(_ radians: Float) -> String { String(format: "%.1f", radians * 180 / .pi) }
    static func color(_ rgb: UInt32) -> Color {
        Color(.sRGB, red: Double((rgb >> 16) & 0xFF) / 255, green: Double((rgb >> 8) & 0xFF) / 255,
              blue: Double(rgb & 0xFF) / 255)
    }
}

/// Map list on the left, the map on the right.
struct MapBrowser: View {
    @Environment(EditorModel.self) private var editor
    @State private var search = ""
    @State private var selection: MapListItem.ID?

    private var shown: [MapListItem] {
        editor.maps.filter { search.isEmpty || $0.name.localizedCaseInsensitiveContains(search) }
    }

    var body: some View {
        NavigationSplitView {
            List(shown, selection: $selection) { item in
                VStack(alignment: .leading) {
                    Text(item.name)
                    Text(item.source).font(.caption2).foregroundStyle(.secondary).lineLimit(1).truncationMode(.middle)
                }
                .tag(item.id)
                .accessibilityIdentifier("maps.item." + item.name)
            }
            .safeAreaInset(edge: .top) {
                // Why END's official maps are missing (no END.app beside the editor or in /Applications).
                if !editor.status.endMapsNote.isEmpty {
                    Text(editor.status.endMapsNote).font(.caption).foregroundStyle(.orange)
                        .frame(maxWidth: .infinity, alignment: .leading).padding(.horizontal, 8)
                        .accessibilityIdentifier("maps.endMapsNote")
                }
            }
            .searchable(text: $search, placement: .sidebar, prompt: "Map name")
            .navigationSplitViewColumnWidth(min: 200, ideal: 260)
            .onChange(of: selection) { _, id in
                if let item = editor.maps.first(where: { $0.id == id }) { editor.openMap(item.path) }
            }
        } detail: {
            MapScreen()
        }
    }
}
