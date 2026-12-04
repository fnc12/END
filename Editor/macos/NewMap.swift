// File > New Map… (END-TERRAIN-EDITOR-DESIGN.md, phase T1): the sheet sends map.new and nothing else. The
// core builds the map from the game's data (its sizes, lighting, sides and water), saves it as
// <Maps>/<name>/<name>.endmap and opens it; the defaults, the size presets and the textures are the
// core's (the new_map and terrain_textures tables), the "?" help its editor_terms.
import SwiftUI

/// The new_map row: what the sheet starts with and offers.
struct NewMapDefaults: Equatable {
    var width = 100, height = 100, border = 30
    var baseHeight = 10.0
    var texture = ""
    var startPositions = 2, waterHeight = 0, sides = 0, largestSide = 0
    var sizePresets: [Int] = []

    /// The sizes offered with this border: the presets that fit inside the largest side (the whole map with its
    /// border, 1024) and the largest playable side itself.
    func sizes(border: Int) -> [Int] {
        let largest = max(0, largestSide - 2 * max(0, border))
        return sizePresets.filter { $0 < largest } + (largest > 0 ? [largest] : [])
    }
}

/// A Terrain.ini type (terrain_textures).
struct TerrainTextureItem: Hashable, Identifiable {
    let name: String
    let texture: String
    let terrainClass: String
    let restrictConstruction: Bool
    let available: Bool
    var id: String { name }
}

extension StoreReader {
    func newMapDefaults() -> NewMapDefaults? {
        var result: NewMapDefaults?
        rows("""
            SELECT width, height, border, base_height, texture, start_positions, water_height, sides, largest_side,
                   size_presets FROM new_map WHERE id = 1
            """) { s in
            result = NewMapDefaults(width: Int(sqlite3_column_int(s, 0)), height: Int(sqlite3_column_int(s, 1)),
                                    border: Int(sqlite3_column_int(s, 2)), baseHeight: sqlite3_column_double(s, 3),
                                    texture: Self.text(s, 4), startPositions: Int(sqlite3_column_int(s, 5)),
                                    waterHeight: Int(sqlite3_column_int(s, 6)), sides: Int(sqlite3_column_int(s, 7)),
                                    largestSide: Int(sqlite3_column_int(s, 8)),
                                    sizePresets: Self.text(s, 9).split(separator: ",").compactMap { Int($0) })
        }
        return result
    }

    func terrainTextures() -> [TerrainTextureItem] {
        var result: [TerrainTextureItem] = []
        rows("SELECT name, texture, terrain_class, restrict_construction, available FROM terrain_textures ORDER BY id") { s in
            result.append(TerrainTextureItem(name: Self.text(s, 0), texture: Self.text(s, 1), terrainClass: Self.text(s, 2),
                                             restrictConstruction: sqlite3_column_int(s, 3) != 0,
                                             available: sqlite3_column_int(s, 4) != 0))
        }
        return result
    }
}

/// File > New Map… (⌘N): name, size, border, base height, texture and start positions of a new map.
struct NewMapSheet: View {
    @Environment(EditorModel.self) private var editor
    @Environment(\.dismiss) private var dismiss
    @State private var name = "New Map"
    // As typed: read when Create is pressed (a number field commits only when it loses focus).
    @State private var width = "100"
    @State private var height = "100"
    @State private var border = "30"
    @State private var baseHeight = "10"
    @State private var texture = ""
    @State private var startPositions = 2
    @State private var sent = false

    private var target: String {
        editor.userMapsFolder.appendingPathComponent(name, isDirectory: true).appendingPathComponent(name + ".endmap").path
    }

    private func help(_ term: String) -> String { editor.editorTerms[term]?.help ?? "" }

    private var textures: [TerrainTextureItem] { editor.terrainTextures.filter(\.available) }

    var body: some View {
        let defaults = editor.newMapDefaults
        VStack(alignment: .leading, spacing: 10) {
            Text("New Map").font(.headline)
            TextField("Name of the map", text: $name)
                .textFieldStyle(.roundedBorder)
                .frame(width: 420)
                .accessibilityIdentifier("newMap.name")
            Grid(alignment: .leading, horizontalSpacing: 8, verticalSpacing: 8) {
                GridRow {
                    Text("Size (cells)")
                    HStack {
                        TextField("Width", text: $width)
                            .frame(width: 64).accessibilityIdentifier("newMap.width")
                        Text("×")
                        TextField("Height", text: $height)
                            .frame(width: 64).accessibilityIdentifier("newMap.height")
                        Menu("Sizes") {
                            let sizes = defaults.sizes(border: Int(border.trimmingCharacters(in: .whitespaces)) ?? defaults.border)
                            ForEach(sizes, id: \.self) { side in
                                Button(side == sizes.last ? "\(side) × \(side) (the largest)" : "\(side) × \(side)") {
                                    width = String(side)
                                    height = String(side)
                                }
                            }
                        }
                        .fixedSize()
                        .accessibilityIdentifier("newMap.sizes")
                        HelpMark(text: help("size"), id: "newMap.help.size")
                    }
                }
                GridRow {
                    Text("Border (cells)")
                    HStack {
                        TextField("Border", text: $border)
                            .frame(width: 64).accessibilityIdentifier("newMap.border")
                        HelpMark(text: help("border"), id: "newMap.help.border")
                    }
                }
                GridRow {
                    Text("Base height")
                    HStack {
                        TextField("Base height", text: $baseHeight)
                            .frame(width: 64).accessibilityIdentifier("newMap.baseHeight")
                        Text("world units (0 to 159.375)").font(.caption).foregroundStyle(.secondary)
                        HelpMark(text: help("base_height"), id: "newMap.help.baseHeight")
                    }
                }
                GridRow {
                    Text("Texture")
                    HStack {
                        Picker("Texture", selection: $texture) {
                            ForEach(textures) { item in
                                Text(item.name + "  (" + item.terrainClass + (item.restrictConstruction ? ", no building" : "") + ")")
                                    .tag(item.name)
                            }
                        }
                        .labelsHidden()
                        .frame(width: 300)
                        .accessibilityIdentifier("newMap.texture")
                        HelpMark(text: help("texture"), id: "newMap.help.texture")
                    }
                }
                GridRow {
                    Text("Start positions")
                    HStack {
                        Picker("Start positions", selection: $startPositions) {
                            ForEach(2...8, id: \.self) { Text("\($0)").tag($0) }
                        }
                        .labelsHidden()
                        .frame(width: 64)
                        .accessibilityIdentifier("newMap.startPositions")
                        HelpMark(text: help("start_positions"), id: "newMap.help.startPositions")
                    }
                }
            }
            VStack(alignment: .leading, spacing: 4) {
                HStack(spacing: 4) {
                    Text("Default Water at \(defaults.waterHeight) world units over the whole map")
                    HelpMark(text: help("default_water"), id: "newMap.help.defaultWater")
                }
                HStack(spacing: 4) {
                    Text("\(defaults.sides) sides: neutral, PlyrCivilian and a Skirmish side per playable faction")
                    HelpMark(text: help("sides"), id: "newMap.help.sides")
                }
                HStack(spacing: 4) {
                    Text("Lighting and time of day from the game's GameData.ini")
                    HelpMark(text: help("lighting"), id: "newMap.help.lighting")
                }
                Text("Saved in the game's Maps folder: " + target)
                    .fixedSize(horizontal: false, vertical: true)
            }
            .font(.caption).foregroundStyle(.secondary)
            let exists = FileManager.default.fileExists(atPath: target)
            if exists {
                Text("\(name) already exists in the Maps folder. Replace it?")
                    .font(.caption).foregroundStyle(.orange)
                    .accessibilityIdentifier("newMap.conflict")
            }
            if sent && editor.mapEditor.noteKind == "error" && !editor.mapEditor.note.isEmpty {
                Text(editor.mapEditor.note).font(.caption).foregroundStyle(.red)
                    .fixedSize(horizontal: false, vertical: true)
                    .accessibilityIdentifier("newMap.error")
            }
            HStack {
                Spacer()
                Button("Cancel", role: .cancel) { dismiss() }
                    .keyboardShortcut(.cancelAction)
                    .accessibilityIdentifier("newMap.cancel")
                Button(exists ? "Replace" : "Create") { create(replace: exists) }
                    .keyboardShortcut(.defaultAction)
                    .disabled(name.trimmingCharacters(in: .whitespaces).isEmpty || texture.isEmpty)
                    .accessibilityIdentifier("newMap.create")
            }
        }
        .padding(16)
        .onAppear {
            width = String(defaults.width)
            height = String(defaults.height)
            border = String(defaults.border)
            baseHeight = defaults.baseHeight.formatted(.number.grouping(.never).locale(Locale(identifier: "en_US_POSIX")))
            startPositions = defaults.startPositions
            texture = defaults.texture
        }
        // Made and opened: the map row is the new map, ready.
        .onChange(of: editor.mapEdit.savedPath) {
            if sent && editor.mapEdit.savedPath == target { dismiss() }
        }
    }

    private func create(replace: Bool) {
        sent = true
        // The numbers as typed (a comma read as the decimal point): the core checks them and says why not.
        editor.createMap(name: name, width: width.trimmingCharacters(in: .whitespaces),
                         height: height.trimmingCharacters(in: .whitespaces),
                         border: border.trimmingCharacters(in: .whitespaces),
                         baseHeight: baseHeight.trimmingCharacters(in: .whitespaces).replacingOccurrences(of: ",", with: "."),
                         texture: texture, startPositions: startPositions, replace: replace)
    }
}
