// The open map's properties (Map > Map Properties…): its name in the game's map list (WorldInfo's
// mapName, the label of a string), the other WorldInfo values, its strings (map.str): add, change,
// delete, and its slot rules (MapSlotRulesSection). The core decides everything (map.world_info.*, map.str.*; one undo step each); this file
// reads the store's map_properties, map_world_info, map_strings and editor_terms and shows them. Every
// engine term has a "?" with the core's help.
import SwiftUI

/// map_properties: the map's name as the game's map list shows it.
struct MapNameInfo: Equatable {
    var mapName = ""
    var listName = ""
    var listNameSource = ""  // "map.str", "game", "missing", "file"
    var startPositions = 0
    var purple = false
}

/// A value of the map's WorldInfo (map_world_info).
struct WorldInfoItem: Equatable, Hashable {
    var key: String, type: String, value: String
}

/// An entry of the map's map.str (map_strings).
struct MapStringItem: Equatable, Hashable, Identifiable {
    var label: String, text: String, gameLabel: Bool, usedBy: String
    var id: String { label }
}

/// The "?" help of a term the editor shows (editor_terms).
struct EditorTerm: Equatable {
    var subject: String, term: String, title: String, help: String
}

/// What the Map Properties sheet shows.
struct MapPropertiesData: Equatable {
    var revision: Int64 = -1
    var name = MapNameInfo()
    var worldInfo: [WorldInfoItem] = []
    var strings: [MapStringItem] = []
    var slotRules = MapSlotRulesData()
}

extension StoreReader {
    /// The map row's properties_revision: grows when map_properties, map_world_info or map_strings change.
    func propertiesRevision() -> Int64 {
        var revision: Int64 = -1
        rows("SELECT properties_revision FROM map WHERE id = 1") { s in revision = sqlite3_column_int64(s, 0) }
        return revision
    }

    func mapProperties() -> MapPropertiesData {
        var result = MapPropertiesData()
        result.revision = propertiesRevision()
        rows("SELECT map_name, list_name, list_name_source, start_positions, purple FROM map_properties WHERE id = 1") { s in
            result.name = MapNameInfo(mapName: Self.text(s, 0), listName: Self.text(s, 1), listNameSource: Self.text(s, 2),
                                      startPositions: Int(sqlite3_column_int(s, 3)), purple: sqlite3_column_int(s, 4) != 0)
        }
        rows("SELECT key, type, value FROM map_world_info ORDER BY position") { s in
            result.worldInfo.append(WorldInfoItem(key: Self.text(s, 0), type: Self.text(s, 1), value: Self.text(s, 2)))
        }
        rows("SELECT label, text, game_label, used_by FROM map_strings ORDER BY position") { s in
            result.strings.append(MapStringItem(label: Self.text(s, 0), text: Self.text(s, 1),
                                                gameLabel: sqlite3_column_int(s, 2) != 0, usedBy: Self.text(s, 3)))
        }
        result.slotRules = mapSlotRules()
        return result
    }

    func editorTerms() -> [String: EditorTerm] {
        var result: [String: EditorTerm] = [:]
        rows("SELECT subject, term, title, help FROM editor_terms ORDER BY id") { s in
            let term = EditorTerm(subject: Self.text(s, 0), term: Self.text(s, 1), title: Self.text(s, 2), help: Self.text(s, 3))
            // By "subject/term" (two subjects may name a term alike: new_map's and terrain's "texture"), and by the
            // bare term: the first row of that name.
            result[term.subject + "/" + term.term] = term
            if result[term.term] == nil { result[term.term] = term }
        }
        return result
    }
}

/// Map > Map Properties…: the map's name and its strings.
struct MapPropertiesSheet: View {
    @Environment(EditorModel.self) private var editor
    @Environment(\.dismiss) private var dismiss
    @State private var mapName = ""
    @State private var label = ""
    @State private var text = ""

    private var properties: MapPropertiesData { editor.mapProperties }

    private func help(_ term: String) -> String { editor.editorTerms[term]?.help ?? "" }

    private func title(_ term: String) -> String { editor.editorTerms[term]?.title ?? term }

    private var sourceText: String {
        switch properties.name.listNameSource {
        case "map.str": return "from this map's strings"
        case "game": return "from the game's string table"
        case "missing": return "the label has no string: the game shows MISSING"
        default: return "the file name: no mapName"
        }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text("Map Properties").font(.headline)
            HStack {
                Text(title("map_name"))
                HelpMark(text: help("map_name"), id: "properties.help.map_name")
            }
            HStack {
                TextField("MAP:MyMapName", text: $mapName)
                    .foregroundStyle(properties.name.purple ? triggerPurple : .primary)
                    .accessibilityIdentifier("properties.mapName")
                    .onSubmit { setName() }
                Button("Set") { setName() }
                    .disabled(mapName.isEmpty || mapName == properties.name.mapName)
                    .accessibilityIdentifier("properties.setName")
                Button("Remove") { editor.send(editorCommand("map.world_info.unset", "mapName")) }
                    .disabled(properties.name.mapName.isEmpty)
                    .accessibilityIdentifier("properties.removeName")
            }
            HStack(alignment: .firstTextBaseline) {
                Text(title("list_name") + ":")
                Text(properties.name.listName).bold()
                    .accessibilityIdentifier("properties.listName")
                Text("(\(sourceText))").foregroundStyle(properties.name.listNameSource == "missing" ? .red : .secondary)
                    .accessibilityIdentifier("properties.listNameSource")
                HelpMark(text: help("list_name"), id: "properties.help.list_name")
            }
            if properties.name.listNameSource == "missing" {
                Button("Add \(properties.name.mapName) to the map's strings…") {
                    label = properties.name.mapName
                    text = ""
                }
                .accessibilityIdentifier("properties.addNameString")
            }
            DisclosureGroup {
                VStack(alignment: .leading, spacing: 2) {
                    ForEach(properties.worldInfo, id: \.self) { item in
                        Text("\(item.key) = \(item.value)  (\(item.type))").font(.caption.monospaced())
                    }
                }
                .accessibilityIdentifier("properties.worldInfo")
            } label: {
                HStack {
                    Text("\(title("world_info")): \(properties.worldInfo.count) values")
                    HelpMark(text: help("world_info"), id: "properties.help.world_info")
                }
            }
            Divider()
            HStack {
                Text("\(title("map_str")): \(properties.strings.count)").font(.subheadline.bold())
                    .accessibilityIdentifier("properties.stringCount")
                HelpMark(text: help("map_str"), id: "properties.help.map_str")
            }
            ScrollView {
                VStack(alignment: .leading, spacing: 4) {
                    ForEach(properties.strings) { item in
                        HStack(alignment: .top) {
                            Button {
                                label = item.label
                                text = item.text
                            } label: {
                                VStack(alignment: .leading, spacing: 1) {
                                    Text(item.label).foregroundStyle(triggerPurple).font(.body.monospaced())
                                    Text(item.text).lineLimit(3)
                                    if !item.usedBy.isEmpty {
                                        Text("used by: \(item.usedBy)").font(.caption).foregroundStyle(.secondary)
                                    }
                                    if item.gameLabel {
                                        Text("The game's string table has this label: the game shows its own text")
                                            .font(.caption).foregroundStyle(.red)
                                    }
                                }
                                .frame(maxWidth: .infinity, alignment: .leading)
                            }
                            .buttonStyle(.plain)
                            .accessibilityIdentifier("properties.string.\(item.label)")
                            Button("Delete", role: .destructive) { editor.send(editorCommand("map.str.delete", item.label)) }
                                .accessibilityIdentifier("properties.string.delete.\(item.label)")
                        }
                    }
                }
            }
            .frame(minHeight: 80, maxHeight: 220)
            HStack(alignment: .top) {
                TextField("Label (MAP:...)", text: $label)
                    .frame(width: 200)
                    .accessibilityIdentifier("properties.stringLabel")
                TextField("Text", text: $text)
                    .accessibilityIdentifier("properties.stringText")
                    .onSubmit { if !label.isEmpty { editor.send(editorCommand("map.str.set", label, text)) } }
                Button(properties.strings.contains { $0.label.lowercased() == label.lowercased() } ? "Change" : "Add") {
                    editor.send(editorCommand("map.str.set", label, text))
                }
                .disabled(label.isEmpty)
                .accessibilityIdentifier("properties.stringSet")
            }
            Divider()
            MapSlotRulesSection()
            HStack {
                Text(editor.mapEditor.note).font(.caption)
                    .foregroundStyle(editor.mapEditor.noteKind == "error" ? .red : .secondary)
                    .lineLimit(2)
                Spacer()
                Button("Done") { dismiss() }.keyboardShortcut(.defaultAction)
                    .accessibilityIdentifier("properties.done")
            }
        }
        .padding(16)
        .frame(width: 760)
        .onAppear { mapName = properties.name.mapName }
        .onChange(of: properties.name.mapName) { _, fresh in mapName = fresh }
    }

    private func setName() {
        guard !mapName.isEmpty, mapName != properties.name.mapName else { return }
        editor.send(editorCommand("map.world_info.set", "mapName", "string", mapName))
    }
}
