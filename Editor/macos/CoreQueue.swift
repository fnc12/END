// The core's own thread. Every call of the core's C ABI runs on one serial queue: the core is not
// thread safe, and its work (a map written into the store a slice per update, a model read from
// the archives, the first one with animations indexing every animation file) must not stop the
// UI. The store is read there too, with a connection of its own, and only what changed goes to
// the main thread (EditorModel.apply).
import Foundation

/// A command line for the core (editor_core_c.h): its name and arguments, tab separated, each
/// argument escaped the way the core reads it once (a line break \n, a tab \t, a backslash \\;
/// "\r\n" is one line break). Every command with text from the user or a path goes through it.
func editorCommand(_ name: String, _ arguments: String...) -> String {
    editorCommand(name, arguments)
}

func editorCommand(_ name: String, _ arguments: [String]) -> String {
    ([name] + arguments.map(escapedArgument)).joined(separator: "\t")
}

/// One argument of a command, escaped (see editorCommand).
func escapedArgument(_ text: String) -> String {
    var escaped = ""
    escaped.reserveCapacity(text.utf8.count)
    // Swift treats "\r\n" as one Character.
    for character in text {
        switch character {
        case "\\": escaped += "\\\\"
        case "\t": escaped += "\\t"
        case "\n", "\r", "\r\n": escaped += "\\n"
        default: escaped.append(character)
        }
    }
    return escaped
}

/// What a read of the store found changed since the read before (nil: unchanged).
struct StoreChanges {
    struct GameData {
        var objects: [ObjectItem], warnings: [String], maps: [MapListItem], roadTypes: [RoadTypeItem]
        var factions: [FactionItem], playerColors: [PlayerColorItem]
        var newMapDefaults: NewMapDefaults, terrainTextures: TerrainTexturePalette
        /// The "?" help of the terms (editor_terms): the New Map sheet needs them before any map is open.
        var editorTerms: [String: EditorTerm]
    }
    /// Another map row revision: another map (or none), loading, ready or failed.
    struct OpenedMap {
        var state: String, message: String, progress: Double, modelCount: Int
        var scene: MapScene, warnings: [String], edit: MapEditState, players: [MapPlayer]
        var scripts: MapScripts
    }
    struct MapObjects { var objects: [MapObjectItem], links: [MapLink], revision: Int64 }
    /// The polygon triggers and the water areas, when an edit, undo or redo changed them.
    struct PolygonTriggers { var polygonTriggers: [MapPolygonTrigger], water: [(vertices: Data, indices: Data)], revision: Int64 }
    /// The ground, when an edit, undo or redo changed it: the heights and the chunks built again.
    struct Terrain { var heights: Data, chunks: [(id: Int64, chunk: TerrainChunk, revision: Int64)], revision: Int64 }
    /// The terrain texture made again (the map row's atlas_revision grew): the map's texture classes changed.
    struct TerrainAtlas {
        var atlas: PreviewTexture?
        var revision: Int64
    }
    /// Models loaded since the read before, with their new textures.
    struct MapModels { var count: Int, loaded: Int, textures: [String: PreviewTexture], models: [MapModelData] }
    struct Editor {
        var state: MapEditorState, gesture: MapGesture, selection: [Int64]?, saveConflict: String
        var polygons: PolygonTriggerEditorState
    }
    /// The preview's model row; `preview` and `animations` when they changed.
    struct Model { var name: String, state: String, message: String, preview: PreviewModel?, animations: [String]? }

    var status: CoreStatus?
    var game: GameData?
    /// Objects, command sets, buttons and the map's layer (a game opened, or the layer changed).
    var objectsData: ObjectsData?
    var maps: [MapListItem]?  // only the list changed
    var mapPath = ""  // the map row's path: what the map changes below belong to
    var map: OpenedMap?
    var mapProgress: (progress: Double, message: String)?  // while it loads, without a new revision
    var mapEdit: MapEditState?
    var mapObjects: MapObjects?
    var polygonTriggers: PolygonTriggers?
    var terrain: Terrain?
    var terrainAtlas: TerrainAtlas?
    /// The Terrain.ini types again, once the core read their swatches (status.texture_swatch_revision).
    var terrainTextures: TerrainTexturePalette?
    /// The open map's use of the terrain texture, when map_texture_usage's revision changed.
    var textureUsage: TextureUsage?
    var polygonTriggerTerms: [String: PolygonTriggerTerm]?
    var mapModels: MapModels?
    var editor: Editor?
    var play: PlayState?
    /// The open map's triggers, when their tables changed (or an Apply was answered).
    var triggers: MapTriggers?
    /// The open map's properties and strings, when they changed; the editor's "?" terms once.
    var mapProperties: MapPropertiesData?
    var editorTerms: [String: EditorTerm]?
    var model: Model?

    var isEmpty: Bool {
        status == nil && game == nil && objectsData == nil && maps == nil && map == nil && mapProgress == nil && mapEdit == nil
            && mapObjects == nil && mapModels == nil && editor == nil && play == nil && model == nil && triggers == nil
            && polygonTriggers == nil && polygonTriggerTerms == nil && mapProperties == nil && editorTerms == nil
            && terrain == nil && terrainAtlas == nil && terrainTextures == nil && textureUsage == nil
    }
}

final class CoreQueue: @unchecked Sendable {
    private let queue = DispatchQueue(label: "studio.fnc.end-editor.core", qos: .userInitiated)
    /// Called on the queue with each read's changes (EditorModel hops to the main thread).
    private let publish: (StoreChanges) -> Void
    // Everything below is used on the queue only.
    private let reader: StoreReader
    private var continuing = false  // an update of queued work is queued
    private var lastRead: UInt64 = 0
    private var status = CoreStatus()
    private var textureSwatchRevision: Int64 = -1
    private var mapRevision: Int64 = -1, mapModelRevision: Int64 = -1
    private var lastMapTexture: Int64 = 0, lastMapModel: Int64 = 0
    private var mapEdit = MapEditState()
    private var mapProgress = -1.0, mapProgressMessage = ""
    private var triggerMarks: (Int64, Int64) = (-2, -2)
    private var propertiesRevision: Int64 = -2
    private var textureUsageRevision: Int64 = -2
    private var editorRevision: Int64 = -1, selectionRevision: Int64 = -1
    private var playRevision: Int64 = -1
    private var modelRevision: Int64 = -1
    private var geometryRequested = false
    private var preview = PreviewModel()

    /// Store reads while work is queued: at most one per this many nanoseconds (each slice of
    /// loading is not worth a UI update of its own).
    private static let readInterval: UInt64 = 100_000_000

    init(reader: StoreReader, publish: @escaping (StoreChanges) -> Void) {
        self.reader = reader
        self.publish = publish
    }

    /// Sends a command; `done` gets end_editor_send's result on the main thread, after the store read
    /// that follows the command's work (so what it changed is already in the model).
    func send(_ command: String, done: (@MainActor (String) -> Void)? = nil) {
        queue.async { [self] in
            let result = String(cString: end_editor_send(command))
            if result.isEmpty && command.hasPrefix("model.open\t") { geometryRequested = true }
            if !result.isEmpty { NSLog("END Editor: \(command.split(separator: "\t").first ?? ""): \(result)") }
            tick(forceRead: true)
            if let done { DispatchQueue.main.async { done(result) } }
        }
    }

    /// While the core's agent server is on (END_EDITOR_AGENT), the queue also ticks the core itself
    /// every 20 ms: the server is served inside end_editor_update(), and the main thread's 100 ms
    /// timer stops while AppKit tracks a menu or a resize and is slowed down by App Nap when the
    /// window is hidden. An idle tick is one update (a poll of the server's sockets); work an
    /// agent queued goes on update after update like the client's own.
    private var agentTimer: DispatchSourceTimer?
    private var agentActivity: NSObjectProtocol?

    func startAgentTicks() {
        queue.async { [self] in
            guard end_editor_agent_port() > 0, agentTimer == nil else { return }
            NSLog("END Editor: agent server on http://127.0.0.1:\(end_editor_agent_port())")
            agentActivity = ProcessInfo.processInfo.beginActivity(
                options: .userInitiatedAllowingIdleSystemSleep, reason: "END Editor agent server")
            let timer = DispatchSource.makeTimerSource(queue: queue)
            timer.schedule(deadline: .now(), repeating: .milliseconds(20), leeway: .milliseconds(5))
            timer.setEventHandler { [self] in
                guard !continuing else { return }
                end_editor_update()
                if end_editor_pending_work() > 0 { tick(forceRead: false) }
            }
            timer.resume()
            agentTimer = timer
        }
    }

    /// The client's tick (every 100 ms): the core's update and a store read, unless queued work
    /// already runs update after update.
    func poll() {
        queue.async { [self] in
            if !continuing { tick(forceRead: false) }
        }
    }

    private func tick(forceRead: Bool) {
        end_editor_update()
        let more = end_editor_pending_work() > 0
        let now = DispatchTime.now().uptimeNanoseconds
        if forceRead || !more || now &- lastRead >= Self.readInterval {
            lastRead = now
            let changes = read()
            if !changes.isEmpty { publish(changes) }
        }
        // Queued work goes on at once; commands sent meanwhile are queued between its updates.
        if more && !continuing {
            continuing = true
            queue.async { [self] in
                continuing = false
                tick(forceRead: false)
            }
        }
    }

    private func read() -> StoreChanges {
        var changes = StoreChanges()
        if let fresh = reader.status() {
            if fresh.objectsRevision != status.objectsRevision || (fresh.revision != status.revision
                && (fresh.state == "ready" || fresh.state == "error")) {
                changes.objectsData = reader.objectsData()
            }
            if fresh.revision == status.revision && fresh.objectsRevision != status.objectsRevision
                && fresh.mapListRevision == status.mapListRevision {
                status = fresh  // only the objects changed
            } else if fresh.revision == status.revision && fresh.mapListRevision != status.mapListRevision {
                status = fresh
                changes.status = fresh
                changes.maps = reader.maps()  // only the list changed (a map saved into the user Maps folder)
            } else if fresh.revision != status.revision {
                status = fresh
                changes.status = fresh
                if fresh.state == "ready" || fresh.state == "error" {
                    changes.game = .init(objects: reader.objects(), warnings: reader.warnings(), maps: reader.maps(),
                                         roadTypes: reader.roadTypes(), factions: reader.factions(),
                                         playerColors: reader.playerColors(),
                                         newMapDefaults: reader.newMapDefaults() ?? NewMapDefaults(),
                                         terrainTextures: reader.terrainTextures(),
                                         editorTerms: reader.editorTerms())
                    preview = PreviewModel()
                }
            }
        }
        if let fresh = reader.status(), fresh.textureSwatchRevision != textureSwatchRevision {
            textureSwatchRevision = fresh.textureSwatchRevision
            if changes.game == nil && (fresh.state == "ready" || fresh.state == "error") {
                changes.terrainTextures = reader.terrainTextures()
            }
        }
        readMap(&changes)
        if let (state, gesture) = reader.mapEditor(), state.revision != editorRevision {
            editorRevision = state.revision
            var selection: [Int64]?
            if state.selectionRevision != selectionRevision {
                selectionRevision = state.selectionRevision
                selection = reader.mapSelection()
            }
            changes.editor = .init(state: state, gesture: gesture, selection: selection, saveConflict: reader.saveConflict(),
                                   polygons: reader.polygonTriggerEditor())
        }
        if let fresh = reader.play(), fresh.revision != playRevision {
            playRevision = fresh.revision
            changes.play = fresh
        }
        if let header = reader.modelHeader(), header.revision != modelRevision {
            modelRevision = header.revision
            var model = StoreChanges.Model(name: header.name, state: header.state, message: header.message,
                                           preview: nil, animations: nil)
            if header.state == "ready" {
                // Same model, new animation: keep the geometry. model.open brings new parts;
                // model.animation only a new pose.
                let geometryChanged = geometryRequested || preview.parts.isEmpty
                geometryRequested = false
                preview = reader.previewModel(withGeometry: geometryChanged, keepingGeometryOf: preview)
                model.preview = preview
                if geometryChanged { model.animations = reader.animationNames() }
            } else if header.state == "error" || header.state == "idle" {
                preview = PreviewModel()
                model.preview = preview
                model.animations = []
            }
            changes.model = model
        }
        return changes
    }

    /// A new map (its scene once ready), the progress while it loads, edits, more of its models.
    private func readMap(_ changes: inout StoreChanges) {
        guard let header = reader.mapHeader() else { return }
        changes.mapPath = header.path
        if header.revision != mapRevision {
            mapRevision = header.revision
            mapModelRevision = -1
            lastMapTexture = 0
            lastMapModel = 0
            mapEdit = header.edit
            mapProgress = header.progress
            mapProgressMessage = header.message
            let ready = header.state == "ready"
            var scene = ready ? reader.mapScene() : MapScene()
            scene.objectsRevision = header.edit.objectRevision
            scene.polygonRevision = header.edit.polygonRevision
            if ready {
                changes.polygonTriggerTerms = reader.polygonTriggerTerms()
                changes.editorTerms = reader.editorTerms()
            }
            changes.map = .init(state: header.state, message: header.message, progress: header.progress,
                                modelCount: header.modelCount, scene: scene, warnings: ready ? reader.mapWarnings() : [],
                                edit: header.edit, players: ready ? reader.mapPlayers() : [],
                                scripts: ready ? reader.mapScripts() : MapScripts())
        } else if header.state == "loading" && (header.progress != mapProgress || header.message != mapProgressMessage) {
            mapProgress = header.progress
            mapProgressMessage = header.message
            changes.mapProgress = (header.progress, header.message)
        }
        if header.edit != mapEdit {
            let objectsChanged = header.edit.objectRevision != mapEdit.objectRevision
            let polygonsChanged = header.edit.polygonRevision != mapEdit.polygonRevision
            if header.edit.terrainRevision != mapEdit.terrainRevision && header.state == "ready" {
                let fresh = reader.terrainChanges(after: mapEdit.terrainRevision)
                changes.terrain = .init(heights: fresh.heights, chunks: fresh.chunks, revision: header.edit.terrainRevision)
            }
            if header.edit.atlasRevision != mapEdit.atlasRevision && header.state == "ready" {
                changes.terrainAtlas = .init(atlas: reader.terrainAtlas(), revision: header.edit.atlasRevision)
            }
            if polygonsChanged && header.state == "ready" {
                changes.polygonTriggers = .init(polygonTriggers: reader.mapPolygonTriggers(), water: reader.mapWater(),
                                                revision: header.edit.polygonRevision)
            }
            mapEdit = header.edit
            changes.mapEdit = header.edit
            if objectsChanged && header.state == "ready" {
                changes.mapObjects = .init(objects: reader.mapObjects(), links: reader.mapLinks(),
                                           revision: header.edit.objectRevision)
            }
        }
        let properties = reader.propertiesRevision()
        if properties != propertiesRevision {
            propertiesRevision = properties
            changes.mapProperties = header.state == "ready" ? reader.mapProperties() : MapPropertiesData()
        }
        let usage = reader.textureUsageRevision()
        if usage != textureUsageRevision {
            textureUsageRevision = usage
            changes.textureUsage = reader.textureUsage()
        }
        let marks = reader.triggerMarks()
        if marks != triggerMarks {
            triggerMarks = marks
            changes.triggers = header.state == "ready" ? reader.mapTriggers() : MapTriggers()
        }
        if header.state == "ready" && header.modelRevision != mapModelRevision {
            mapModelRevision = header.modelRevision
            let (last, textures) = reader.mapModelTextures(after: lastMapTexture)
            lastMapTexture = last
            let fresh = reader.mapModels(after: lastMapModel)
            if let id = fresh.last?.id { lastMapModel = id }
            changes.mapModels = .init(count: header.modelCount, loaded: header.modelsLoaded, textures: textures, models: fresh)
        }
    }
}
