import SwiftUI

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
