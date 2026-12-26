import SwiftUI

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
