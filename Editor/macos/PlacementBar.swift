import AppKit
import SwiftUI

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
