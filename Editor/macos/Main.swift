// END Editor for macOS: a thin SwiftUI client of the C++ editor core (Editor/core).
// Commands go to the core through end_editor_send(); everything the UI shows is read from the
// core's SQLite store with the client's own read-only connection.
import AppKit
import Observation
import SwiftUI
import UniformTypeIdentifiers

struct ObjectItem: Identifiable, Hashable {
    /// The template name: a row keeps its selection when the map's layer rewrites it.
    var id: String { name }
    let name: String
    let definition: String
    let parent: String
    let side: String
    let editorSorting: String
    let buildable: String
    let model: String
    let muzzleFlashes: String
    let hiddenSubObjects: String
    let kindOf: String
    let sourceFile: String
    let line: Int
    // With a map open, what the map makes of it: layer "copy", "override", "map" ("" the game's).
    var layer = ""
    var displayName = ""
    var displayText = ""  // the name the game shows
    var commandSet = ""
    var buildCost = 0
    var buildTime = 0.0
    var scale: Float = 1
    var tint = SIMD3<Float>(repeating: 1)
    var maxHealth = 0.0
    var armor = ""
    /// With a map open, what it changes (shown in purple): fields (display_name, scale, tint,
    /// build_cost, build_time, max_health, armor, command_set) and command set slots.
    var mapChanged: Set<String> = []
    var changedSlots: Set<Int> = []
    /// Its weapons (PRIMARY, SECONDARY, TERTIARY; "" empty) and their PrimaryDamage (nil none).
    var weapons: [String] = ["", "", ""]
    var damages: [Double?] = [nil, nil, nil]

    func changed(_ field: String) -> Bool { mapChanged.contains(field) }
}

struct CoreStatus: Equatable {
    var state = "idle"
    var message = ""
    var gameDir = ""
    var objectCount: Int64 = 0
    var revision: Int64 = -1
    var mapListRevision: Int64 = 0
    var objectsRevision: Int64 = 0
    var textureSwatchRevision: Int64 = 0  // grows when the palette's swatches (terrain_textures) were all read
    var endMapsNote = ""  // why the map list has none of END's official maps, "" when it has them
}

/// Read side of the core's store.
final class StoreReader {
    private var db: OpaquePointer?

    init?(path: String) {
        Self.checkPinnedSqlite()
        guard sqlite3_open_v2(path, &db, SQLITE_OPEN_READONLY, nil) == SQLITE_OK else { return nil }
    }

    /// The client reads with the core's own SQLite (one static library in the app, cmake/sqlite.cmake):
    /// refuse to run on any other, such as the system's.
    static func checkPinnedSqlite() {
        let linked = String(cString: sqlite3_libversion())
        let pinned = String(cString: end_editor_sqlite_version())
        guard linked == pinned, sqlite3_libversion_number() == SQLITE_VERSION_NUMBER,
              sqlite3_compileoption_used("OMIT_LOAD_EXTENSION") == 1 else {
            fatalError("END Editor: SQLite \(linked) is linked, the pinned build is \(pinned) (cmake/sqlite.cmake)")
        }
    }

    deinit { sqlite3_close(db) }

    func rows(_ sql: String, _ read: (OpaquePointer) -> Void) {
        var statement: OpaquePointer?
        guard sqlite3_prepare_v2(db, sql, -1, &statement, nil) == SQLITE_OK, let statement else { return }
        defer { sqlite3_finalize(statement) }
        while sqlite3_step(statement) == SQLITE_ROW { read(statement) }
    }

    static func text(_ s: OpaquePointer, _ i: Int32) -> String {
        guard let c = sqlite3_column_text(s, i) else { return "" }
        return String(cString: c)
    }

    func status() -> CoreStatus? {
        var result: CoreStatus?
        rows("""
            SELECT state, message, game_dir, object_count, revision, map_list_revision, objects_revision,
                   texture_swatch_revision, end_maps_note FROM status WHERE id = 1
            """) { s in
            result = CoreStatus(state: Self.text(s, 0), message: Self.text(s, 1), gameDir: Self.text(s, 2),
                                objectCount: sqlite3_column_int64(s, 3), revision: sqlite3_column_int64(s, 4),
                                mapListRevision: sqlite3_column_int64(s, 5), objectsRevision: sqlite3_column_int64(s, 6),
                                textureSwatchRevision: sqlite3_column_int64(s, 7), endMapsNote: Self.text(s, 8))
        }
        return result
    }

    func objects() -> [ObjectItem] {
        var result: [ObjectItem] = []
        rows("""
            SELECT id, name, definition, parent, side, editor_sorting, buildable, model, kind_of, source_file, line,
                   muzzle_flashes, hidden_sub_objects, layer, display_name, display_text, command_set, build_cost,
                   build_time, scale, tint_r, tint_g, tint_b, max_health, armor, map_changed, changed_slots,
                   weapon_primary, weapon_secondary, weapon_tertiary, damage_primary, damage_secondary, damage_tertiary
            FROM objects ORDER BY name COLLATE NOCASE
            """) { s in
            result.append(ObjectItem(name: Self.text(s, 1), definition: Self.text(s, 2),
                                     parent: Self.text(s, 3), side: Self.text(s, 4), editorSorting: Self.text(s, 5),
                                     buildable: Self.text(s, 6), model: Self.text(s, 7),
                                     muzzleFlashes: Self.text(s, 11), hiddenSubObjects: Self.text(s, 12),
                                     kindOf: Self.text(s, 8),
                                     sourceFile: Self.text(s, 9), line: Int(sqlite3_column_int(s, 10)),
                                     layer: Self.text(s, 13), displayName: Self.text(s, 14), displayText: Self.text(s, 15),
                                     commandSet: Self.text(s, 16), buildCost: Int(sqlite3_column_int(s, 17)),
                                     buildTime: sqlite3_column_double(s, 18), scale: Float(sqlite3_column_double(s, 19)),
                                     tint: SIMD3(Float(sqlite3_column_double(s, 20)), Float(sqlite3_column_double(s, 21)),
                                                 Float(sqlite3_column_double(s, 22))),
                                     maxHealth: sqlite3_column_double(s, 23), armor: Self.text(s, 24),
                                     mapChanged: Set(Self.text(s, 25).split(separator: " ").map(String.init)),
                                     changedSlots: Set(Self.text(s, 26).split(separator: " ").compactMap { Int($0) }),
                                     weapons: [Self.text(s, 27), Self.text(s, 28), Self.text(s, 29)],
                                     damages: (30...32).map { i in
                                         let value = sqlite3_column_double(s, Int32(i))
                                         return value < 0 ? nil : value
                                     }))
        }
        return result
    }

    static func blob(_ s: OpaquePointer, _ i: Int32) -> Data {
        let count = Int(sqlite3_column_bytes(s, i))
        guard count > 0, let bytes = sqlite3_column_blob(s, i) else { return Data() }
        return Data(bytes: bytes, count: count)
    }

    /// The model row without the geometry: (name, state, message, revision).
    func modelHeader() -> (name: String, state: String, message: String, revision: Int64)? {
        var result: (String, String, String, Int64)?
        rows("SELECT name, state, message, revision FROM model WHERE id = 1") { s in
            result = (Self.text(s, 0), Self.text(s, 1), Self.text(s, 2), sqlite3_column_int64(s, 3))
        }
        return result
    }

    /// The model with its pose; parts and textures only when `withGeometry`.
    func previewModel(withGeometry: Bool, keepingGeometryOf previous: PreviewModel) -> PreviewModel {
        var model = previous
        rows("""
            SELECT name, revision, bone_count, animation, frame_count, frame_rate, pose, visible,
                   min_x, min_y, min_z, max_x, max_y, max_z FROM model WHERE id = 1
            """) { s in
            model.name = Self.text(s, 0)
            model.revision = sqlite3_column_int64(s, 1)
            model.boneCount = Int(sqlite3_column_int(s, 2))
            model.animation = Self.text(s, 3)
            model.frameCount = max(Int(sqlite3_column_int(s, 4)), 1)
            model.frameRate = Int(sqlite3_column_int(s, 5))
            model.pose = Self.blob(s, 6)
            model.visible = Self.blob(s, 7)
            model.boundsMin = SIMD3(Float(sqlite3_column_double(s, 8)), Float(sqlite3_column_double(s, 9)),
                                    Float(sqlite3_column_double(s, 10)))
            model.boundsMax = SIMD3(Float(sqlite3_column_double(s, 11)), Float(sqlite3_column_double(s, 12)),
                                    Float(sqlite3_column_double(s, 13)))
        }
        guard withGeometry else { return model }
        model.parts = []
        rows("""
            SELECT mesh, texture, bone, skinned, hidden, blend, house_color, vertices, indices
            FROM model_parts ORDER BY id
            """) { s in
            model.parts.append(PreviewPart(mesh: Self.text(s, 0), texture: Self.text(s, 1),
                                           bone: Int(sqlite3_column_int(s, 2)), skinned: sqlite3_column_int(s, 3) != 0,
                                           hidden: sqlite3_column_int(s, 4) != 0, blend: Int(sqlite3_column_int(s, 5)),
                                           houseColor: Int(sqlite3_column_int(s, 6)),
                                           vertices: Self.blob(s, 7), indices: Self.blob(s, 8)))
        }
        model.textures = [:]
        rows("SELECT name, width, height, rgba FROM model_textures") { s in
            model.textures[Self.text(s, 0)] = PreviewTexture(width: Int(sqlite3_column_int(s, 1)),
                                                              height: Int(sqlite3_column_int(s, 2)),
                                                              rgba: Self.blob(s, 3))
        }
        model.geometryKey = "\(model.name)#\(model.revision)"
        return model
    }

    func animationNames() -> [String] {
        var result: [String] = []
        rows("SELECT name FROM model_animations ORDER BY name") { s in result.append(Self.text(s, 0)) }
        return result
    }

    func warnings() -> [String] {
        var result: [String] = []
        rows("SELECT text FROM warnings ORDER BY id") { s in result.append(Self.text(s, 0)) }
        return result
    }

    // MARK: Map

    func maps() -> [MapListItem] {
        var result: [MapListItem] = []
        rows("SELECT id, path, name, source FROM maps ORDER BY name COLLATE NOCASE") { s in
            result.append(MapListItem(id: sqlite3_column_int64(s, 0), path: Self.text(s, 1), name: Self.text(s, 2),
                                      source: Self.text(s, 3)))
        }
        return result
    }

    struct MapHeader {
        var path = "", name = "", state = "", message = ""
        var progress = 0.0  // while loading (with the message), 0...1
        var revision: Int64 = -1, modelRevision: Int64 = -1
        var modelsLoaded = 0, modelCount = 0
        var edit = MapEditState()
    }

    func mapHeader() -> MapHeader? {
        var result: MapHeader?
        rows("""
            SELECT path, name, state, message, revision, model_revision, models_loaded, model_count,
                   object_revision, undo_count, redo_count, edited, last_object, edit_message, saved_path, progress,
                   polygon_revision, terrain_revision, atlas_revision, save_name
            FROM map WHERE id = 1
            """) { s in
            result = MapHeader(path: Self.text(s, 0), name: Self.text(s, 1), state: Self.text(s, 2), message: Self.text(s, 3),
                               progress: sqlite3_column_double(s, 15),
                               revision: sqlite3_column_int64(s, 4), modelRevision: sqlite3_column_int64(s, 5),
                               modelsLoaded: Int(sqlite3_column_int(s, 6)), modelCount: Int(sqlite3_column_int(s, 7)),
                               edit: MapEditState(objectRevision: sqlite3_column_int64(s, 8),
                                                  undoCount: Int(sqlite3_column_int(s, 9)),
                                                  redoCount: Int(sqlite3_column_int(s, 10)),
                                                  edited: sqlite3_column_int(s, 11) != 0,
                                                  lastObject: sqlite3_column_int64(s, 12),
                                                  message: Self.text(s, 13), savedPath: Self.text(s, 14),
                                                  polygonRevision: sqlite3_column_int64(s, 16),
                                                  terrainRevision: sqlite3_column_int64(s, 17),
                                                  atlasRevision: sqlite3_column_int64(s, 18),
                                                  saveName: Self.text(s, 19)))
        }
        return result
    }

    /// The ground after an edit: the heights and the terrain chunks built again after `revision`.
    func terrainChanges(after revision: Int64) -> (heights: Data, chunks: [(id: Int64, chunk: TerrainChunk, revision: Int64)]) {
        var heights = Data()
        rows("SELECT heights FROM map WHERE id = 1") { s in heights = Self.blob(s, 0) }
        var chunks: [(id: Int64, chunk: TerrainChunk, revision: Int64)] = []
        rows("""
            SELECT id, vertices, indices, revision, impassable_indices FROM map_terrain WHERE revision > \(revision)
            ORDER BY id
            """) { s in
            chunks.append((sqlite3_column_int64(s, 0),
                           TerrainChunk(vertices: Self.blob(s, 1), indices: Self.blob(s, 2), impassable: Self.blob(s, 4)),
                           sqlite3_column_int64(s, 3)))
        }
        return (heights, chunks)
    }

    /// The terrain texture (map_textures "terrain"), made again when the map's texture classes changed.
    func terrainAtlas() -> PreviewTexture? {
        var result: PreviewTexture?
        rows("SELECT width, height, rgba FROM map_textures WHERE name = 'terrain'") { s in
            result = PreviewTexture(width: Int(sqlite3_column_int(s, 0)), height: Int(sqlite3_column_int(s, 1)),
                                    rgba: Self.blob(s, 2))
        }
        return result
    }

    func mapPlayers() -> [MapPlayer] {
        var result: [MapPlayer] = []
        rows("SELECT name, display_name, team, color, neutral, start FROM map_players ORDER BY neutral DESC, id") { s in
            result.append(MapPlayer(name: Self.text(s, 0), displayName: Self.text(s, 1), team: Self.text(s, 2),
                                    color: UInt32(truncatingIfNeeded: sqlite3_column_int(s, 3)),
                                    neutral: sqlite3_column_int(s, 4) != 0, start: Int(sqlite3_column_int(s, 5))))
        }
        return result
    }

    private func floats(_ data: Data) -> [Float] {
        data.withUnsafeBytes { Array($0.bindMemory(to: Float.self)) }
    }

    /// The open map without its models.
    func mapScene() -> MapScene {
        var scene = MapScene()
        rows("""
            SELECT path, revision, name, width, height, border, playable_x0, playable_y0, playable_x1, playable_y1,
                   lighting, heights, water_r, water_g, water_b, water_a, water_repeat, terrain_revision, atlas_revision
            FROM map WHERE id = 1
            """) { s in
            scene.key = "\(Self.text(s, 0))#\(sqlite3_column_int64(s, 1))"
            scene.name = Self.text(s, 2)
            scene.width = Int(sqlite3_column_int(s, 3))
            scene.height = Int(sqlite3_column_int(s, 4))
            scene.border = Int(sqlite3_column_int(s, 5))
            scene.playable = SIMD4(Float(sqlite3_column_double(s, 6)), Float(sqlite3_column_double(s, 7)),
                                   Float(sqlite3_column_double(s, 8)), Float(sqlite3_column_double(s, 9)))
            scene.lighting = floats(Self.blob(s, 10))
            scene.heights = Self.blob(s, 11)
            scene.waterColor = SIMD4(Float(sqlite3_column_double(s, 12)), Float(sqlite3_column_double(s, 13)),
                                     Float(sqlite3_column_double(s, 14)), Float(sqlite3_column_double(s, 15)))
            scene.waterRepeat = Float(sqlite3_column_double(s, 16))
            scene.terrainRevision = sqlite3_column_int64(s, 17)
            scene.atlasRevision = sqlite3_column_int64(s, 18)
        }
        rows("SELECT name, width, height, rgba FROM map_textures") { s in
            let texture = PreviewTexture(width: Int(sqlite3_column_int(s, 1)), height: Int(sqlite3_column_int(s, 2)),
                                         rgba: Self.blob(s, 3))
            switch Self.text(s, 0) {
            case "terrain": scene.atlas = texture
            case "water": scene.waterTexture = texture
            default: break
            }
        }
        rows("SELECT vertices, indices, id, revision, impassable_indices FROM map_terrain ORDER BY id") { s in
            scene.terrain.append(TerrainChunk(vertices: Self.blob(s, 0), indices: Self.blob(s, 1), impassable: Self.blob(s, 4)))
            scene.terrainIds.append(sqlite3_column_int64(s, 2))
            scene.terrainRevisions.append(sqlite3_column_int64(s, 3))
        }
        rows("SELECT vertices, indices FROM map_water ORDER BY id") { s in
            scene.water.append((Self.blob(s, 0), Self.blob(s, 1)))
        }
        scene.objects = mapObjects()
        scene.links = mapLinks()
        scene.polygonTriggers = mapPolygonTriggers()
        return scene
    }

    func mapObjects() -> [MapObjectItem] {
        var objects: [MapObjectItem] = []
        rows("""
            SELECT id, template_name, kind, x, y, z, angle, flags, model_id, owner, color, height, start,
                   scale, tint_r, tint_g, tint_b, side, hidden FROM map_objects
            ORDER BY id
            """) { s in
            objects.append(MapObjectItem(
                id: sqlite3_column_int64(s, 0), templateName: Self.text(s, 1), kind: Self.text(s, 2),
                position: SIMD3(Float(sqlite3_column_double(s, 3)), Float(sqlite3_column_double(s, 4)),
                                Float(sqlite3_column_double(s, 5))),
                height: Float(sqlite3_column_double(s, 11)),
                angle: Float(sqlite3_column_double(s, 6)), flags: Int(sqlite3_column_int(s, 7)),
                modelId: sqlite3_column_int64(s, 8), owner: Self.text(s, 9), color: UInt32(truncatingIfNeeded: sqlite3_column_int(s, 10)),
                start: Int(sqlite3_column_int(s, 12)), scale: Float(sqlite3_column_double(s, 13)),
                tint: SIMD3(Float(sqlite3_column_double(s, 14)), Float(sqlite3_column_double(s, 15)),
                            Float(sqlite3_column_double(s, 16))),
                side: Self.text(s, 17), hidden: sqlite3_column_int(s, 18) != 0))
        }
        return objects
    }

    func mapLinks() -> [MapLink] {
        var links: [MapLink] = []
        rows("SELECT kind, from_id, to_id FROM map_links ORDER BY id") { s in
            links.append(MapLink(kind: Self.text(s, 0), from: sqlite3_column_int64(s, 1), to: sqlite3_column_int64(s, 2)))
        }
        return links
    }

    /// The map_editor row: (state, gesture).
    func mapEditor() -> (MapEditorState, MapGesture)? {
        var result: (MapEditorState, MapGesture)?
        rows("""
            SELECT tool, template_name, road_type, team, angle, picker, pending, pending_x, pending_y, road_start, road_x,
                   road_y, gesture, drag_dx, drag_dy, note, note_kind, note_serial, selection_revision, selection_count,
                   clipboard_count, revision, brush_shape, brush_width, brush_feather, height_strength, height_target,
                   smooth_rate, smooth_radius, ramp_width, ramp_active, ramp_x0, ramp_y0, ramp_x1, ramp_y1, texture,
                   passability_mode, passability_shown, passability_visible, side_shown
            FROM map_editor WHERE id = 1
            """) { s in
            func point(_ flag: Int32, _ x: Int32) -> SIMD2<Float>? {
                sqlite3_column_int(s, flag) != 0
                    ? SIMD2(Float(sqlite3_column_double(s, x)), Float(sqlite3_column_double(s, x + 1))) : nil
            }
            let ramp: [SIMD2<Float>]? = sqlite3_column_int(s, 30) != 0
                ? [SIMD2(Float(sqlite3_column_double(s, 31)), Float(sqlite3_column_double(s, 32))),
                   SIMD2(Float(sqlite3_column_double(s, 33)), Float(sqlite3_column_double(s, 34)))] : nil
            let heights = HeightToolSettings(
                brushShape: Self.text(s, 22), brushWidth: sqlite3_column_double(s, 23),
                brushFeather: sqlite3_column_double(s, 24), strength: sqlite3_column_double(s, 25),
                target: sqlite3_column_double(s, 26), smoothRate: Int(sqlite3_column_int(s, 27)),
                smoothRadius: Int(sqlite3_column_int(s, 28)), rampWidth: sqlite3_column_double(s, 29), ramp: ramp)
            let state = MapEditorState(
                tool: Self.text(s, 0), templateName: Self.text(s, 1), roadType: Self.text(s, 2), team: Self.text(s, 3),
                angle: sqlite3_column_double(s, 4), picker: sqlite3_column_int(s, 5) != 0, pending: point(6, 7),
                roadStart: point(9, 10), note: Self.text(s, 15), noteKind: Self.text(s, 16),
                noteSerial: sqlite3_column_int64(s, 17), selectionRevision: sqlite3_column_int64(s, 18),
                selectionCount: Int(sqlite3_column_int(s, 19)), clipboardCount: Int(sqlite3_column_int(s, 20)),
                revision: sqlite3_column_int64(s, 21), heights: heights, texture: Self.text(s, 35),
                passabilityMode: Self.text(s, 36), passabilityShown: sqlite3_column_int(s, 37) != 0,
                passabilityVisible: sqlite3_column_int(s, 38) != 0, sideShown: Self.text(s, 39))
            let gesture = MapGesture(kind: Self.text(s, 12),
                                     drag: SIMD2(Float(sqlite3_column_double(s, 13)), Float(sqlite3_column_double(s, 14))))
            result = (state, gesture)
        }
        return result
    }

    func mapSelection() -> [Int64] {
        var ids: [Int64] = []
        rows("SELECT object_id FROM map_selection ORDER BY id") { s in ids.append(sqlite3_column_int64(s, 0)) }
        return ids
    }

    func roadTypes() -> [RoadTypeItem] {
        var types: [RoadTypeItem] = []
        rows("SELECT name, bridge FROM road_types ORDER BY id") { s in
            types.append(RoadTypeItem(name: Self.text(s, 0), bridge: sqlite3_column_int(s, 1) != 0))
        }
        return types
    }

    /// Models loaded since `afterId` (ready or failed, not pending), with their parts.
    func mapModels(after afterId: Int64) -> [MapModelData] {
        var result: [MapModelData] = []
        rows("""
            SELECT id, name, state, message, min_x, min_y, min_z, max_x, max_y, max_z FROM map_models
            WHERE id > \(afterId) AND state <> 'pending' ORDER BY id
            """) { s in
            result.append(MapModelData(
                id: sqlite3_column_int64(s, 0), name: Self.text(s, 1), ready: Self.text(s, 2) == "ready",
                message: Self.text(s, 3),
                boundsMin: SIMD3(Float(sqlite3_column_double(s, 4)), Float(sqlite3_column_double(s, 5)),
                                 Float(sqlite3_column_double(s, 6))),
                boundsMax: SIMD3(Float(sqlite3_column_double(s, 7)), Float(sqlite3_column_double(s, 8)),
                                 Float(sqlite3_column_double(s, 9))),
                parts: []))
        }
        guard let first = result.first?.id, let last = result.last?.id else { return [] }
        var parts: [Int64: [MapModelPart]] = [:]
        rows("""
            SELECT model_id, texture, blend, house_color, vertices, indices FROM map_model_parts
            WHERE model_id BETWEEN \(first) AND \(last) ORDER BY id
            """) { s in
            parts[sqlite3_column_int64(s, 0), default: []].append(MapModelPart(
                texture: Self.text(s, 1), blend: Int(sqlite3_column_int(s, 2)), houseColor: Int(sqlite3_column_int(s, 3)),
                vertices: Self.blob(s, 4), indices: Self.blob(s, 5)))
        }
        return result.map { model in
            MapModelData(id: model.id, name: model.name, ready: model.ready, message: model.message,
                         boundsMin: model.boundsMin, boundsMax: model.boundsMax, parts: parts[model.id] ?? [])
        }
    }

    /// Model textures with ids above `afterId`: (last id, textures by name).
    func mapModelTextures(after afterId: Int64) -> (Int64, [String: PreviewTexture]) {
        var last = afterId
        var result: [String: PreviewTexture] = [:]
        rows("SELECT id, name, width, height, rgba FROM map_model_textures WHERE id > \(afterId) ORDER BY id") { s in
            last = sqlite3_column_int64(s, 0)
            result[Self.text(s, 1)] = PreviewTexture(width: Int(sqlite3_column_int(s, 2)),
                                                     height: Int(sqlite3_column_int(s, 3)), rgba: Self.blob(s, 4))
        }
        return (last, result)
    }

    func mapObjectProperties(of objectId: Int64) -> [MapObjectProperty] {
        var result: [MapObjectProperty] = []
        rows("SELECT key, type, value FROM map_object_properties WHERE object_id = \(objectId) ORDER BY id") { s in
            result.append(MapObjectProperty(key: Self.text(s, 0), type: Self.text(s, 1), value: Self.text(s, 2)))
        }
        return result
    }

    func mapWarnings() -> [String] {
        var result: [String] = []
        rows("SELECT text FROM map_warnings ORDER BY id") { s in result.append(Self.text(s, 0)) }
        return result
    }
}

/// The client's view of the store. @Observable: a view is updated only when a property it read
/// changes, so new map models do not re-render the object table and the reverse.
@MainActor
@Observable
final class EditorModel {
    var status = CoreStatus()
    var objects: [ObjectItem] = []
    /// The command sets' filled slots, the buttons, Armor.ini's armors (the game's, with the open
    /// map's changes), and the map's layer: its map.ini, weapons of its objects, problems.
    var commandSets: [String: [Int: String]] = [:]
    var commandButtons: [String: ButtonItem] = [:]
    var armors: [String] = []
    var layer = LayerState()
    var layerWeapons: [LayerWeapon] = []
    var layerNotes: [LayerNote] = []
    var warnings: [String] = []
    var coreError: String?
    var preview = PreviewModel()
    var animations: [String] = []
    var modelState = "idle"
    var modelMessage = ""
    @ObservationIgnored private var modelName = ""

    var maps: [MapListItem] = []
    var mapScene = MapScene()
    var mapModels: [MapModelData] = []
    var mapModelTextures: [String: PreviewTexture] = [:]
    var mapState = "idle"
    var mapMessage = ""
    /// How far the map being opened is (0...1, with mapMessage saying what it does), and its name.
    var mapProgress = 0.0
    var mapLoadingName = ""
    var mapWarnings: [String] = []
    var mapModelsLoaded = 0
    var mapModelCount = 0
    var mapEdit = MapEditState()
    var mapPlayers: [MapPlayer] = []
    /// The open map's scripts (the tree; a script's lines are read when it is shown).
    var mapScripts = MapScripts()
    /// The open map's END triggers (Triggers.swift).
    var mapTriggers = MapTriggers()
    var roadTypes: [RoadTypeItem] = []
    /// The core's editing state (map_editor): tool, template, owner, angle, picker request, note.
    var mapEditor = MapEditorState()
    /// The height tool chosen last: what the Heights tool picks again.
    var lastHeightTool = "raise"
    /// The texture tool chosen last: what the Textures tool picks again.
    var lastTextureTool = "paint"
    /// The selected objects (map_selection), in the order they were selected.
    var mapSelection: [Int64] = []
    /// The polygon trigger layer, the selected one and the points being drawn (map_editor,
    /// map_polygon_draft); the "?" help of their terms.
    var polygonTriggerEditor = PolygonTriggerEditorState()
    var polygonTriggerTerms: [String: PolygonTriggerTerm] = [:]
    /// The gesture in progress; read by the renderer every frame and by the map view, not by
    /// SwiftUI views (a drag changes it with every mouse move).
    @ObservationIgnored var mapGesture = MapGesture()
    /// The ground point under the cursor while it is over the map: where ⌘V pastes.
    @ObservationIgnored var cursorGround: SIMD2<Float>?
    var mapOverlay: MapOverlay {
        var overlay = MapOverlay(selection: mapSelection, gesture: mapGesture, roadStart: mapEditor.roadStart,
                                 pending: mapEditor.pending, polygons: polygonTriggerEditor)
        let heights = mapEditor.heights
        if mapEditor.heightTool && mapEditor.tool != "ramp", let cursor = cursorGround {
            overlay.brush = BrushFeedback(center: cursor, radius: Float(heights.brushWidth) / 2,
                                          feather: Float(heights.brushFeather), square: heights.brushShape == "square")
        }
        if mapEditor.tool == "ramp" {
            overlay.ramp = heights.ramp
            overlay.rampWidth = Float(heights.rampWidth)
        }
        overlay.passability = mapEditor.passabilityVisible
        if mapEditor.textureTool, let cursor = cursorGround {
            // Paint and the Passability brush: the cells under the brush (as the core picks them); the other texture
            // tools: the cell clicked.
            let paint = mapEditor.tool == "paint" || mapEditor.tool == "passability"
            overlay.cells = CellOutline(at: cursor,
                                        cells: paint ? Int((heights.brushWidth / 10).rounded()) : 1,
                                        round: paint && heights.brushShape == "round")
        }
        return overlay
    }
    /// The Play button's settings and last run (the play row), the playable factions.
    var play = PlayState()
    var factions: [FactionItem] = []
    /// Multiplayer.ini's player colors, what play.color takes.
    var playerColors: [PlayerColorItem] = []
    /// map.save_as found another map at its target (the map row's save_conflict).
    var saveConflict = ""
    /// The Save Map As sheet is up (⇧⌘S, the placement bar's Save As… button).
    var saveSheetShown = false
    /// File > New Map… (⌘N): the sheet, what it starts with and the textures it offers (new_map, terrain_textures).
    var newMapSheetShown = false
    var newMapDefaults = NewMapDefaults()
    var terrainTextures: [TerrainTextureItem] = []
    /// The open map's use of the engine's terrain texture and the textures it could not take now.
    var textureUsage = TextureUsage()
    /// The palette's swatches (terrain_textures thumbnail) by Terrain.ini name, once the core read them.
    var textureSwatches: [String: CGImage] = [:]
    /// Grows with every new map made here: the window switches to the Maps mode to show it.
    var newMapsMade = 0
    /// The open map's properties and strings (MapProperties.swift), the Map Properties sheet, and the
    /// "?" help of the terms it and the triggers' run order show (editor_terms).
    var mapProperties = MapPropertiesData()
    var mapPropertiesShown = false
    var editorTerms: [String: EditorTerm] = [:]
    /// The map path of the last map.open until the store shows that map: changes of the map
    /// before it (a load it superseded) are not shown.
    @ObservationIgnored private var mapRequest: String?
    /// Grows when a map this client did not ask for starts loading (an agent's map.open through the
    /// core's agent server): the window switches to the Maps mode to show it.
    var externalMapOpens = 0
    @ObservationIgnored private var appliedMapPath = ""

    /// The core and the store reads behind the UI, on their own queue.
    @ObservationIgnored private var core: CoreQueue?
    /// For reads on demand (the inspector's properties); the core queue has its own connection.
    @ObservationIgnored private var reader: StoreReader?
    @ObservationIgnored private var timer: Timer?
    private static let lastGameDirKey = "lastGameDir"
    private static let baseGameDirKey = "baseGameDir"

    init() {
        let support = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("END Editor", isDirectory: true)
        try? FileManager.default.createDirectory(at: support, withIntermediateDirectories: true)
        let dbPath = support.appendingPathComponent("editor.sqlite").path
        guard end_editor_initialize(dbPath) else {
            coreError = "The editor core could not open \(dbPath)"
            return
        }
        let path = String(cString: end_editor_db_path())
        reader = StoreReader(path: path)
        if let coreReader = StoreReader(path: path) {
            core = CoreQueue(reader: coreReader) { [weak self] changes in
                // Not MainActor.assumeIsolated: its executor check crashed while a check of --ui-check
                // walked the accessibility tree (a nested run loop inside a main-actor task).
                DispatchQueue.main.async { self?.apply(changes) }
            }
        }
        timer = Timer.scheduledTimer(withTimeInterval: 0.1, repeats: true) { [weak self] _ in
            DispatchQueue.main.async { self?.core?.poll() }
        }
        core?.startAgentTicks()
        if let found = Self.initialGameDir() {
            openGame(at: found)
        } else if !Self.isAutomated {
            // A first start without the game found: ask where it is, once the window is up.
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) { [weak self] in self?.askForGameFolder() }
        }
        PerfHarness.run(self)
        UICheck.run(self)
        MapObjectsCheck.run(self)
        ScriptsCheck.run(self)
        TriggersCheck.run(self)
        TriggerColorsCheck.run(self)
        PolygonTriggersCheck.run(self)
        WaterCheck.run(self)
        HeightsCheck.run(self)
        TexturesCheck.run(self)
        PassabilityCheck.run(self)
        NewMapCheck.run(self)
        MapPropertiesCheck.run(self)
    }

    /// The base Generals folder: most models and textures live in its archives. Chosen by the
    /// user, or found inside the Zero Hour folder (Steam's Zero Hour brings it as ZH_Generals, where the
    /// game takes it from too) or next to it (GeneralsX and older Steam layouts).
    private func baseGameDir(for gameDir: String) -> String? {
        if let chosen = UserDefaults.standard.string(forKey: Self.baseGameDirKey),
           FileManager.default.fileExists(atPath: chosen) { return chosen }
        let game = URL(fileURLWithPath: gameDir)
        for sibling in [game.appendingPathComponent("ZH_Generals")]
            + ["Generals", "Command and Conquer Generals"].map({ game.deletingLastPathComponent().appendingPathComponent($0) }) {
            let hasArchives = (try? FileManager.default.contentsOfDirectory(atPath: sibling.path))?
                .contains { $0.lowercased().hasSuffix(".big") } ?? false
            if hasArchives { return sibling.path }
        }
        return nil
    }

    func openGame(at path: String) {
        send(editorCommand("maps.user", Self.userMapsFolder(forGame: path).path))
        // END next to the editor (END.app beside END Editor.app, or in /Applications): Play's default game and its
        // official maps.
        send(editorCommand("end.game", Self.endNextToEditor() ?? ""))
        var command = editorCommand("game.open", path)
        if let base = baseGameDir(for: path), base != path { command = editorCommand("game.open", path, base) }
        send(command) { [weak self] result in
            if result.isEmpty {
                UserDefaults.standard.set(path, forKey: Self.lastGameDirKey)
            } else {
                self?.coreError = "game.open: \(result)"
            }
        }
    }

    /// The first Zero Hour folder to open: the last one, else the one END remembers (rememberedGameDir), else
    /// ~/GeneralsX/GeneralsZH.
    static func initialGameDir() -> String? {
        if let last = UserDefaults.standard.string(forKey: lastGameDirKey), FileManager.default.fileExists(atPath: last) {
            return last
        }
        if let remembered = rememberedGameDir(settingsFile: endSettingsFile) { return remembered }
        let guess = FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("GeneralsX/GeneralsZH").path
        return FileManager.default.fileExists(atPath: guess) ? guess : nil
    }

    /// END's own Settings.ini, where the game remembers the Zero Hour folder it found or the player showed it
    /// (Core/GameEngine/Include/Common/GameDataSettings.h): a player who started END once has the same folder here.
    static var endSettingsFile: URL {
        FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Library/Application Support/END/Settings.ini")
    }

    /// The Zero Hour folder in END's Settings.ini, when it still has the game's archives.
    static func rememberedGameDir(settingsFile: URL) -> String? {
        guard let text = try? String(contentsOf: settingsFile, encoding: .utf8),
              let path = zeroHourPath(inSettings: text) else { return nil }
        let archives = (try? FileManager.default.contentsOfDirectory(atPath: path))?.contains { $0.lowercased().hasSuffix(".big") }
        return archives == true ? path : nil
    }

    /// ZeroHourPath of the [GameData] section of a Settings.ini text (section and key in any case).
    static func zeroHourPath(inSettings text: String) -> String? {
        var inGameData = false
        for raw in text.split(omittingEmptySubsequences: false, whereSeparator: { $0 == "\n" || $0 == "\r\n" }) {
            let line = raw.trimmingCharacters(in: .whitespacesAndNewlines)
            if line.count >= 2, line.hasPrefix("["), line.hasSuffix("]") {
                inGameData = line.dropFirst().dropLast().trimmingCharacters(in: .whitespaces).lowercased() == "gamedata"
                continue
            }
            guard inGameData, let equals = line.firstIndex(of: "="),
                  line[..<equals].trimmingCharacters(in: .whitespaces).lowercased() == "zerohourpath" else { continue }
            let value = line[line.index(after: equals)...].trimmingCharacters(in: .whitespaces)
            if !value.isEmpty { return value }
        }
        return nil
    }

    /// Started by a check, a snapshot or a program (the agent server): nothing may wait for the user.
    static var isAutomated: Bool {
        CommandLine.arguments.dropFirst().contains { $0.hasPrefix("--") }
            || ProcessInfo.processInfo.environment["END_EDITOR_AGENT"] == "1"
    }

    /// A first start without the game found: asks where Zero Hour is, then the folder picker.
    func askForGameFolder() {
        let alert = NSAlert()
        alert.messageText = "Where is Zero Hour?"
        alert.informativeText = "The editor reads the maps, objects and models of your own Zero Hour. "
            + "Choose the Zero Hour folder (the one with INIZH.big). Once END has found the game, the editor finds it too."
        alert.addButton(withTitle: "Choose Folder…")
        alert.addButton(withTitle: "Later")
        if alert.runModal() == .alertFirstButtonReturn { chooseGameFolder() }
    }

    func chooseGameFolder() {
        let panel = NSOpenPanel()
        panel.message = "Choose the Zero Hour folder (the one with the .big files)"
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.allowsMultipleSelection = false
        if panel.runModal() == .OK, let url = panel.url { openGame(at: url.path) }
    }

    func chooseBaseGameFolder() {
        let panel = NSOpenPanel()
        panel.message = "Choose the base Generals folder (most models are in its .big files)"
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        if panel.runModal() == .OK, let url = panel.url {
            UserDefaults.standard.set(url.path, forKey: Self.baseGameDirKey)
            if !status.gameDir.isEmpty { openGame(at: status.gameDir) }
        }
    }

    func showModel(of item: ObjectItem?) {
        let name = item?.model ?? ""
        // The model plus what the object's Draw module hides when idle (muzzle flashes...).
        let request = [name, item?.muzzleFlashes ?? "", item?.hiddenSubObjects ?? ""].joined(separator: "\t")
        guard request != modelName else { return }
        modelName = request
        guard !name.isEmpty else {
            modelState = "error"
            modelMessage = "This object has no model"
            preview = PreviewModel()
            animations = []
            return
        }
        // Shown at once; the store says "loading" too once the core queue gets to the command.
        modelState = "loading"
        modelMessage = name
        send(editorCommand("model.open", name, item?.muzzleFlashes ?? "", item?.hiddenSubObjects ?? "")) { [weak self] result in
            guard let self, !result.isEmpty, self.modelName == request else { return }
            self.modelState = "error"
            self.modelMessage = result
        }
    }

    func playAnimation(_ name: String) {
        send(editorCommand("model.animation", name))
    }

    func openMap(_ path: String) {
        mapRequest = path
        mapLoadingName = URL(fileURLWithPath: path).deletingPathExtension().lastPathComponent
        mapState = "loading"
        mapMessage = "Reading the map"
        mapProgress = 0
        send(editorCommand("map.open", path)) { [weak self] result in
            guard let self, !result.isEmpty, self.mapRequest == path else { return }
            self.mapRequest = nil
            self.mapState = "error"
            self.mapMessage = "map.open: \(result)"
        }
    }

    /// The map files the open panel offers: EA's .map and the END map, .endmap.
    static let mapFileTypes: [UTType] = [
        UTType(filenameExtension: "map") ?? .data, UTType(filenameExtension: "endmap") ?? .data,
    ]
    /// What the save panel offers: only the END map (Save writes .endmap, like .doc becomes .docx).
    static let endMapFileTypes: [UTType] = [UTType(filenameExtension: "endmap") ?? .data]

    func chooseMapFile() {
        let panel = NSOpenPanel()
        panel.message = "Choose a .map or .endmap file"
        panel.allowedContentTypes = Self.mapFileTypes
        if panel.runModal() == .OK, let url = panel.url { openMap(url.path) }
    }

    /// A script's or group's lines and hints, read when it is shown.
    func scriptDetail(_ id: Int64) -> ScriptDetail {
        reader?.scriptDetail(id) ?? ScriptDetail()
    }

    func mapObjectProperties(of id: Int64) -> [MapObjectProperty] {
        reader?.mapObjectProperties(of: id) ?? []
    }

    // MARK: Map editing

    /// The game's user Maps folder, where the game finds maps saved there
    /// (GlobalData's user data path on macOS + MapCache's "Maps").
    /// END.app beside the editor's own bundle, else /Applications/END.app; nil when neither is there.
    static func endNextToEditor() -> String? {
        let beside = Bundle.main.bundleURL.deletingLastPathComponent().appendingPathComponent("END.app").path
        for app in [beside, "/Applications/END.app"] where FileManager.default.fileExists(atPath: app) {
            return app
        }
        return nil
    }

    static func userMapsFolder(forGame gameDir: String) -> URL {
        let names = (try? FileManager.default.contentsOfDirectory(atPath: gameDir))?.map { $0.lowercased() } ?? []
        let zeroHour = names.contains { $0.hasSuffix("zh.big") } || !names.contains { $0.hasSuffix(".big") }
        return FileManager.default.homeDirectoryForCurrentUser
            .appendingPathComponent("Library/Application Support/GeneralsX", isDirectory: true)
            .appendingPathComponent(zeroHour ? "GeneralsZH" : "Generals", isDirectory: true)
            .appendingPathComponent("Maps", isDirectory: true)
    }

    /// Sends a command to the core on its queue; what it changes shows once the core ran it (right
    /// after, unless the core is in the middle of a slice of work), `done` gets the core's answer
    /// then. A refused command leaves its note in the store too.
    func send(_ command: String, done: (@MainActor (String) -> Void)? = nil) {
        core?.send(command, done: done)
    }

    static func number(_ value: Float) -> String { String(format: "%.4f", value) }

    /// The placement tool: "object", "waypoint", "road", "bridge" or "polygon" (the core picks the road
    /// type chosen before or the first one), or the water tool, "water" (terrain.tool).
    func chooseTool(_ tool: String) {
        if tool == "water" || HeightToolSettings.tools.contains(tool) || MapEditorState.textureTools.contains(tool) {
            send("terrain.tool\t" + tool)
        } else if tool == "heights" {
            send("terrain.tool\t" + (HeightToolSettings.tools.contains(lastHeightTool) ? lastHeightTool : "raise"))
        } else if tool == "textures" {
            send("terrain.tool\t" + (MapEditorState.textureTools.contains(lastTextureTool) ? lastTextureTool : "paint"))
        } else {
            send("placement." + tool)
        }
    }

    /// ⌘C, ⌘V (at the cursor, or the map's middle when the cursor is off the map), ⌘D, ⌘A.
    func copy() { send("edit.copy") }
    func paste() {
        send("edit.paste\t" + (cursorGround.map { Self.number($0.x) + "\t" + Self.number($0.y) } ?? "\t"))
    }
    func duplicate() { send("edit.duplicate") }
    func selectAll() { send("edit.select_all") }
    func undo() { send("map.undo") }
    func redo() { send("map.redo") }

    var canEditMap: Bool { mapState == "ready" }

    /// The game's user Maps folder of the open game.
    var userMapsFolder: URL { Self.userMapsFolder(forGame: status.gameDir) }

    /// File > New Map…: the sheet (once a game is open).
    func newMap() {
        guard status.state == "ready" else { return }
        newMapSheetShown = true
    }

    /// The sheet's Create: map.new; the map is shown when the core has made and opened it.
    func createMap(name: String, width: String, height: String, border: String, baseHeight: String, texture: String,
                   startPositions: Int, replace: Bool) {
        let path = userMapsFolder.appendingPathComponent(name, isDirectory: true)
            .appendingPathComponent(name + ".endmap").path
        mapRequest = path
        mapLoadingName = name
        newMapsMade += 1
        var arguments = [name, width, height, border, baseHeight, texture, String(startPositions)]
        if replace { arguments.append("replace") }
        send(editorCommand("map.new", arguments)) { [weak self] result in
            guard let self, !result.isEmpty, self.mapRequest == path else { return }
            self.mapRequest = nil  // refused at once (the note says why)
        }
    }

    /// "Save Map As…": the sheet with a name for the map in the game's user Maps folder.
    /// The name Save As offers: the core's (a new one for END's official maps, they open read only), else the map's.
    var saveMapName: String {
        !mapEdit.saveName.isEmpty ? mapEdit.saveName : mapScene.name.isEmpty ? "New Map" : mapScene.name
    }

    func saveMapAs() {
        guard canEditMap else { return }
        saveSheetShown = true
    }

    /// ⌘S, File > Save Map: over the END map it was saved to or opened from; else Save As, since an
    /// opened EA map has no saved file (the core sets saved_path only for an .endmap) and is saved
    /// as <name>.endmap, never over its .map.
    func saveMap() {
        guard canEditMap else { return }
        if !mapEdit.savedPath.isEmpty && FileManager.default.fileExists(atPath: mapEdit.savedPath) {
            saveMap(to: URL(fileURLWithPath: mapEdit.savedPath))
        } else {
            saveMapAs()
        }
    }

    /// Map > Map Properties…: the map's name in the map list and its strings.
    func showMapProperties() {
        guard canEditMap else { return }
        mapPropertiesShown = true
    }

    /// ⌘R, the toolbar's Play: the map with its unsaved edits goes to the core's test copy and the
    /// game starts on it.
    func playMap() {
        send("map.play")
    }

    /// The sheet's "Other Location…": any .endmap file, through the system save panel; into the
    /// user Maps folder as Maps/<name>/<name>.endmap (the layout the game looks for). Never over the
    /// game's own files (the core refuses).
    func saveMapToOtherLocation() {
        guard canEditMap else { return }
        let maps = Self.userMapsFolder(forGame: status.gameDir)
        try? FileManager.default.createDirectory(at: maps, withIntermediateDirectories: true)
        let panel = NSSavePanel()
        panel.message = "Maps saved in the game's Maps folder show in the game's map lists"
        panel.directoryURL = maps
        // Only END maps: the core writes no EA .map.
        panel.allowedContentTypes = Self.endMapFileTypes
        panel.nameFieldStringValue = saveMapName
        // A sheet on the window rather than runModal: the app keeps running while it is open.
        let finish: (NSApplication.ModalResponse) -> Void = { [weak self] response in
            guard response == .OK, let url = panel.url else { return }
            self?.save(chosen: url, maps: maps)
        }
        if let window = NSApp.keyWindow ?? NSApp.mainWindow {
            panel.beginSheetModal(for: window, completionHandler: finish)
        } else {
            finish(panel.runModal())
        }
    }

    private func save(chosen: URL, maps: URL) {
        var url = chosen
        let name = url.deletingPathExtension().lastPathComponent
        if url.pathExtension.lowercased() != "endmap" {
            url = url.deletingPathExtension().appendingPathExtension("endmap")
        }
        if url.deletingLastPathComponent().standardizedFileURL == maps.standardizedFileURL {
            url = maps.appendingPathComponent(name, isDirectory: true)
                .appendingPathComponent(name + ".endmap")
            if FileManager.default.fileExists(atPath: url.path) && url.path != mapEdit.savedPath {
                let alert = NSAlert()
                alert.messageText = "\(name) already exists in the Maps folder. Replace it?"
                alert.addButton(withTitle: "Replace")
                alert.addButton(withTitle: "Cancel")
                guard alert.runModal() == .alertFirstButtonReturn else { return }
            }
        }
        saveMap(to: url)
    }

    func saveMap(to url: URL) {
        send(editorCommand("map.save", url.path))
    }

    /// Takes what the core queue read from the store. Properties are set only when they change:
    /// a view is updated for what it reads.
    private func apply(_ changes: StoreChanges) {
        if let fresh = changes.status {
            status = fresh
            mapRequest = nil  // game.open closed the map
        }
        if let data = changes.objectsData {
            if data.objects != objects { objects = data.objects }
            if data.commandSets != commandSets { commandSets = data.commandSets }
            if data.buttons != commandButtons { commandButtons = data.buttons }
            if data.armors != armors { armors = data.armors }
            if data.layer != layer { layer = data.layer }
            if data.weapons != layerWeapons { layerWeapons = data.weapons }
            if data.notes != layerNotes { layerNotes = data.notes }
        }
        if let game = changes.game {
            warnings = game.warnings
            maps = game.maps
            roadTypes = game.roadTypes
            factions = game.factions
            playerColors = game.playerColors
            newMapDefaults = game.newMapDefaults
            terrainTextures = game.terrainTextures.textures
            textureSwatches = game.terrainTextures.swatches
            if game.editorTerms != editorTerms { editorTerms = game.editorTerms }
            modelName = ""
            preview = PreviewModel()
            animations = []
        }
        if let fresh = changes.maps { maps = fresh }
        if let fresh = changes.terrainTextures {
            if fresh.textures != terrainTextures { terrainTextures = fresh.textures }
            textureSwatches = fresh.swatches
        }
        applyMap(changes)
        if let editor = changes.editor {
            if editor.saveConflict != saveConflict { saveConflict = editor.saveConflict }
            if editor.gesture != mapGesture { mapGesture = editor.gesture }
            if let selection = editor.selection, selection != mapSelection { mapSelection = selection }
            if editor.polygons != polygonTriggerEditor { polygonTriggerEditor = editor.polygons }
            var compared = editor.state
            compared.revision = mapEditor.revision
            if compared != mapEditor {
                mapEditor = editor.state
                if editor.state.heightTool { lastHeightTool = editor.state.tool }
                if editor.state.textureTool { lastTextureTool = editor.state.tool }
            } else {
                mapEditor.revision = editor.state.revision
            }
        }
        if let fresh = changes.play { play = fresh }
        if let model = changes.model {
            // A model asked for before the last one (the user clicked on): the last one's result follows.
            let requested = modelName.split(separator: "\t", omittingEmptySubsequences: false).first.map(String.init) ?? ""
            if requested.isEmpty || model.name == requested {
                modelState = model.state
                modelMessage = model.state == "loading" ? model.name : model.message
                if let fresh = model.preview { preview = fresh }
                if let names = model.animations { animations = names }
            }
        }
    }

    /// Map changes: only those of the map asked for last, while one was asked for.
    private func applyMap(_ changes: StoreChanges) {
        guard mapRequest == nil || changes.mapPath == mapRequest else {
            return
        }
        if let map = changes.map {
            if mapRequest == nil && !changes.mapPath.isEmpty
                && (map.state == "loading" || changes.mapPath != appliedMapPath) { externalMapOpens += 1 }
            appliedMapPath = changes.mapPath
            if map.state != "loading" { mapRequest = nil }
            mapState = map.state
            mapMessage = map.message
            mapProgress = map.progress
            mapModels = []
            mapModelTextures = [:]
            mapModelCount = map.modelCount
            mapModelsLoaded = 0
            mapScene = map.scene
            mapWarnings = map.warnings
            mapEdit = map.edit
            mapPlayers = map.players
            if map.scripts != mapScripts { mapScripts = map.scripts }
        }
        if let (progress, message) = changes.mapProgress {
            mapProgress = progress
            mapMessage = message
        }
        if let edit = changes.mapEdit { mapEdit = edit }
        if let fresh = changes.triggers, fresh != mapTriggers { mapTriggers = fresh }
        if let fresh = changes.mapProperties, fresh != mapProperties { mapProperties = fresh }
        if let fresh = changes.textureUsage, fresh != textureUsage { textureUsage = fresh }
        if let terms = changes.editorTerms, terms != editorTerms { editorTerms = terms }
        if let fresh = changes.mapObjects {
            mapScene.objects = fresh.objects
            mapScene.links = fresh.links
            mapScene.objectsRevision = fresh.revision
        }
        if let fresh = changes.terrain {
            // The ground changed: the chunks built again replace theirs, the heights are the new ones.
            mapScene.heights = fresh.heights
            for chunk in fresh.chunks {
                guard let index = mapScene.terrainIds.firstIndex(of: chunk.id) else { continue }
                mapScene.terrain[index] = chunk.chunk
                mapScene.terrainRevisions[index] = chunk.revision
            }
            mapScene.terrainRevision = fresh.revision
        }
        if let fresh = changes.terrainAtlas {
            // The map's texture classes changed: the terrain texture was made again (its chunks are new too).
            mapScene.atlas = fresh.atlas
            mapScene.atlasRevision = fresh.revision
        }
        if let fresh = changes.polygonTriggers {
            mapScene.polygonTriggers = fresh.polygonTriggers
            mapScene.water = fresh.water
            mapScene.polygonRevision = fresh.revision
        }
        if let terms = changes.polygonTriggerTerms, terms != polygonTriggerTerms { polygonTriggerTerms = terms }
        if let models = changes.mapModels {
            mapModelCount = models.count
            mapModelsLoaded = models.loaded
            if !models.textures.isEmpty { mapModelTextures.merge(models.textures) { old, _ in old } }
            if !models.models.isEmpty { mapModels.append(contentsOf: models.models) }
        }
    }
}

/// Objects (step 1-2) or maps (step 3).
enum EditorMode: String, CaseIterable, Identifiable {
    case objects = "Objects", maps = "Maps"
    var id: String { rawValue }
}

struct ContentView: View {
    @Environment(EditorModel.self) private var model
    @AppStorage("editorMode") private var mode = EditorMode.objects

    var body: some View {
        Group {
            switch mode {
            case .objects: ObjectBrowser()
            case .maps: MapBrowser()
            }
        }
        .toolbar {
            ToolbarItem(placement: .navigation) {
                Menu {
                    Button("Zero Hour Folder…") { model.chooseGameFolder() }
                    Button("Base Generals Folder…") { model.chooseBaseGameFolder() }
                    Divider()
                    Button("Open Map File…") { mode = .maps; model.chooseMapFile() }
                        .disabled(model.status.state != "ready")
                } label: { Label("Game Folders", systemImage: "folder") }
                .accessibilityIdentifier("toolbar.gameFolders")
            }
            ToolbarItem(placement: .principal) {
                Picker("Mode", selection: $mode) {
                    ForEach(EditorMode.allCases) { Text($0.rawValue).tag($0) }
                }
                .pickerStyle(.segmented)
                .accessibilityIdentifier("toolbar.mode")
            }
            ToolbarItem(placement: .status) { StatusText() }
            ToolbarItemGroup(placement: .primaryAction) { PlayToolbar() }
        }
        .onChange(of: model.externalMapOpens) { mode = .maps }
        .onChange(of: model.newMapsMade) { mode = .maps }
        .sheet(isPresented: Binding(get: { model.saveSheetShown }, set: { model.saveSheetShown = $0 })) {
            SaveMapSheet()
        }
        .sheet(isPresented: Binding(get: { model.newMapSheetShown }, set: { model.newMapSheetShown = $0 })) {
            NewMapSheet()
        }
        .sheet(isPresented: Binding(get: { model.mapPropertiesShown }, set: { model.mapPropertiesShown = $0 })) {
            MapPropertiesSheet()
        }
        .alert("Editor core", isPresented: .constant(model.coreError != nil)) {
            Button("OK") { model.coreError = nil }
        } message: {
            Text(model.coreError ?? "")
        }
    }
}

struct ObjectBrowser: View {
    @Environment(EditorModel.self) private var model
    @State private var side: String? = Self.allSides
    @State private var search = ""
    @State private var selection: ObjectItem.ID?
    @State private var sortOrder = [KeyPathComparator(\ObjectItem.name)]

    static let allSides = "\u{1}all"
    static let mapLayer = "\u{1}map"  // the open map's own objects

    private var sides: [(String, Int)] {
        Dictionary(grouping: model.objects, by: \.side).map { ($0.key, $0.value.count) }
            .sorted { $0.1 == $1.1 ? $0.0 < $1.0 : $0.1 > $1.1 }
    }

    private var shown: [ObjectItem] {
        model.objects.filter { item in
            (side == Self.allSides || (side == Self.mapLayer ? !item.layer.isEmpty : item.side == side))
                && (search.isEmpty || item.name.localizedCaseInsensitiveContains(search)
                    || item.model.localizedCaseInsensitiveContains(search)
                    || item.kindOf.localizedCaseInsensitiveContains(search))
        }.sorted(using: sortOrder)
    }

    var body: some View {
        NavigationSplitView {
            List(selection: $side) {
                Label("All objects (\(model.objects.count))", systemImage: "square.grid.2x2").tag(Self.allSides)
                    .accessibilityIdentifier("objects.side.all")
                if model.mapState == "ready" {
                    Label("This map: \(model.mapScene.name) (\(model.objects.filter { !$0.layer.isEmpty }.count))",
                          systemImage: "map").tag(Self.mapLayer)
                        .accessibilityIdentifier("objects.side.map")
                }
                Section("Side") {
                    ForEach(sides, id: \.0) { name, count in
                        Text("\(name.isEmpty ? "(no side)" : name) (\(count))").tag(name)
                            .accessibilityIdentifier("objects.side." + name)
                    }
                }
            }
            .navigationSplitViewColumnWidth(min: 200, ideal: 240)
        } content: {
            Table(shown, selection: $selection, sortOrder: $sortOrder) {
                TableColumn("Map", value: \.layer) { LayerBadge(layer: $0.layer) }.width(min: 56, ideal: 64, max: 80)
                // Objects of the open map (copies, changed, its own) in purple, like Warcraft III's editor.
                TableColumn("Name", value: \.name) { Text($0.name).foregroundStyle($0.layer.isEmpty ? Color.primary : mapPurple) }
                TableColumn("Name in game", value: \.displayText)
                TableColumn("Side", value: \.side)
                TableColumn("Sorting", value: \.editorSorting)
                TableColumn("Cost", value: \.buildCost) { Text($0.buildCost == 0 ? "" : String($0.buildCost)) }
                    .width(min: 40, ideal: 50, max: 70)
                TableColumn("Model", value: \.model)
            }
            .searchable(text: $search, prompt: "Name, model or KindOf")
            .navigationSplitViewColumnWidth(min: 420, ideal: 600)
        } detail: {
            if let id = selection, let item = model.objects.first(where: { $0.id == id }) {
                ObjectDetail(item: item, select: { name in selection = name })
                    .onAppear { model.showModel(of: item); model.send(editorCommand("placement.template", item.name)) }
                    .onChange(of: item) { _, newItem in
                        model.showModel(of: newItem)
                        model.send(editorCommand("placement.template", newItem.name))  // what a right click on a map places
                    }
            } else {
                Text("Select an object").foregroundStyle(.secondary)
            }
        }
    }
}

struct StatusText: View {
    @Environment(EditorModel.self) private var model
    var body: some View {
        switch model.status.state {
        case "loading": HStack { ProgressView().controlSize(.small); Text("Reading game data…") }
        case "ready":
            // Truncated: the toolbar keeps room for Play and its settings.
            Text(model.status.message).foregroundStyle(.secondary).help(model.status.gameDir)
                .lineLimit(1).truncationMode(.tail).frame(maxWidth: 180)
        case "error": Text(model.status.message).foregroundStyle(.red)
        default: Text("No game folder open").foregroundStyle(.secondary)
        }
    }
}

struct ObjectDetail: View {
    let item: ObjectItem
    let select: (String) -> Void
    var body: some View {
        Form {
            Section("Model") {
                ModelPreviewPanel(scale: item.scale, tint: item.tint)
            }
            MapObjectSection(item: item, select: select)
            Section(item.name) {
                LabeledContent("Definition", value: item.definition)
                if !item.parent.isEmpty { LabeledContent("Copies", value: item.parent) }
                LabeledContent("Side", value: item.side.isEmpty ? "—" : item.side)
                LabeledContent("Editor sorting", value: item.editorSorting.isEmpty ? "—" : item.editorSorting)
                LabeledContent("Buildable", value: item.buildable.isEmpty ? "—" : item.buildable)
                LabeledContent("Model", value: item.model.isEmpty ? "—" : item.model)
            }
            Section("KindOf") {
                Text(item.kindOf.isEmpty ? "—" : item.kindOf).textSelection(.enabled)
            }
            Section("Source") {
                Text("\(item.sourceFile):\(item.line)").font(.caption.monospaced()).textSelection(.enabled)
            }
        }
        .formStyle(.grouped)
        .navigationSplitViewColumnWidth(min: 320, ideal: 420)
    }
}

/// `END Editor --snapshot <Zero Hour folder> <base folder> <model> <animation or -> <frame> <out.png>`
/// renders one frame of a model to a PNG without opening a window, then exits.
/// `END Editor --gif <Zero Hour folder> <base folder> <model> <animation> <square|wide> <out.gif>`
/// writes the same GIF as the preview's "Export GIF" (default camera). Both check the preview
/// without driving a screen; `--map-snapshot` does the same for the map view.
enum Snapshot {
    static func runIfRequested() {
        let arguments = CommandLine.arguments
        if let at = arguments.firstIndex(of: "--snapshot") {
            let values = Array(arguments[(at + 1)...])
            guard values.count == 6, let frame = Int(values[4]) else {
                usage("--snapshot <zh> <base> <model> <anim|-> <frame> <out.png>")
            }
            let preview = load(zh: values[0], base: values[1], model: values[2], animation: values[3])
            guard let renderer = PreviewRenderer(playback: PreviewPlayback()) else { print("no Metal"); exit(1) }
            renderer.show(preview)
            guard let image = renderer.renderImage(width: 640, height: 480, frame: frame),
                  let destination = CGImageDestinationCreateWithURL(URL(fileURLWithPath: values[5]) as CFURL,
                                                                    "public.png" as CFString, 1, nil) else { exit(1) }
            CGImageDestinationAddImage(destination, image, nil)
            exit(CGImageDestinationFinalize(destination) ? 0 : 1)
        }
        if let at = arguments.firstIndex(of: "--map-snapshot") {
            mapSnapshot(Array(arguments[(at + 1)...]))
        }
        if let at = arguments.firstIndex(of: "--gif") {
            let values = Array(arguments[(at + 1)...])
            guard values.count == 6, let format = GifFormat(rawValue: values[4]) else {
                usage("--gif <zh> <base> <model> <anim> <square|wide> <out.gif>")
            }
            let preview = load(zh: values[0], base: values[1], model: values[2], animation: values[3])
            do {
                try GifExport.write(preview, camera: PreviewPlayback().exportCamera(), format: format,
                                    to: URL(fileURLWithPath: values[5]))
            } catch {
                print("gif: \(error)")
                exit(1)
            }
            print("gif: \(preview.frameCount) frames at \(preview.frameRate) fps")
            exit(0)
        }
    }

    /// `--map-snapshot <zh> <base> <map path> <out.png> [--top] [--look <x> <y> <distance> <yaw°> <pitch°>]
    /// [--size <w>x<h>] [--pick <x> <y>] [--no-markers]`: opens the map, waits for all its models, renders the
    /// default view (or top-down, or looking at a world point). --pick clicks at a point of the
    /// image (origin top left), prints what it selects and draws the selection box. --no-markers draws the map
    /// as the Markers checkbox off does (no waypoints, links or start labels): a picture of the map itself.
    private static func mapSnapshot(_ values: [String]) -> Never {
        let usageText = "--map-snapshot <zh> <base> <map path> <out.png> [--top] "
            + "[--look <x> <y> <distance> <yaw°> <pitch°>] [--size <w>x<h>] [--pick <x> <y>] [--no-markers]"
        guard values.count >= 4 else { usage(usageText) }
        var width = 1280, height = 800
        var top = false
        var pick: CGPoint?
        var look: [Float]?
        var showMarkers = true
        var i = 4
        while i < values.count {
            switch values[i] {
            case "--top": top = true
            case "--no-markers": showMarkers = false
            case "--size":
                let parts = (i + 1 < values.count ? values[i + 1] : "").split(separator: "x").compactMap { Int($0) }
                guard parts.count == 2 else { usage(usageText) }
                (width, height) = (parts[0], parts[1])
                i += 1
            case "--look":
                let numbers = values.dropFirst(i + 1).prefix(5).compactMap { Float($0) }
                guard numbers.count == 5 else { usage(usageText) }
                look = numbers
                i += 5
            case "--pick":
                guard i + 2 < values.count, let x = Double(values[i + 1]), let y = Double(values[i + 2]) else { usage(usageText) }
                pick = CGPoint(x: x, y: y)
                i += 2
            default: usage(usageText)
            }
            i += 1
        }
        let db = NSTemporaryDirectory() + "end-editor-map-snapshot.sqlite"
        guard end_editor_initialize(db), let reader = StoreReader(path: String(cString: end_editor_db_path())) else { exit(1) }
        let started = Date()
        for command in [editorCommand("game.open", values[0], values[1]), editorCommand("map.open", values[2])] {
            let result = String(cString: end_editor_send(command))
            guard result.isEmpty else { print("\(command): \(result)"); exit(1) }
            end_editor_update()
        }
        let opened = Date()
        while end_editor_pending_work() > 0 { end_editor_update() }
        guard let header = reader.mapHeader(), header.state == "ready" else {
            print("map: \(reader.mapHeader()?.state ?? "?") \(reader.mapHeader()?.message ?? "")")
            exit(1)
        }
        let scene = reader.mapScene()
        let models = reader.mapModels(after: 0)
        let textures = reader.mapModelTextures(after: 0).1
        print("map: \(header.name): \(header.message)")
        print(String(format: "timing: game + map %.2f s, models %.2f s", opened.timeIntervalSince(started),
                     Date().timeIntervalSince(opened)))
        print("models: \(models.filter(\.ready).count) of \(models.count) ready, \(textures.count) textures")
        for warning in reader.mapWarnings() { print("warning: \(warning)") }

        let state = MapViewState()
        state.showMarkers = showMarkers
        guard let renderer = MapRenderer(state: state) else { print("no Metal"); exit(1) }
        renderer.show(scene)
        renderer.add(models: models, textures: textures)
        if top { state.frame(scene, top: true) }
        if let look {
            state.target = SIMD3(look[0], look[1], scene.groundHeight(x: look[0], y: look[1]))
            state.distance = look[2]
            state.yaw = look[3] * .pi / 180
            state.pitch = look[4] * .pi / 180
        }
        if let pick {
            let size = CGSize(width: width, height: height)
            if let id = renderer.pick(at: pick, size: size), let object = scene.objects.first(where: { $0.id == id }) {
                renderer.overlay.selection = [id]
                print("pick: #\(id) \(object.templateName) (\(object.kind)) at \(object.position)")
                for property in reader.mapObjectProperties(of: id) {
                    print("   \(property.key) (\(property.type)) = \(property.value)")
                }
            } else {
                print("pick: nothing")
            }
        }
        guard let image = renderer.renderImage(width: width, height: height),
              let destination = CGImageDestinationCreateWithURL(URL(fileURLWithPath: values[3]) as CFURL,
                                                                "public.png" as CFString, 1, nil) else { exit(1) }
        CGImageDestinationAddImage(destination, image, nil)
        exit(CGImageDestinationFinalize(destination) ? 0 : 1)
    }

    private static func usage(_ text: String) -> Never {
        FileHandle.standardError.write("usage: \(text)\n".data(using: .utf8)!)
        exit(2)
    }

    private static func load(zh: String, base: String, model: String, animation: String) -> PreviewModel {
        let db = NSTemporaryDirectory() + "end-editor-snapshot.sqlite"
        guard end_editor_initialize(db), let reader = StoreReader(path: String(cString: end_editor_db_path())) else { exit(1) }
        var commands: [String] = []
        commands.append(editorCommand("game.open", zh, base))
        commands.append(editorCommand("model.open", model))
        if animation != "-" { commands.append(editorCommand("model.animation", animation)) }
        for command in commands {
            let result = String(cString: end_editor_send(command))
            guard result.isEmpty else { print("\(command): \(result)"); exit(1) }
            end_editor_update()
        }
        let header = reader.modelHeader()
        print("model: \(header?.state ?? "?") \(header?.message ?? "")")
        return reader.previewModel(withGeometry: true, keepingGeometryOf: PreviewModel())
    }
}

@main
struct EndEditorApp: App {
    @State private var model: EditorModel

    init() {
        // The command line's arguments are the editor's own (--ui-check-* and the folders and maps
        // they name), never documents to open. AppKit takes every argument that names an existing
        // file or folder as a file to open (an open-documents event instead of the open-application
        // one), and then SwiftUI's WindowGroup makes no window: the app ran without any.
        UserDefaults.standard.register(defaults: ["NSTreatUnknownArgumentsAsOpen": "NO"])
        // The checks and tools (--ui-check*, --perf, --snapshot, ...) press Play on their own: the games they start
        // inherit GENERALSX_NO_AUDIO=1 and stay silent (the game's -noaudio). A Play by a person keeps its sound.
        if CommandLine.arguments.dropFirst().contains(where: { $0.hasPrefix("--") }) {
            setenv("GENERALSX_NO_AUDIO", "1", 1)
        }
        // Before the model exists: the snapshot tools exit without a window, --perf sets defaults.
        Snapshot.runIfRequested()
        // `END Editor --find-game`: the Zero Hour folder a start opens, as the editor finds it (exit 3: none). The
        // arguments after it may set defaults for this run only (`-lastGameDir <folder>`).
        if CommandLine.arguments.dropFirst().first == "--find-game" {
            let found = EditorModel.initialGameDir()
            print("game folder: \(found ?? "none")")
            exit(found == nil ? 3 : 0)
        }
        PerfHarness.parseArguments()
        UICheck.parseArguments()
        MapObjectsCheck.parseArguments()
        ScriptsCheck.parseArguments()
        TriggersCheck.parseArguments()
        TriggerColorsCheck.parseArguments()
        PolygonTriggersCheck.parseArguments()
        WaterCheck.parseArguments()
        HeightsCheck.parseArguments()
        TexturesCheck.parseArguments()
        PassabilityCheck.parseArguments()
        NewMapCheck.parseArguments()
        MapPropertiesCheck.parseArguments()
        _model = State(initialValue: EditorModel())
    }
    var body: some Scene {
        WindowGroup("END Editor") {
            ContentView().environment(model).frame(minWidth: 1000, minHeight: 600)
        }
        .commands { MapCommands(model: model) }
    }
}

/// Undo, redo, copy, paste, duplicate, "Save Map" and "Save Map As…" for map edits. A text field being edited
/// keeps its own undo and pasteboard.
struct MapCommands: Commands {
    let model: EditorModel

    private var editingText: Bool { NSApp.keyWindow?.firstResponder is NSTextView }
    private func send(_ action: String) { NSApp.sendAction(Selector((action)), to: nil, from: nil) }

    var body: some Commands {
        CommandGroup(replacing: .undoRedo) {
            Button("Undo") {
                if editingText { NSApp.sendAction(Selector(("undo:")), to: nil, from: nil) } else { model.undo() }
            }
            .keyboardShortcut("z")
            Button("Redo") {
                if editingText { NSApp.sendAction(Selector(("redo:")), to: nil, from: nil) } else { model.redo() }
            }
            .keyboardShortcut("z", modifiers: [.command, .shift])
        }
        CommandGroup(replacing: .pasteboard) {
            Button("Copy") { if editingText { send("copy:") } else { model.copy() } }.keyboardShortcut("c")
            Button("Paste") { if editingText { send("paste:") } else { model.paste() } }.keyboardShortcut("v")
            // Not .disabled(!model.canEditMap): a Commands body does not follow the model's changes,
            // so the item stayed disabled; without a map the core refuses with a note.
            Button("Duplicate") { model.duplicate() }.keyboardShortcut("d")
            Button("Select All") { if editingText { send("selectAll:") } else { model.selectAll() } }.keyboardShortcut("a")
        }
        CommandGroup(replacing: .newItem) {
            Button("New Map…") { model.newMap() }
                .keyboardShortcut("n")
        }
        CommandGroup(replacing: .saveItem) {
            // Like Windows' Ctrl+S: over the opened or saved .endmap, else Save As (an EA map).
            Button("Save Map") { model.saveMap() }
                .keyboardShortcut("s")
            Button("Save Map As…") { model.saveMapAs() }
                .keyboardShortcut("s", modifiers: [.command, .shift])
        }
        CommandMenu("Map") {
            // Without a map the core refuses with a note (see Duplicate).
            Button("Map Properties…") { model.showMapProperties() }
            Button("Play Map") { model.playMap() }.keyboardShortcut("r")
            Button("Stop Game") { model.send("play.stop") }
        }
    }
}
