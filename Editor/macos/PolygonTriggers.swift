// The open map's polygon triggers (the engine's PolygonTrigger: what scripts call a trigger area and
// END triggers area("Name"), and the water areas and rivers): the layer on the map view, the list with
// search, the selected one's name, kind, flags and points, the polygon tool. The core decides
// everything (polygon.* commands, placement.polygon, map.press with a pick radius); this file reads
// the store's map_polygons, map_polygon_points, map_polygon_draft and polygon_trigger_terms and shows
// them. Every engine term has a "?" with the core's help.
import SwiftUI

/// A polygon trigger of the open map (map_polygons with its points). `id` is its id in the map
/// (m_triggerID), what the polygon.* commands take.
struct MapPolygonTrigger: Identifiable, Equatable {
    var id: Int64
    var position: Int
    var name: String
    var layer: String
    var kind: String  // "area", "water", "river"
    var water: Bool
    var river: Bool
    var riverStart: Int
    var added: Bool
    var changed: Bool
    var bounds: SIMD4<Float>  // x0 y0 x1 y1
    var points: [SIMD3<Float>]
    var indices: [UInt32]  // the core's triangles over the points: how it is filled

    var center: SIMD2<Float> { SIMD2((bounds.x + bounds.z) / 2, (bounds.y + bounds.w) / 2) }
    var kindTitle: String {
        switch kind {
        case "water": return "Water area"
        case "river": return "River"
        default: return "Area"
        }
    }
}

/// The "?" help of a polygon trigger term (polygon_trigger_terms).
struct PolygonTriggerTerm: Equatable {
    var term: String
    var title: String
    var help: String
}

/// The map_editor row's polygon trigger columns and the points being drawn (map_polygon_draft).
struct PolygonTriggerEditorState: Equatable {
    /// The layer (polygon.show, the "Polygon triggers" checkbox).
    var shown = false
    /// Drawn: the layer or the polygon tool (the core's polygons_visible); the selected one is drawn either way.
    var visible = false
    var selected: Int64?
    var point = -1
    var press = SIMD2<Float>(0, 0)
    var draft: [SIMD2<Float>] = []
    /// The water areas' outlines drawn: every polygon trigger is, or the water tool is the tool (water_areas_visible).
    var waterVisible = false
    /// The water tool: "area" (right clicks draw a water area) or "fill" (a right click traces one), and the
    /// height (whole world units) a new water area gets.
    var waterMode = "area"
    var waterHeight = 7
}

extension StoreReader {
    func mapPolygonTriggers() -> [MapPolygonTrigger] {
        var result: [MapPolygonTrigger] = []
        rows("""
            SELECT trigger_id, position, name, layer, kind, water, river, river_start, added, changed, x0, y0, x1, y1, indices
            FROM map_polygons ORDER BY position
            """) { s in
            let indexData = Self.blob(s, 14)
            result.append(MapPolygonTrigger(
                id: sqlite3_column_int64(s, 0), position: Int(sqlite3_column_int(s, 1)), name: Self.text(s, 2),
                layer: Self.text(s, 3), kind: Self.text(s, 4), water: sqlite3_column_int(s, 5) != 0,
                river: sqlite3_column_int(s, 6) != 0, riverStart: Int(sqlite3_column_int(s, 7)),
                added: sqlite3_column_int(s, 8) != 0, changed: sqlite3_column_int(s, 9) != 0,
                bounds: SIMD4(Float(sqlite3_column_double(s, 10)), Float(sqlite3_column_double(s, 11)),
                              Float(sqlite3_column_double(s, 12)), Float(sqlite3_column_double(s, 13))),
                points: [], indices: indexData.withUnsafeBytes { Array($0.bindMemory(to: UInt32.self)) }))
        }
        var byId: [Int64: Int] = [:]
        for (index, polygon) in result.enumerated() { byId[polygon.id] = index }
        rows("SELECT trigger_id, x, y, z FROM map_polygon_points ORDER BY trigger_id, position") { s in
            guard let index = byId[sqlite3_column_int64(s, 0)] else { return }
            result[index].points.append(SIMD3(Float(sqlite3_column_int(s, 1)), Float(sqlite3_column_int(s, 2)),
                                              Float(sqlite3_column_int(s, 3))))
        }
        return result
    }

    func polygonTriggerTerms() -> [String: PolygonTriggerTerm] {
        var result: [String: PolygonTriggerTerm] = [:]
        rows("SELECT term, title, help FROM polygon_trigger_terms ORDER BY id") { s in
            let term = PolygonTriggerTerm(term: Self.text(s, 0), title: Self.text(s, 1), help: Self.text(s, 2))
            result[term.term] = term
        }
        return result
    }

    func polygonTriggerEditor() -> PolygonTriggerEditorState {
        var result = PolygonTriggerEditorState()
        rows("""
            SELECT polygons_shown, polygons_visible, polygon_selected, polygon, polygon_point, polygon_press_x,
                   polygon_press_y, water_areas_visible, water_mode, water_height
            FROM map_editor WHERE id = 1
            """) { s in
            result.shown = sqlite3_column_int(s, 0) != 0
            result.visible = sqlite3_column_int(s, 1) != 0
            result.selected = sqlite3_column_int(s, 2) != 0 ? sqlite3_column_int64(s, 3) : nil
            result.point = Int(sqlite3_column_int(s, 4))
            result.press = SIMD2(Float(sqlite3_column_double(s, 5)), Float(sqlite3_column_double(s, 6)))
            result.waterVisible = sqlite3_column_int(s, 7) != 0
            result.waterMode = Self.text(s, 8)
            result.waterHeight = Int(sqlite3_column_int(s, 9))
        }
        rows("SELECT x, y FROM map_polygon_draft ORDER BY id") { s in
            result.draft.append(SIMD2(Float(sqlite3_column_double(s, 0)), Float(sqlite3_column_double(s, 1))))
        }
        return result
    }

    /// The water areas again (map_water): they follow their polygon triggers' points.
    func mapWater() -> [(vertices: Data, indices: Data)] {
        var water: [(vertices: Data, indices: Data)] = []
        rows("SELECT vertices, indices FROM map_water ORDER BY id") { s in water.append((Self.blob(s, 0), Self.blob(s, 1))) }
        return water
    }
}

/// A polygon trigger term's "?" (the core's help text).
struct PolygonTriggerHelpMark: View {
    @Environment(EditorModel.self) private var editor
    let term: String
    /// Its accessibility id; "polygon.help.<term>" when none is given.
    var id: String?

    var body: some View {
        if let help = editor.polygonTriggerTerms[term] {
            HelpMark(text: help.help, id: id ?? "polygon.help.\(term)")
        }
    }
}

/// The polygon triggers of the open map, in the inspector column while they are drawn (the layer or the
/// polygon tool) or one is selected: a search
/// field and the list (name, kind, points; purple when this edit session added or changed it), and the
/// selected one's name (Return renames it), kind, flags, layer, id and points, Frame and Delete.
struct PolygonTriggerPanel: View {
    @Environment(EditorModel.self) private var editor
    let frame: (MapPolygonTrigger) -> Void
    @State private var search = ""

    /// Every polygon trigger while they are drawn; with only the water areas drawn (the water tool), those.
    private var listed: [MapPolygonTrigger] {
        let polygons = editor.polygonTriggerEditor
        guard !polygons.visible && polygons.waterVisible else { return editor.mapScene.polygonTriggers }
        return editor.mapScene.polygonTriggers.filter { $0.water }
    }

    private var shown: [MapPolygonTrigger] {
        let query = search.trimmingCharacters(in: .whitespaces)
        guard !query.isEmpty else { return listed }
        return listed.filter { $0.name.localizedCaseInsensitiveContains(query) }
    }

    var body: some View {
        let selected = editor.polygonTriggerEditor.selected
        // In a scroll view, the list of a fixed height: the column never asks for more height than the
        // window has (a small screen's window would be pushed out of its layout).
        ScrollView {
        VStack(alignment: .leading, spacing: 8) {
            HStack {
                let waterOnly = !editor.polygonTriggerEditor.visible && editor.polygonTriggerEditor.waterVisible
                Text(waterOnly ? "Water areas" : "Polygon triggers").font(.headline)
                PolygonTriggerHelpMark(term: waterOnly ? "water" : "polygon_trigger")
                Spacer()
                Text("\(listed.count)").foregroundStyle(.secondary)
                    .accessibilityIdentifier("polygons.count")
            }
            TextField("Search", text: $search).textFieldStyle(.roundedBorder)
                .accessibilityIdentifier("polygons.search")
            List(shown, selection: Binding(get: { selected }, set: { id in
                editor.send("polygon.select" + (id.map { "\t\($0)" } ?? ""))
            })) { polygon in
                HStack {
                    Text(polygon.name.isEmpty ? "(no name)" : polygon.name)
                        .foregroundStyle(polygon.changed ? mapPurple : Color.primary)
                        .accessibilityIdentifier("polygons.row.\(polygon.id)")
                    Spacer()
                    Text(polygon.kindTitle).font(.caption).foregroundStyle(.secondary)
                    Text("\(polygon.points.count)").font(.caption.monospacedDigit()).foregroundStyle(.secondary)
                }
                .tag(polygon.id)
            }
            // A double click frames it (the list's primary action keeps a single click selecting).
            .contextMenu(forSelectionType: Int64.self, menu: { _ in }, primaryAction: { ids in
                if let id = ids.first, let polygon = editor.mapScene.polygonTriggers.first(where: { $0.id == id }) {
                    frame(polygon)
                }
            })
            .frame(height: 200)
            .accessibilityIdentifier("polygons.list")
            if let id = selected, let polygon = editor.mapScene.polygonTriggers.first(where: { $0.id == id }) {
                PolygonTriggerDetail(polygon: polygon, frame: frame)
            } else {
                Text("Select one in the list or click it on the map. The Polygon Trigger tool of the bar draws a new one: "
                     + "right-click its points, then its first point.")
                    .font(.caption).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
            }
        }
        .padding(10)
        }
    }
}

/// The selected polygon trigger: its name (Return renames it; unique like WorldBuilder's), what kind it
/// is, the water and river flags (shown, not changed), its layer, id and points.
struct PolygonTriggerDetail: View {
    @Environment(EditorModel.self) private var editor
    let polygon: MapPolygonTrigger
    let frame: (MapPolygonTrigger) -> Void

    var body: some View {
        let purple = polygon.changed ? mapPurple : Color.primary
        VStack(alignment: .leading, spacing: 6) {
            Divider()
            HStack {
                Text("Name").foregroundStyle(purple)
                CommitField(title: "Name", value: polygon.name, identifier: "polygons.name") { name in
                    editor.send(editorCommand("polygon.rename", "\(polygon.id)", name))
                }
            }
            HStack(spacing: 4) {
                Text("Kind")
                Text(polygon.kindTitle).foregroundStyle(.secondary).accessibilityIdentifier("polygons.kind")
                PolygonTriggerHelpMark(term: polygon.kind)
            }
            HStack(spacing: 10) {
                Toggle("Water", isOn: .constant(polygon.water)).disabled(true)
                    .accessibilityIdentifier("polygons.water")
                PolygonTriggerHelpMark(term: "water")
                Toggle("River", isOn: .constant(polygon.river)).disabled(true)
                    .accessibilityIdentifier("polygons.river")
                PolygonTriggerHelpMark(term: "river")
            }
            if polygon.river {
                HStack(spacing: 4) {
                    Text("River start: point \(polygon.riverStart)").foregroundStyle(.secondary)
                    PolygonTriggerHelpMark(term: "river_start")
                }
            } else if polygon.water {
                // The water's height on every point (water.height); Return sets it.
                HStack(spacing: 4) {
                    Text("Height").foregroundStyle(purple)
                    PolygonTriggerHelpMark(term: "water_height")
                    CommitField(title: "Height", value: String(format: "%.0f", polygon.points.first?.z ?? 0),
                                identifier: "polygons.waterHeight") { height in
                        editor.send(editorCommand("water.height", polygon.name, height))
                    }
                    .frame(width: 70)
                }
            }
            HStack(spacing: 4) {
                Text("Layer: " + (polygon.layer.isEmpty ? "none" : polygon.layer)).foregroundStyle(.secondary)
                PolygonTriggerHelpMark(term: "layer")
                Spacer()
                Text("Id \(polygon.id)").foregroundStyle(.secondary).accessibilityIdentifier("polygons.id")
                PolygonTriggerHelpMark(term: "id")
            }
            Text(polygon.added ? "Added in this session" : polygon.changed ? "Changed in this session" : "As the map has it")
                .font(.caption).foregroundStyle(polygon.changed ? mapPurple : Color.secondary)
            Text("Points (x, y, height)").font(.caption).foregroundStyle(purple)
            VStack(alignment: .leading, spacing: 1) {
                    ForEach(Array(polygon.points.enumerated()), id: \.offset) { index, point in
                        let selectedPoint = editor.polygonTriggerEditor.point == index
                        Text(String(format: "%d:  %.0f, %.0f, %.0f", index, point.x, point.y, point.z))
                            .font(.caption.monospacedDigit())
                            .foregroundStyle(selectedPoint ? Color.accentColor : Color.primary)
                            .onTapGesture { editor.send("polygon.select\t\(polygon.id)\t\(index)") }
                    }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
            .accessibilityIdentifier("polygons.points")
            Text("On the map: drag a point to move it, drag an edge to add a point there, drag inside to move it all; "
                 + "Delete removes the point clicked last, else the polygon trigger.")
                .font(.caption2).foregroundStyle(.tertiary).fixedSize(horizontal: false, vertical: true)
            HStack {
                Button("Frame") { frame(polygon) }.accessibilityIdentifier("polygons.frame")
                Spacer()
                Button("Delete", role: .destructive) { editor.send("polygon.delete\t\(polygon.id)") }
                    .accessibilityIdentifier("polygons.delete")
            }
        }
    }
}
