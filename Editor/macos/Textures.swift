// The texture tools of the placement bar (END-TERRAIN-EDITOR-DESIGN.md, phases T3 and T5): Paint, Fill, Eyedropper,
// Blend, Cliff texture and Passability (WorldBuilder's Tile and Big Tile, Flood Fill, Eyedropper and Auto Edge Out
// tools, Flood Fill's cliff mode and "Painting pathing info"), Paint's brush and the texture palette. The client only sends terrain.* commands and shows the store: the tool and the texture are the
// map_editor row's, the palette the terrain_textures rows (Terrain.ini's types, their swatches and "?" help), the
// texts of every "?" the core's (editor_terms, subject "terrain").
import SwiftUI

/// The texture tools' row of the placement bar: which tool, Paint's brush (round or square and its width, shared
/// with the height tools and the Passability brush; the feather is kept as it is), the texture Paint and Fill use
/// (a button that opens the palette), what the Passability brush paints (passable or impassable) and the "?" of each.
struct TextureToolOptions: View {
    @Environment(EditorModel.self) private var editor
    @State private var paletteShown = false

    private func help(_ term: String) -> String { editor.editorTerms["terrain/" + term]?.help ?? "" }

    static func number(_ value: Double) -> String {
        value == value.rounded() ? String(Int(value)) : String(format: "%g", value)
    }

    var body: some View {
        let state = editor.mapEditor
        let heights = state.heights
        let passability = state.tool == "passability"
        // Two lines: the tools with the tool's "?", then the tool's settings (six tools and the Passability brush's
        // settings do not fit on one line of the map's column).
        VStack(alignment: .leading, spacing: 4) {
            HStack(spacing: 10) {
                Picker("Texture tool", selection: Binding(get: { state.tool }, set: { editor.chooseTool($0) })) {
                    Text("Paint").tag("paint")
                    Text("Fill").tag("fill")
                    Text("Eyedropper").tag("eyedropper")
                    Text("Blend").tag("blend")
                    Text("Cliff texture").tag("cliff_texture")
                    Text("Passability").tag("passability")
                }
                .pickerStyle(.segmented)
                .labelsHidden()
                .fixedSize()
                .accessibilityIdentifier("textures.tool")
                switch state.tool {
                case "passability":
                    HelpMark(text: help("passability_brush"), id: "textures.help.passability_brush")
                case "cliff_texture":
                    HelpMark(text: help("cliff_texture"), id: "textures.help.cliff_texture")
                default:
                    HelpMark(text: help(state.tool), id: "textures.help.tool")
                }
            }
            HStack(spacing: 10) {
                if passability {
                    Picker("Passability mode", selection: Binding(get: { state.passabilityMode }, set: {
                        editor.send(editorCommand("terrain.passability_mode", $0))
                    })) {
                        Text("Impassable").tag("impassable")
                        Text("Passable").tag("passable")
                    }
                    .pickerStyle(.segmented)
                    .labelsHidden()
                    .fixedSize()
                    .accessibilityIdentifier("passability.mode")
                    HelpMark(text: help("passability_mode"), id: "textures.help.passability_mode")
                }
                if state.tool == "paint" || passability {
                    Picker("Brush", selection: Binding(get: { heights.brushShape }, set: {
                        editor.send("terrain.brush\t\($0)\t\(Self.number(heights.brushWidth))\t\(Self.number(heights.brushFeather))")
                    })) {
                        Text("Round").tag("round")
                        Text("Square").tag("square")
                    }
                    .pickerStyle(.segmented)
                    .labelsHidden()
                    .fixedSize()
                    .accessibilityIdentifier("textures.brushShape")
                    Text("Width")
                    CommitField(title: "Brush width", value: Self.number(heights.brushWidth), identifier: "textures.width") {
                        editor.send("terrain.brush\t\(heights.brushShape)\t\($0)\t\(Self.number(heights.brushFeather))")
                    }
                    .frame(width: 45)
                    HelpMark(text: help("brush"), id: "textures.help.brush")
                }
                if passability {
                    HelpMark(text: help("passability"), id: "textures.help.passability")
                } else {
                    if state.tool == "blend" {
                        HelpMark(text: help("blend_tile"), id: "textures.help.blendTile")
                    } else if state.tool == "cliff_texture" {
                        HelpMark(text: help("cliff_info"), id: "textures.help.cliff_info")
                    } else {
                        let chosen = editor.terrainTextures.first { $0.name == state.texture }
                        Button { paletteShown.toggle() } label: {
                            HStack(spacing: 5) {
                                TextureSwatch(name: state.texture, side: 16)
                                Text(state.texture.isEmpty ? "Choose a texture…" : state.texture).lineLimit(1)
                            }
                        }
                        .accessibilityIdentifier("textures.palette")
                        .help("The texture Paint and Fill use: the palette of Terrain.ini's textures")
                        .popover(isPresented: $paletteShown, arrowEdge: .top) {
                            TexturePalette { name in
                                editor.send(editorCommand("terrain.texture", name))
                                paletteShown = false
                            }
                        }
                        HelpMark(text: chosen?.help ?? help("texture"), id: "textures.help.texture")
                    }
                    HelpMark(text: help("texture_limits"), id: "textures.help.limits")
                }
            }
        }
    }
}

/// A texture's swatch: its 64 x 64 thumbnail, its mean color until the core read that, grey when neither is known.
struct TextureSwatch: View {
    @Environment(EditorModel.self) private var editor
    let name: String
    let side: CGFloat

    var body: some View {
        Group {
            if let image = editor.textureSwatches[name] {
                Image(decorative: image, scale: 1).resizable().interpolation(.medium)
            } else if let color = editor.terrainTextures.first(where: { $0.name == name })?.color, color >= 0 {
                Color(red: Double((color >> 16) & 0xff) / 255, green: Double((color >> 8) & 0xff) / 255,
                      blue: Double(color & 0xff) / 255)
            } else {
                Color.gray.opacity(0.3)
            }
        }
        .frame(width: side, height: side)
        .clipShape(RoundedRectangle(cornerRadius: 3))
    }
}

/// The palette: Terrain.ini's textures grouped by their Class like WorldBuilder's tree folders (the folder of the
/// texture in use open), each with its swatch, name and "?"; the one in use highlighted; RestrictConstruction marked;
/// those the game has no image of, and the BlendEdges ones, shown but not choosable.
struct TexturePalette: View {
    @Environment(EditorModel.self) private var editor
    let choose: (String) -> Void
    @State private var openClasses: Set<String> = []

    private func help(_ term: String) -> String { editor.editorTerms["terrain/" + term]?.help ?? "" }

    /// The classes in Terrain.ini's order of their first texture, with their textures.
    private var classes: [(name: String, textures: [TerrainTextureItem])] {
        var order: [String] = []
        var members: [String: [TerrainTextureItem]] = [:]
        for texture in editor.terrainTextures {
            if members[texture.terrainClass] == nil { order.append(texture.terrainClass) }
            members[texture.terrainClass, default: []].append(texture)
        }
        return order.map { ($0, members[$0] ?? []) }
    }

    var body: some View {
        let current = editor.mapEditor.texture
        VStack(alignment: .leading, spacing: 6) {
            HStack(spacing: 6) {
                Text("Textures by Class").font(.headline)
                HelpMark(text: help("texture_class"), id: "textures.help.class")
                Spacer()
                Image(systemName: "nosign").foregroundStyle(.orange)
                Text("RestrictConstruction").font(.caption)
                HelpMark(text: help("restrict_construction"), id: "textures.help.restrictConstruction")
                Text("BlendEdges").font(.caption).foregroundStyle(.secondary)
                HelpMark(text: help("blend_edges"), id: "textures.help.blendEdges")
            }
            Divider()
            ScrollViewReader { scroller in
                ScrollView {
                    VStack(alignment: .leading, spacing: 2) {
                        ForEach(classes, id: \.name) { group in
                            let open = openClasses.contains(group.name)
                            Button {
                                if open { openClasses.remove(group.name) } else { openClasses.insert(group.name) }
                            } label: {
                                HStack(spacing: 4) {
                                    Image(systemName: open ? "chevron.down" : "chevron.right").frame(width: 12)
                                    Image(systemName: "folder")
                                    Text(group.name.isEmpty ? "(no Class)" : group.name).fontWeight(.medium)
                                    Text("\(group.textures.count)").foregroundStyle(.secondary)
                                    Spacer()
                                }
                                .contentShape(Rectangle())
                            }
                            .buttonStyle(.plain)
                            .accessibilityIdentifier("textures.class.\(group.name)")
                            if open {
                                ForEach(group.textures) { texture in
                                    TexturePaletteRow(texture: texture, chosen: texture.name == current, choose: choose)
                                        .padding(.leading, 18)
                                        .id(texture.name)
                                }
                            }
                        }
                    }
                    .padding(.trailing, 6)
                }
                .onAppear {
                    if let chosen = editor.terrainTextures.first(where: { $0.name == current }) {
                        openClasses.insert(chosen.terrainClass)
                        DispatchQueue.main.async { scroller.scrollTo(chosen.name, anchor: .center) }
                    }
                }
            }
        }
        .padding(12)
        .frame(width: 400, height: 460)
    }
}

/// One texture of the palette: a button with its swatch and name (disabled when it cannot be painted) and its "?".
struct TexturePaletteRow: View {
    let texture: TerrainTextureItem
    let chosen: Bool
    let choose: (String) -> Void

    var body: some View {
        HStack(spacing: 6) {
            Button { choose(texture.name) } label: {
                HStack(spacing: 6) {
                    TextureSwatch(name: texture.name, side: 28)
                        .overlay(RoundedRectangle(cornerRadius: 3).stroke(chosen ? Color.accentColor : .clear, lineWidth: 2))
                    VStack(alignment: .leading, spacing: 0) {
                        Text(texture.name).fontWeight(chosen ? .semibold : .regular).lineLimit(1)
                        Text(texture.blendEdges ? "BlendEdges" : texture.available ? texture.texture : "no image in the game")
                            .font(.caption2).foregroundStyle(.secondary).lineLimit(1)
                    }
                    if texture.restrictConstruction {
                        Image(systemName: "nosign").foregroundStyle(.orange).help("RestrictConstruction")
                    }
                    Spacer(minLength: 0)
                }
                .padding(3)
                .background(chosen ? Color.accentColor.opacity(0.18) : .clear, in: RoundedRectangle(cornerRadius: 5))
                .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .disabled(!texture.paintable)
            .opacity(texture.paintable ? 1 : 0.45)
            .accessibilityIdentifier("textures.item.\(texture.name)")
            HelpMark(text: texture.help, id: "textures.help.\(texture.name)")
        }
    }
}
