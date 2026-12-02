// The open map's own objects in the Objects mode (the core's map layer: README "Map objects").
// The client shows the store's objects (layer, the edited fields), command sets, buttons, weapons
// and notes, and turns clicks and typed values into mapobj.* commands; the core decides the rest
// (what is copied into map.ini, which command set changes, what is valid).
import SwiftUI

struct ButtonItem: Hashable {
    let name: String
    let command: String
    let object: String
    let weaponSlot: String
    let specialPower: String
    let text: String  // the label's string in the game (or the map's map.str)
    let layer: String  // "game" | "override" | "map"

    var title: String { text.isEmpty ? name : text.replacingOccurrences(of: "&", with: "") }
}

/// The layer row: the map's map.ini and map.str as they will be written.
struct LayerState: Equatable {
    var objectCount = 0
    var errors = 0
    var warnings = 0
    var edited = false
    var iniText = ""
    var stringsText = ""
    var message = ""
}

struct LayerWeapon: Hashable {
    let object: String
    let slot: String
    let weapon: String
    let damage: Double?
    let mapWeapon: Bool
}

struct LayerNote: Hashable, Identifiable {
    let id: Int64
    let object: String
    let level: String  // "error" | "warning"
    let text: String
}

/// What objects_revision covers: re-read together when the map's layer changes.
struct ObjectsData {
    var objects: [ObjectItem]
    var commandSets: [String: [Int: String]]
    var buttons: [String: ButtonItem]
    var armors: [String]
    var layer: LayerState
    var weapons: [LayerWeapon]
    var notes: [LayerNote]
}

extension StoreReader {
    func objectsData() -> ObjectsData {
        var sets: [String: [Int: String]] = [:]
        rows("SELECT set_name, slot, button FROM command_sets") { s in
            sets[Self.text(s, 0), default: [:]][Int(sqlite3_column_int(s, 1))] = Self.text(s, 2)
        }
        var buttons: [String: ButtonItem] = [:]
        rows("SELECT name, command, object, weapon_slot, special_power, text, layer FROM command_buttons") { s in
            let name = Self.text(s, 0)
            buttons[name] = ButtonItem(name: name, command: Self.text(s, 1), object: Self.text(s, 2),
                                       weaponSlot: Self.text(s, 3), specialPower: Self.text(s, 4), text: Self.text(s, 5),
                                       layer: Self.text(s, 6))
        }
        var armors: [String] = []
        rows("SELECT name FROM armors ORDER BY name") { s in armors.append(Self.text(s, 0)) }
        var layer = LayerState()
        rows("SELECT object_count, error_count, warning_count, edited, ini_text, strings_text, message FROM layer WHERE id = 1") { s in
            layer = LayerState(objectCount: Int(sqlite3_column_int(s, 0)), errors: Int(sqlite3_column_int(s, 1)),
                               warnings: Int(sqlite3_column_int(s, 2)), edited: sqlite3_column_int(s, 3) != 0,
                               iniText: Self.text(s, 4), stringsText: Self.text(s, 5), message: Self.text(s, 6))
        }
        var weapons: [LayerWeapon] = []
        rows("SELECT object, slot, weapon, damage, has_damage, map_weapon FROM layer_weapons ORDER BY id") { s in
            weapons.append(LayerWeapon(object: Self.text(s, 0), slot: Self.text(s, 1), weapon: Self.text(s, 2),
                                       damage: sqlite3_column_int(s, 4) != 0 ? sqlite3_column_double(s, 3) : nil,
                                       mapWeapon: sqlite3_column_int(s, 5) != 0))
        }
        var notes: [LayerNote] = []
        rows("SELECT id, object, level, text FROM layer_notes ORDER BY id") { s in
            notes.append(LayerNote(id: sqlite3_column_int64(s, 0), object: Self.text(s, 1), level: Self.text(s, 2),
                                   text: Self.text(s, 3)))
        }
        return ObjectsData(objects: objects(), commandSets: sets, buttons: buttons, armors: armors, layer: layer,
                           weapons: weapons, notes: notes)
    }
}

/// What this map changes, in the details and the object table (Warcraft III's object editor shows a
/// changed value in purple).
let mapPurple = Color(red: 0.62, green: 0.32, blue: 0.95)

/// "Map copy", "Map edit", "Map": how an object of the Objects table belongs to the open map.
struct LayerBadge: View {
    let layer: String
    var body: some View {
        if let (title, color) = Self.style(layer) {
            Text(title).font(.caption2.weight(.semibold)).padding(.horizontal, 5).padding(.vertical, 1)
                .background(color.opacity(0.22), in: Capsule()).foregroundStyle(color)
                .accessibilityIdentifier("objects.layer." + layer)
        }
    }

    static func style(_ layer: String) -> (String, Color)? {
        switch layer {
        case "copy": return ("Map copy", mapPurple)
        case "override": return ("Map edit", mapPurple)
        case "map": return ("Map", mapPurple)
        default: return nil
        }
    }
}

/// A text field that sends its value when Return is pressed or it loses the focus.
struct LayerField: View {
    let title: String
    let value: String
    var prompt = ""
    var width: CGFloat? = 90
    let identifier: String
    /// Without its label in front (a row that shows what it is otherwise).
    var bare = false
    /// This map changes it: its label and value in purple.
    var changed = false
    let commit: (String) -> Void
    @State private var text = ""
    @FocusState private var focused: Bool

    var body: some View {
        Group {
            if bare {
                field
            } else {
                LabeledContent { field } label: { Text(title).foregroundStyle(changed ? mapPurple : Color.primary) }
            }
        }
        .onAppear { text = value }
        .onChange(of: value) { _, fresh in text = fresh }
    }

    private var field: some View {
        TextField(title, text: $text, prompt: Text(prompt))
            .labelsHidden()
            .textFieldStyle(.roundedBorder)
            .foregroundStyle(changed ? mapPurple : Color.primary)
            .frame(width: width)
            .focused($focused)
            .onSubmit { send() }
            .onChange(of: focused) { _, now in if !now { send() } }
            .accessibilityIdentifier(identifier)
            .help(title)
    }

    private func send() {
        let trimmed = text.trimmingCharacters(in: .whitespaces)
        if trimmed != value { commit(trimmed) }
    }
}

private func number(_ value: Double) -> String {
    value == value.rounded() && abs(value) < 1e7 ? String(Int(value)) : String(format: "%g", value)
}

/// The "This map" part of an object's details: copy or edit a game object for the open map, or
/// change one of the map's objects.
struct MapObjectSection: View {
    @Environment(EditorModel.self) private var model
    let item: ObjectItem
    /// Selects another row of the table (the copy just made).
    let select: (String) -> Void
    @State private var copyName = ""
    @State private var copying = false
    @State private var abilitySlot: Int?
    @State private var buildSlot: Int?
    @State private var pickingButton = false

    var body: some View {
        Group { content }
            .sheet(isPresented: $copying) { copySheet }
    }

    @ViewBuilder private var content: some View {
        if model.mapState != "ready" {
            Section("This map") {
                Text("Open a map in the Maps mode to give it objects of its own.").foregroundStyle(.secondary)
            }
            GameValues(item: item)
        } else if item.layer.isEmpty {
            Section("This map: \(model.mapScene.name)") {
                Text("A game object. Copy it into a new object of this map, or change it on this map only.")
                    .font(.callout).foregroundStyle(.secondary)
                HStack {
                    Button("Copy to This Map…") {
                        copyName = item.name + "Copy"
                        copying = true
                    }
                    .accessibilityIdentifier("mapobj.copy")
                    Button("Edit for This Map") { model.send(editorCommand("mapobj.override", item.name)) }
                        .accessibilityIdentifier("mapobj.override")
                    Spacer()
                    MapUndoButtons()
                }
            }
            GameValues(item: item)
        } else {
            editor
        }
    }

    private var copySheet: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text("New object of \(model.mapScene.name)").font(.headline)
            Text("A copy of \(item.name); the game's object stays as it is.").font(.caption).foregroundStyle(.secondary)
            TextField("Name", text: $copyName).textFieldStyle(.roundedBorder).frame(width: 300)
                .accessibilityIdentifier("mapobj.copy.name")
                .onSubmit { copy() }
            HStack {
                Spacer()
                Button("Cancel") { copying = false }.keyboardShortcut(.cancelAction)
                Button("Copy") { copy() }.keyboardShortcut(.defaultAction)
                    .accessibilityIdentifier("mapobj.copy.confirm")
            }
        }
        .padding(14)
    }

    private func copy() {
        let name = copyName.trimmingCharacters(in: .whitespaces)
        copying = false
        guard !name.isEmpty else { return }
        model.send(editorCommand("mapobj.copy", item.name, name)) { [select] result in
            if result.isEmpty { select(name) }
        }
    }

    private func set(_ field: String, _ value: String) {
        model.send(editorCommand("mapobj.set", item.name, field, value))
    }

    @ViewBuilder private var editor: some View {
        let name = item.name
        Section {
            HStack {
                LayerBadge(layer: item.layer)
                Text(item.layer == "copy" ? "A copy of \(item.parent), only on this map"
                     : item.layer == "override" ? "The game's object, changed on this map" : "Defined by this map's map.ini")
                    .font(.callout).foregroundStyle(.secondary)
                Spacer()
                MapUndoButtons()
            }
            LayerField(title: "Name in game", value: model.mapDisplayName(of: item), prompt: item.displayText,
                        width: 170, identifier: "mapobj.field.displayName", changed: item.changed("display_name")) { set("display_name", $0) }
            LayerField(title: "Scale", value: number(Double(item.scale)), identifier: "mapobj.field.scale",
                       changed: item.changed("scale")) { set("scale", $0) }
            TintEditor(item: item)
            LayerField(title: "Cost", value: String(item.buildCost), identifier: "mapobj.field.buildCost",
                       changed: item.changed("build_cost")) {
                set("build_cost", $0)
            }
            LayerField(title: "Build time (s)", value: number(item.buildTime), identifier: "mapobj.field.buildTime",
                       changed: item.changed("build_time")) {
                set("build_time", $0)
            }
            LayerField(title: "Health", value: number(item.maxHealth), identifier: "mapobj.field.maxHealth",
                       changed: item.changed("max_health")) {
                set("max_health", $0)
            }
            Picker(selection: Binding(get: { item.armor }, set: { set("armor", $0) })) {
                if !model.armors.contains(item.armor) { Text(item.armor.isEmpty ? "—" : item.armor).tag(item.armor) }
                ForEach(model.armors, id: \.self) { Text($0).tag($0) }
            } label: {
                Text("Armor").foregroundStyle(item.changed("armor") ? mapPurple : Color.primary)
            }
            .accessibilityIdentifier("mapobj.field.armor")
        } header: {
            Text("This map: \(model.mapScene.name)")
        }
        Section("Weapons (damage per shot)") {
            let weapons = model.layerWeapons.filter { $0.object == name }
            if weapons.isEmpty { Text("No weapons").foregroundStyle(.secondary) }
            ForEach(weapons, id: \.slot) { weapon in
                HStack {
                    Text(weapon.slot.capitalized).frame(width: 70, alignment: .leading)
                    Text(weapon.weapon).font(.caption.monospaced()).lineLimit(1).truncationMode(.middle)
                        .frame(maxWidth: 150, alignment: .leading)
                        .help(weapon.mapWeapon ? "This map's own copy of the weapon" : "The game's weapon")
                    if weapon.mapWeapon { LayerBadge(layer: "map") }
                    Spacer()
                    LayerField(title: "Damage", value: weapon.damage.map(number) ?? "", width: 64,
                                identifier: "mapobj.damage." + weapon.slot, bare: true, changed: weapon.mapWeapon) {
                        model.send(editorCommand("mapobj.damage", name, weapon.slot, $0))
                    }
                }
            }
        }
        Section {
            CommandSetGrid(item: item, abilitySlot: $abilitySlot, buildSlot: $buildSlot)
            // "+": a button into the next free slot (1-12, then 13-14; the core says when it is full).
            HStack {
                Menu {
                    Button("Build Unit…") { buildSlot = 0 }.accessibilityIdentifier("mapobj.add.build")
                    Button("Ability from Another Object…") { abilitySlot = 0 }.accessibilityIdentifier("mapobj.add.ability")
                    Button("Command Button…") { pickingButton = true }.accessibilityIdentifier("mapobj.add.button")
                } label: {
                    Label("Add Button", systemImage: "plus")
                }
                .fixedSize()
                .accessibilityIdentifier("mapobj.add")
                Spacer()
                if model.mapEditor.noteKind == "error" && !model.mapEditor.note.isEmpty {
                    Text(model.mapEditor.note).font(.caption).foregroundStyle(.red).lineLimit(3)
                }
            }
        } header: {
            Text("Command set: " + (item.commandSet.isEmpty ? "none" : item.commandSet))
                .foregroundStyle(item.changed("command_set") ? mapPurple : Color.secondary)
        } footer: {
            Text("The command set's buttons as the control bar has them (this map's in purple). + adds a button in the next free slot; click a slot for its menu: move it, empty it, or put another object's ability or a unit to build there.")
                .font(.caption).foregroundStyle(.secondary)
        }
        .sheet(item: Binding(get: { abilitySlot.map(SlotRequest.init) }, set: { abilitySlot = $0?.slot })) { request in
            AbilitySheet(target: item, slot: request.slot) { abilitySlot = nil }
        }
        .sheet(item: Binding(get: { buildSlot.map(SlotRequest.init) }, set: { buildSlot = $0?.slot })) { request in
            BuildUnitSheet(building: item, slot: request.slot) { buildSlot = nil }
        }
        .sheet(isPresented: $pickingButton) {
            ButtonSheet(target: item) { pickingButton = false }
        }
        let notes = model.layerNotes.filter { $0.object == name }
        if !notes.isEmpty {
            Section("Problems") { NoteList(notes: notes) }
        }
        Section {
            HStack {
                if item.layer == "override" {
                    Button("Revert to Game") { model.send(editorCommand("mapobj.revert", name)) }
                        .accessibilityIdentifier("mapobj.revert")
                } else {
                    Button("Delete from Map", role: .destructive) { model.send(editorCommand("mapobj.delete", name)) }
                        .accessibilityIdentifier("mapobj.delete")
                }
                Spacer()
                if !model.mapEditor.note.isEmpty {
                    Text(model.mapEditor.note).font(.caption)
                        .foregroundStyle(model.mapEditor.noteKind == "error" ? .red : .secondary).lineLimit(2)
                        .accessibilityIdentifier("mapobj.note")
                }
            }
            MapIniView()
        }
    }
}

/// Undo and Redo of the map's one history (placed objects and the map's objects: map.undo and
/// map.redo, like Edit > Undo and ⌘Z). Here too because a field just typed keeps ⌘Z for its text.
struct MapUndoButtons: View {
    @Environment(EditorModel.self) private var model
    var body: some View {
        HStack(spacing: 2) {
            Button { model.undo() } label: { Image(systemName: "arrow.uturn.backward") }
                .disabled(model.mapEdit.undoCount == 0).help("Undo the last edit of the map (⌘Z)")
                .accessibilityLabel("Undo").accessibilityIdentifier("mapobj.undo")
            Button { model.redo() } label: { Image(systemName: "arrow.uturn.forward") }
                .disabled(model.mapEdit.redoCount == 0).help("Redo (⇧⌘Z)")
                .accessibilityLabel("Redo").accessibilityIdentifier("mapobj.redo")
        }
        .buttonStyle(.borderless)
    }
}

private struct SlotRequest: Identifiable {
    let slot: Int
    var id: Int { slot }
}

struct NoteList: View {
    let notes: [LayerNote]
    var body: some View {
        ForEach(notes) { note in
            Label(note.text, systemImage: note.level == "error" ? "xmark.octagon.fill" : "exclamationmark.triangle.fill")
                .foregroundStyle(note.level == "error" ? .red : .orange).font(.callout)
        }
    }
}

/// The map's map.ini and map.str as they will be written next to the map, and the file's problems.
struct MapIniView: View {
    @Environment(EditorModel.self) private var model
    var body: some View {
        DisclosureGroup("map.ini and map.str (\(model.layer.iniText.unicodeScalars.filter { $0 == "\n" }.count) lines)") {
            NoteList(notes: model.layerNotes.filter { $0.object.isEmpty })
            ScrollView([.vertical, .horizontal]) {
                Text(model.layer.iniText + (model.layer.stringsText.isEmpty ? "" : "\n; ---- map.str ----\n" + model.layer.stringsText))
                    .font(.caption.monospaced()).textSelection(.enabled).frame(maxWidth: .infinity, alignment: .leading)
                    .accessibilityIdentifier("mapobj.mapIni")
            }
            .frame(minHeight: 120, maxHeight: 260)
        }
        .accessibilityIdentifier("mapobj.mapIniGroup")
    }
}

/// ColorTint: red, green and blue multipliers of the lit model color (1 each: none, like Warcraft
/// III's unit tint; above 1 brightens).
struct TintEditor: View {
    @Environment(EditorModel.self) private var model
    let item: ObjectItem
    @State private var tint = SIMD3<Double>(1, 1, 1)

    var body: some View {
        LabeledContent {
            VStack(alignment: .trailing, spacing: 2) {
                ForEach(0..<3, id: \.self) { channel in
                    HStack(spacing: 6) {
                        Text(["R", "G", "B"][channel]).font(.caption.monospaced()).foregroundStyle(.secondary)
                        Slider(value: Binding(get: { tint[channel] }, set: { tint[channel] = ($0 * 20).rounded() / 20 }),
                               in: 0...2) { editing in if !editing { send() } }
                            .frame(width: 96)
                            .accessibilityIdentifier("mapobj.tint." + ["r", "g", "b"][channel])
                        TextField("", value: Binding(get: { tint[channel] }, set: { tint[channel] = max($0, 0) }),
                                  format: .number.precision(.fractionLength(0...3)))
                            .textFieldStyle(.roundedBorder).frame(width: 52).onSubmit { send() }
                            .accessibilityIdentifier("mapobj.tint." + ["r", "g", "b"][channel] + ".field")
                    }
                }
                HStack(spacing: 6) {
                    RoundedRectangle(cornerRadius: 3)
                        .fill(Color(red: min(0.7 * tint.x, 1), green: min(0.7 * tint.y, 1), blue: min(0.7 * tint.z, 1)))
                        .frame(width: 40, height: 14).overlay(RoundedRectangle(cornerRadius: 3).stroke(.secondary.opacity(0.4)))
                    Button("No Tint") { tint = SIMD3(1, 1, 1); send() }.controlSize(.small)
                        .accessibilityIdentifier("mapobj.tint.none")
                }
            }
        }
        label: { Text("Color tint").foregroundStyle(item.changed("tint") ? mapPurple : Color.primary) }
        .onAppear { tint = SIMD3(Double(item.tint.x), Double(item.tint.y), Double(item.tint.z)) }
        .onChange(of: item.tint) { _, fresh in tint = SIMD3(Double(fresh.x), Double(fresh.y), Double(fresh.z)) }
    }

    private func send() {
        model.send(editorCommand("mapobj.tint", item.name, String(format: "%.3f", tint.x), String(format: "%.3f", tint.y),
                                 String(format: "%.3f", tint.z)))
    }
}

/// The command set as the game's control bar has it: two rows of seven buttons (slots 1–14).
struct CommandSetGrid: View {
    @Environment(EditorModel.self) private var model
    let item: ObjectItem
    @Binding var abilitySlot: Int?
    @Binding var buildSlot: Int?
    /// A game object's set as the game has it: shown, not edited (Copy / Edit for This Map first).
    var readOnly = false
    @State private var openSlot: Int?

    var body: some View {
        let slots = model.commandSets[item.commandSet] ?? [:]
        VStack(alignment: .leading, spacing: 6) {
            Grid(horizontalSpacing: 4, verticalSpacing: 4) {
                ForEach(0..<2, id: \.self) { row in
                    GridRow {
                        ForEach(1...7, id: \.self) { column in
                            let slot = row * 7 + column
                            slotMenu(slot: slot, button: slots[slot])
                        }
                    }
                }
            }
            let hidden = (15...18).compactMap { slot in slots[slot].map { "\(slot): \($0)" } }
            if !hidden.isEmpty {
                Text("Not shown in the game (slots 15–18): " + hidden.joined(separator: ", "))
                    .font(.caption).foregroundStyle(.orange)
            }
        }
    }

    /// A slot: a button like the control bar's; a click shows what can be done with it.
    private func slotMenu(slot: Int, button name: String?) -> some View {
        let button = name.flatMap { model.commandButtons[$0] }
        let changed = item.changedSlots.contains(slot)
        return Button { if !readOnly { openSlot = slot } } label: {
            VStack(spacing: 1) {
                Text("\(slot)").font(.system(size: 8).monospacedDigit()).foregroundStyle(.tertiary)
                Text(button?.title ?? name ?? "—").font(.system(size: 9)).lineLimit(3).multilineTextAlignment(.center)
                    .foregroundStyle(name == nil ? Color.secondary.opacity(0.5) : changed ? mapPurple : Color.primary)
            }
            .frame(width: 50, height: 44)
            .background(RoundedRectangle(cornerRadius: 4).fill(name == nil ? Color.clear
                : (changed ? mapPurple : Color.accentColor).opacity(0.12)))
            .overlay(RoundedRectangle(cornerRadius: 4).stroke(changed ? mapPurple : .secondary.opacity(0.35)))
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .help(name ?? "Empty")
        .accessibilityIdentifier("mapobj.slot.\(slot)")
        .popover(isPresented: Binding(get: { openSlot == slot }, set: { if !$0 && openSlot == slot { openSlot = nil } })) {
            VStack(alignment: .leading, spacing: 6) {
                Text("Slot \(slot)" + (name.map { ": " + $0 } ?? " (empty)")).font(.headline)
                if name != nil {
                    HStack {
                        action("Move Left", "left", disabled: slot == 1) { model.send(editorCommand("mapobj.swap", item.name, "\(slot)", "\(slot - 1)")) }
                        action("Move Right", "right", disabled: slot == 14) { model.send(editorCommand("mapobj.swap", item.name, "\(slot)", "\(slot + 1)")) }
                        action("Empty Slot", "empty") { model.send(editorCommand("mapobj.button", item.name, "\(slot)")) }
                    }
                    Divider()
                }
                action("Ability from Another Object…", "ability") { abilitySlot = slot }
                action("Build Unit…", "build") { buildSlot = slot }
            }
            .padding(12)
        }
    }

    private func action(_ title: String, _ id: String, disabled: Bool = false, _ run: @escaping () -> Void) -> some View {
        Button(title) {
            openSlot = nil
            run()
        }
        .disabled(disabled)
        .accessibilityIdentifier("mapobj.slotAction." + id)
    }
}

/// A searchable list of objects (the game's and the map's).
struct ObjectList: View {
    @Environment(EditorModel.self) private var model
    let prefix: String
    let choose: (ObjectItem) -> Void
    @State private var search = ""
    var filter: (ObjectItem) -> Bool = { _ in true }

    var body: some View {
        let shown = model.objects.filter { filter($0) && (search.isEmpty || $0.name.localizedCaseInsensitiveContains(search)
            || $0.displayText.localizedCaseInsensitiveContains(search)) }
        VStack(spacing: 6) {
            TextField("Name", text: $search).textFieldStyle(.roundedBorder).accessibilityIdentifier(prefix + ".search")
            List(shown) { object in
                Button { choose(object) } label: {
                    HStack {
                        Text(object.name)
                        if !object.displayText.isEmpty { Text(object.displayText).foregroundStyle(.secondary) }
                        Spacer()
                        LayerBadge(layer: object.layer)
                        Text(object.side).foregroundStyle(.secondary).font(.caption)
                    }
                    .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                .accessibilityIdentifier(prefix + ".item." + object.name)
            }
            .frame(minHeight: 300)
        }
    }
}

/// "Ability from Another Object…": an object, then one of its buttons; the core copies the button
/// and what it needs (its weapon, its special power's modules) into the target.
struct AbilitySheet: View {
    @Environment(EditorModel.self) private var model
    let target: ObjectItem
    let slot: Int
    let close: () -> Void
    @State private var source: ObjectItem?

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text((slot == 0 ? "The next free slot" : "Slot \(slot)") + " of \(target.name): an ability of another object").font(.headline)
            if let source {
                HStack {
                    Button("‹ Objects") { self.source = nil }
                    Text("\(source.name)'s buttons").font(.subheadline)
                }
                let slots = (model.commandSets[source.commandSet] ?? [:]).sorted { $0.key < $1.key }
                List(slots, id: \.key) { entry in
                    let button = model.commandButtons[entry.value]
                    Button {
                        model.send(slot == 0 ? editorCommand("mapobj.ability", target.name, source.name, entry.value)
                                   : editorCommand("mapobj.ability", target.name, source.name, entry.value, "\(slot)"))
                        close()
                    } label: {
                        HStack {
                            Text("\(entry.key)").monospacedDigit().foregroundStyle(.secondary).frame(width: 22)
                            Text(button?.title ?? entry.value)
                            Spacer()
                            Text(button?.command ?? "").font(.caption).foregroundStyle(.secondary)
                        }
                        .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .accessibilityIdentifier("ability.button." + entry.value)
                }
                .frame(minHeight: 260)
            } else {
                ObjectList(prefix: "ability.object", choose: { source = $0 }, filter: { !$0.commandSet.isEmpty })
            }
            HStack {
                Spacer()
                Button("Cancel") { close() }.keyboardShortcut(.cancelAction)
            }
        }
        .padding(14)
        .frame(width: 520, height: 480)
    }
}

/// "Build Unit…": the object built from this slot (its build button is made when it has none).
struct BuildUnitSheet: View {
    @Environment(EditorModel.self) private var model
    let building: ObjectItem
    let slot: Int
    let close: () -> Void

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text((slot == 0 ? "The next free slot" : "Slot \(slot)") + " of \(building.name) builds…").font(.headline)
            ObjectList(prefix: "build.object", choose: { unit in
                // + (slot 0): the next free slot, refused when it builds the unit already or is full.
                model.send(slot == 0 ? editorCommand("mapobj.train", building.name, unit.name)
                                     : editorCommand("mapobj.build", building.name, unit.name, "\(slot)"))
                close()
            }, filter: { $0.buildCost > 0 || !$0.layer.isEmpty })
            HStack {
                Spacer()
                Button("Cancel") { close() }.keyboardShortcut(.cancelAction)
            }
        }
        .padding(14)
        .frame(width: 520, height: 480)
    }
}

extension EditorModel {
    /// The name the map gives an object (its map.str text), "" when it uses the game's.
    func mapDisplayName(of item: ObjectItem) -> String {
        item.displayName.hasPrefix("MAP:") ? item.displayText : ""
    }
}

/// "+ Command Button…": any command button of the game or this map, as it is, into the next free slot.
struct ButtonSheet: View {
    @Environment(EditorModel.self) private var model
    let target: ObjectItem
    let close: () -> Void
    @State private var search = ""

    var body: some View {
        let shown = model.commandButtons.values.filter { search.isEmpty || $0.name.localizedCaseInsensitiveContains(search)
            || $0.title.localizedCaseInsensitiveContains(search) }.sorted { $0.name < $1.name }.prefix(500)
        VStack(alignment: .leading, spacing: 10) {
            Text("A command button for the next free slot of \(target.name)").font(.headline)
            TextField("Name", text: $search).textFieldStyle(.roundedBorder).accessibilityIdentifier("button.search")
            List(Array(shown), id: \.name) { button in
                Button {
                    model.send(editorCommand("mapobj.add", target.name, button.name))
                    close()
                } label: {
                    HStack {
                        Text(button.name)
                        Text(button.title == button.name ? "" : button.title).foregroundStyle(.secondary)
                        Spacer()
                        Text(button.command).font(.caption).foregroundStyle(.secondary)
                    }
                    .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                .accessibilityIdentifier("button.item." + button.name)
            }
            .frame(minHeight: 300)
            HStack {
                Spacer()
                Button("Cancel") { close() }.keyboardShortcut(.cancelAction)
            }
        }
        .padding(14)
        .frame(width: 560, height: 500)
    }
}

/// A game object's values as the game has them, read-only (with or without a map open): to see what
/// an object is, e.g. ChinaCommandCenter's command set, before changing it for a map.
struct GameValues: View {
    @Environment(EditorModel.self) private var model
    let item: ObjectItem

    var body: some View {
        Section("Game values") {
            LabeledContent("Name in game", value: item.displayText.isEmpty ? "—" : item.displayText.replacingOccurrences(of: "&", with: ""))
            LabeledContent("Scale", value: number(Double(item.scale)))
            LabeledContent("Color tint", value: item.tint == SIMD3(1, 1, 1) ? "none"
                : String(format: "R %.2f  G %.2f  B %.2f", item.tint.x, item.tint.y, item.tint.z))
            LabeledContent("Cost", value: String(item.buildCost))
            LabeledContent("Build time (s)", value: number(item.buildTime))
            LabeledContent("Health", value: number(item.maxHealth))
            LabeledContent("Armor", value: item.armor.isEmpty ? "—" : item.armor)
        }
        Section("Weapons (damage per shot)") {
            let slots = ["PRIMARY", "SECONDARY", "TERTIARY"]
            if item.weapons.allSatisfy(\.isEmpty) { Text("No weapons").foregroundStyle(.secondary) }
            ForEach(0..<3, id: \.self) { i in
                if !item.weapons[i].isEmpty {
                    LabeledContent(slots[i].capitalized) {
                        Text(item.weapons[i] + (item.damages[i].map { "  " + number($0) } ?? ""))
                            .font(.caption.monospaced()).lineLimit(1).truncationMode(.middle)
                    }
                }
            }
        }
        Section {
            CommandSetGrid(item: item, abilitySlot: .constant(nil), buildSlot: .constant(nil), readOnly: true)
        } header: {
            Text("Command set: " + (item.commandSet.isEmpty ? "none" : item.commandSet))
        } footer: {
            Text("As the game has it. Copy to This Map or Edit for This Map to change it for a map.")
                .font(.caption).foregroundStyle(.secondary)
        }
    }
}
