import AppKit
import MetalKit
import SwiftUI
import simd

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
                    MapSideFilter()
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
                ObjectForSidePicker(objects: objects)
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
