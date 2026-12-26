// Map view: draws the open map from the core's map_* tables with Metal. The core already built
// the terrain mesh (atlas coordinates and blend weights per corner), the water polygons and the
// models in their bind pose, so the renderer uploads and instances them.
import AppKit
import MetalKit
import simd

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
