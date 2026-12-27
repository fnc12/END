// The open map's END triggers, Warcraft III style (END-TRIGGERS-DESIGN.md 12.1): the tree of
// categories and triggers on the left; the selected trigger on the right, its events, conditions
// and actions as phrases with the arguments underlined (click one to change it, nested ones too),
// lines dragged by their handle, turned off and on, deleted; a text view of the trigger with Apply
// and the errors at their line and column; a variables dialog with the predefined variables; the
// last test play's runtime errors (END-TRIGGERS-DESIGN.md 10.3): the failed triggers marked in the
// tree, the failing line red with the error, a list of them that selects the trigger and its line.
// Purple: what differs from the game's original or default; the game has no END triggers, so the core marks
// none of the map's triggers, categories and variables (only a predefined variable's start value other than the
// game's). Every engine term (the object events, KindOf, ObjectStatus,
// DeathType, the kill scored) has a "?" with the core's help. The core decides everything (triggers.*
// commands); this view draws the store's map_trigger_* tables.
import SwiftUI

struct TriggerCategoryItem: Hashable {
    var name: String
    var triggerCount: Int
    var purple: Bool
}

struct TriggerItem: Identifiable, Hashable {
    var id: Int64, position: Int, name: String, category: String, enabled: Bool, initiallyOn: Bool
    var comment: String, text: String, errorCount: Int, purple: Bool, failed: Bool
}

struct TriggerPartItem: Hashable {
    var text: String, path: String, valueType: String, slot: String, textForm: String, depth: Int, help: String = ""
}

struct TriggerLineItem: Identifiable, Hashable {
    var id: Int64, triggerId: Int64, section: String, kind: String, path: String, dropPath: String, addPath: String
    var depth: Int, enabled: Bool, text: String, phrase: String, error: String, runError: String, help: String = ""
    var parts: [TriggerPartItem]
    var isHeader: Bool { kind == "section" || kind == "then" || kind == "else" }
}

struct TriggerErrorItem: Hashable { var triggerId: Int64, subject: String, linePath: String, line: Int, column: Int, message: String }
/// A runtime error of the last test play (map_trigger_run_errors): triggerId and lineId 0 when the map
/// has no such trigger or line (a start value's error, or one edited away since).
struct TriggerRunErrorItem: Hashable {
    var triggerId: Int64, lineId: Int64, triggerName: String, subject: String, linePath: String
    var line: Int, column: Int, frame: Int64, kind: String, message: String
}
struct TriggerVariableItem: Hashable { var name: String, type: String, initialValue: String, error: String, purple: Bool }
struct PredefinedVariableItem: Hashable {
    var name: String, displayName: String, reference: String, label: String, valueType: String
    var defaultValue: String, initialValue: String, error: String, purple: Bool
}
struct TriggerFunctionItem: Hashable {
    var functionId: String, kind: String, category: String, name: String, phrase: String, hint: String
    var parameterTypes: String, returnType: String, defaultText: String, help: String = ""
}
struct TriggerPresetItem: Hashable { var valueType: String, label: String, textForm: String }
struct TriggerApplyItem: Equatable { var serial: Int64 = 0, triggerName = "", ok = true, line = 0, column = 0, message = "" }

struct MapTriggers: Equatable {
    var revision: Int64 = -1
    var errorTotal = 0
    var categories: [TriggerCategoryItem] = []
    var triggers: [TriggerItem] = []
    var lines: [TriggerLineItem] = []
    var errors: [TriggerErrorItem] = []
    var runErrors: [TriggerRunErrorItem] = []
    var variables: [TriggerVariableItem] = []
    var predefined: [PredefinedVariableItem] = []
    var presets: [TriggerPresetItem] = []
    var functions: [TriggerFunctionItem] = []
    var apply = TriggerApplyItem()
}

extension StoreReader {
    /// The map row's trigger revision and the last Apply's serial: what says the tables changed.
    func triggerMarks() -> (Int64, Int64) {
        var revision: Int64 = -1
        var serial: Int64 = 0
        rows("SELECT trigger_revision FROM map WHERE id = 1") { s in revision = sqlite3_column_int64(s, 0) }
        rows("SELECT serial FROM map_trigger_apply WHERE id = 1") { s in serial = sqlite3_column_int64(s, 0) }
        return (revision, serial)
    }

    func mapTriggers() -> MapTriggers {
        var result = MapTriggers()
        result.revision = triggerMarks().0
        rows("SELECT trigger_errors FROM map WHERE id = 1") { s in result.errorTotal = Int(sqlite3_column_int(s, 0)) }
        rows("SELECT name, trigger_count, purple FROM map_trigger_categories ORDER BY position") { s in
            result.categories.append(TriggerCategoryItem(name: Self.text(s, 0), triggerCount: Int(sqlite3_column_int(s, 1)),
                                                         purple: sqlite3_column_int(s, 2) != 0))
        }
        rows("""
            SELECT id, position, name, category, enabled, initially_on, comment, text, error_count, purple, failed
            FROM map_triggers ORDER BY position
            """) { s in
            result.triggers.append(TriggerItem(
                id: sqlite3_column_int64(s, 0), position: Int(sqlite3_column_int(s, 1)), name: Self.text(s, 2),
                category: Self.text(s, 3), enabled: sqlite3_column_int(s, 4) != 0, initiallyOn: sqlite3_column_int(s, 5) != 0,
                comment: Self.text(s, 6), text: Self.text(s, 7), errorCount: Int(sqlite3_column_int(s, 8)),
                purple: sqlite3_column_int(s, 9) != 0, failed: sqlite3_column_int(s, 10) != 0))
        }
        var index: [Int64: Int] = [:]
        rows("""
            SELECT id, trigger_id, section, kind, path, drop_path, add_path, depth, enabled, text, phrase, error, run_error, help
            FROM map_trigger_lines ORDER BY trigger_id, position
            """) { s in
            index[sqlite3_column_int64(s, 0)] = result.lines.count
            result.lines.append(TriggerLineItem(
                id: sqlite3_column_int64(s, 0), triggerId: sqlite3_column_int64(s, 1), section: Self.text(s, 2),
                kind: Self.text(s, 3), path: Self.text(s, 4), dropPath: Self.text(s, 5), addPath: Self.text(s, 6),
                depth: Int(sqlite3_column_int(s, 7)), enabled: sqlite3_column_int(s, 8) != 0, text: Self.text(s, 9),
                phrase: Self.text(s, 10), error: Self.text(s, 11), runError: Self.text(s, 12), help: Self.text(s, 13), parts: []))
        }
        rows("SELECT line_id, text, path, value_type, slot, text_form, depth, help FROM map_trigger_parts ORDER BY line_id, position") { s in
            guard let at = index[sqlite3_column_int64(s, 0)] else { return }
            result.lines[at].parts.append(TriggerPartItem(text: Self.text(s, 1), path: Self.text(s, 2), valueType: Self.text(s, 3),
                                                          slot: Self.text(s, 4), textForm: Self.text(s, 5),
                                                          depth: Int(sqlite3_column_int(s, 6)), help: Self.text(s, 7)))
        }
        rows("SELECT trigger_id, subject, line_path, line, column, message FROM map_trigger_errors ORDER BY id") { s in
            result.errors.append(TriggerErrorItem(triggerId: sqlite3_column_int64(s, 0), subject: Self.text(s, 1),
                                                  linePath: Self.text(s, 2), line: Int(sqlite3_column_int(s, 3)),
                                                  column: Int(sqlite3_column_int(s, 4)), message: Self.text(s, 5)))
        }
        rows("""
            SELECT trigger_id, line_id, trigger_name, subject, line_path, line, column, frame, kind, message
            FROM map_trigger_run_errors ORDER BY id
            """) { s in
            result.runErrors.append(TriggerRunErrorItem(
                triggerId: sqlite3_column_int64(s, 0), lineId: sqlite3_column_int64(s, 1), triggerName: Self.text(s, 2),
                subject: Self.text(s, 3), linePath: Self.text(s, 4), line: Int(sqlite3_column_int(s, 5)),
                column: Int(sqlite3_column_int(s, 6)), frame: sqlite3_column_int64(s, 7), kind: Self.text(s, 8),
                message: Self.text(s, 9)))
        }
        rows("SELECT name, type, initial_value, error, purple FROM map_trigger_variables ORDER BY position") { s in
            result.variables.append(TriggerVariableItem(name: Self.text(s, 0), type: Self.text(s, 1), initialValue: Self.text(s, 2),
                                                        error: Self.text(s, 3), purple: sqlite3_column_int(s, 4) != 0))
        }
        rows("""
            SELECT name, display_name, reference, label, value_type, default_value, initial_value, error, purple
            FROM map_predefined_variables ORDER BY id
            """) { s in
            result.predefined.append(PredefinedVariableItem(
                name: Self.text(s, 0), displayName: Self.text(s, 1), reference: Self.text(s, 2), label: Self.text(s, 3),
                valueType: Self.text(s, 4), defaultValue: Self.text(s, 5), initialValue: Self.text(s, 6), error: Self.text(s, 7),
                purple: sqlite3_column_int(s, 8) != 0))
        }
        rows("SELECT value_type, label, text_form FROM map_trigger_presets ORDER BY id") { s in
            result.presets.append(TriggerPresetItem(valueType: Self.text(s, 0), label: Self.text(s, 1), textForm: Self.text(s, 2)))
        }
        rows("""
            SELECT function_id, kind, category, name, phrase, hint, parameter_types, return_type, default_text, help
            FROM trigger_functions ORDER BY id
            """) { s in
            result.functions.append(TriggerFunctionItem(
                functionId: Self.text(s, 0), kind: Self.text(s, 1), category: Self.text(s, 2), name: Self.text(s, 3),
                phrase: Self.text(s, 4), hint: Self.text(s, 5), parameterTypes: Self.text(s, 6), returnType: Self.text(s, 7),
                defaultText: Self.text(s, 8), help: Self.text(s, 9)))
        }
        rows("SELECT serial, trigger_name, ok, line, column, message FROM map_trigger_apply WHERE id = 1") { s in
            result.apply = TriggerApplyItem(serial: sqlite3_column_int64(s, 0), triggerName: Self.text(s, 1),
                                            ok: sqlite3_column_int(s, 2) != 0, line: Int(sqlite3_column_int(s, 3)),
                                            column: Int(sqlite3_column_int(s, 4)), message: Self.text(s, 5))
        }
        return result
    }
}

/// "text" for a text literal: quotes and backslashes escaped.
func triggerQuoted(_ text: String) -> String {
    "\"" + text.replacingOccurrences(of: "\\", with: "\\\\").replacingOccurrences(of: "\"", with: "\\\"") + "\""
}

let triggerPurple = Color(red: 0.62, green: 0.25, blue: 0.85)

/// What a sheet of the Triggers pane is open for.
enum TriggerSheet: Identifiable {
    case newLine(section: String, path: String)
    case editLine(TriggerLineItem)
    case argument(TriggerPartItem)
    case variables
    case newTrigger
    case newCategory
    var id: String {
        switch self {
        case .newLine(let section, let path): return "new \(section) \(path)"
        case .editLine(let line): return "edit \(line.path)"
        case .argument(let part): return "argument \(part.path)"
        case .variables: return "variables"
        case .newTrigger: return "trigger"
        case .newCategory: return "category"
        }
    }
}

/// The Triggers pane of the Maps mode.
struct TriggersScreen: View {
    @Environment(EditorModel.self) private var editor
    @AppStorage("selectedTrigger") private var selected = ""
    @State private var sheet: TriggerSheet?
    @State private var showText = false
    /// The line a click on a test play error chose: shown marked and scrolled to.
    @State private var focusedLine = ""
    /// The categories shown open in the tree (a click on a test play error opens its trigger's).
    @State private var openCategories: Set<String> = []

    private var triggers: MapTriggers { editor.mapTriggers }
    private var trigger: TriggerItem? { triggers.triggers.first { $0.name == selected } }

    var body: some View {
        HStack(spacing: 0) {
            VStack(alignment: .leading, spacing: 0) {
                HStack {
                    Button("New Category…") { sheet = .newCategory }.accessibilityIdentifier("triggers.newCategory")
                    Button("New Trigger…") { sheet = .newTrigger }.accessibilityIdentifier("triggers.newTrigger")
                }
                .padding(8)
                Button("Variables…") { sheet = .variables }
                    .accessibilityIdentifier("triggers.variables")
                    .padding(.horizontal, 8)
                Text("triggers: \(triggers.triggers.count), variables: \(triggers.variables.count), errors: \(triggers.errorTotal)")
                    .font(.caption).foregroundStyle(triggers.errorTotal > 0 ? .red : .secondary)
                    .padding(8)
                    .accessibilityIdentifier("triggers.counts")
                if !triggers.runErrors.isEmpty {
                    TestPlayErrorsView(runErrors: triggers.runErrors) { runError in
                        if runError.triggerName.isEmpty {
                            sheet = .variables
                        } else if let chosen = triggers.triggers.first(where: { $0.id == runError.triggerId }) {
                            selected = chosen.name
                            showText = false
                            focusedLine = runError.linePath
                            if !chosen.category.isEmpty { openCategories.insert(chosen.category) }
                        }
                    }
                }
                List(selection: Binding(get: { selected.isEmpty ? nil : selected }, set: { selected = $0 ?? "" })) {
                    ForEach(triggers.triggers.filter { $0.category.isEmpty }) { item in
                        TriggerTreeRow(trigger: item).tag(item.name)
                    }
                    ForEach(triggers.categories, id: \.name) { category in
                        let inside = triggers.triggers.filter { $0.category == category.name }
                        DisclosureGroup(isExpanded: Binding(get: { openCategories.contains(category.name) }, set: { open in
                            if open { openCategories.insert(category.name) } else { openCategories.remove(category.name) }
                        })) {
                            ForEach(inside) { item in TriggerTreeRow(trigger: item).tag(item.name) }
                        } label: {
                            HStack {
                                Label(category.name, systemImage: "folder")
                                    .foregroundStyle(category.purple ? triggerPurple : .primary)
                                // A failed trigger inside is seen with the category closed too.
                                if inside.contains(where: \.failed) {
                                    Image(systemName: "exclamationmark.triangle.fill").foregroundStyle(.red)
                                        .help("A trigger in it failed in the last test play")
                                        .accessibilityIdentifier("triggers.categoryFailed.\(category.name)")
                                }
                            }
                            .contextMenu {
                                Button("Delete Category") { editor.send(editorCommand("triggers.category.delete", category.name)) }
                            }
                        }
                    }
                }
                .accessibilityIdentifier("triggers.tree")
                .frame(minHeight: 0, maxHeight: .infinity)
                // The selected trigger is seen in the tree: its category opens when it gets one (a new
                // trigger, a category chosen in its detail).
                .onChange(of: trigger?.category ?? "") { _, category in
                    if !category.isEmpty { openCategories.insert(category) }
                }
            }
            .frame(width: 270)
            Divider()
            if let trigger {
                TriggerDetail(trigger: trigger, showText: $showText, sheet: $sheet, focusedLine: $focusedLine,
                              rename: { selected = $0 })
                    .id(trigger.id)
            } else {
                Text(triggers.triggers.isEmpty ? "This map has no triggers yet: New Trigger… adds one." : "Choose a trigger")
                    .foregroundStyle(.secondary)
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
            }
        }
        .sheet(item: $sheet) { which in
            switch which {
            case .newLine(let section, let path):
                NewLineSheet(triggerName: selected, section: section, path: path, line: nil)
            case .editLine(let line):
                NewLineSheet(triggerName: selected, section: line.section, path: line.path, line: line)
            case .argument(let part):
                ArgumentSheet(triggerName: selected, part: part)
            case .variables:
                VariablesSheet()
            case .newTrigger:
                NameSheet(title: "New trigger", placeholder: "Trigger name", id: "triggers.newTriggerName",
                          categories: triggers.categories.map(\.name)) { name, category in
                    editor.send(editorCommand("triggers.add", category, name))
                    selected = name
                }
            case .newCategory:
                NameSheet(title: "New category", placeholder: "Category name", id: "triggers.newCategoryName",
                          categories: nil) { name, _ in
                    editor.send(editorCommand("triggers.category.add", name))
                }
            }
        }
    }
}

/// The last test play's runtime errors, red, one row each; a click selects the trigger and its line
/// (a start value's error opens the variables).
struct TestPlayErrorsView: View {
    let runErrors: [TriggerRunErrorItem]
    let choose: (TriggerRunErrorItem) -> Void

    var body: some View {
        VStack(alignment: .leading, spacing: 2) {
            Text("Last test play: \(runErrors.count) runtime error\(runErrors.count == 1 ? "" : "s")")
                .font(.caption.bold()).foregroundStyle(.red)
                .accessibilityIdentifier("triggers.runErrors")
            ScrollView {
                VStack(alignment: .leading, spacing: 2) {
                    ForEach(Array(runErrors.enumerated()), id: \.offset) { index, runError in
                        Button { choose(runError) } label: {
                            Text("\(runError.subject.isEmpty ? "Start values" : runError.subject), \(runError.linePath), frame \(runError.frame): \(runError.message)")
                                .font(.caption).foregroundStyle(.red).multilineTextAlignment(.leading)
                                .frame(maxWidth: .infinity, alignment: .leading)
                        }
                        .buttonStyle(.plain)
                        .help(runError.triggerId == 0 && !runError.triggerName.isEmpty ? "This map has no trigger \(runError.triggerName) any more" : "Show the line")
                        .accessibilityIdentifier("triggers.runError.\(index)")
                    }
                }
            }
            .frame(maxHeight: 110)
        }
        .padding(.horizontal, 8)
        .padding(.bottom, 6)
    }
}

struct TriggerTreeRow: View {
    let trigger: TriggerItem
    var body: some View {
        HStack {
            // Its place in the run order (one list for the map; categories do not change it).
            Text("\(trigger.position + 1).").font(.caption.monospacedDigit()).foregroundStyle(.secondary)
                .help("Runs \(trigger.position + 1) in the map's run order")
            Image(systemName: "bolt").foregroundStyle(trigger.enabled ? Color.primary : Color.secondary)
            Text(trigger.name).foregroundStyle(trigger.purple ? triggerPurple : .primary)
                .strikethrough(!trigger.enabled)
                .accessibilityIdentifier("triggers.tree.name.\(trigger.name)")
                .accessibilityValue(trigger.purple ? "purple" : "plain")
            if trigger.errorCount > 0 {
                Text("errors: \(trigger.errorCount)").font(.caption).foregroundStyle(.red)
            }
            if trigger.failed {
                Label("failed in test play", systemImage: "exclamationmark.triangle.fill")
                    .font(.caption).foregroundStyle(.red)
                    .accessibilityIdentifier("triggers.failed.\(trigger.name)")
            }
        }
        .accessibilityElement(children: .contain)
        .accessibilityIdentifier("triggers.tree.\(trigger.name)")
    }
}

/// A name and, for a trigger, its category.
struct NameSheet: View {
    @Environment(\.dismiss) private var dismiss
    let title: String, placeholder: String, id: String
    let categories: [String]?
    let done: (String, String) -> Void
    @State private var name = ""
    @State private var category = ""

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text(title).font(.headline)
            TextField(placeholder, text: $name).accessibilityIdentifier(id).frame(width: 320)
                .onSubmit { finish() }
            if let categories {
                Picker("Category", selection: $category) {
                    Text("(none)").tag("")
                    ForEach(categories, id: \.self) { Text($0).tag($0) }
                }
                .accessibilityIdentifier("triggers.newTriggerCategory")
            }
            HStack {
                Spacer()
                Button("Cancel") { dismiss() }.keyboardShortcut(.cancelAction)
                Button("Add") { finish() }.keyboardShortcut(.defaultAction).disabled(name.isEmpty)
                    .accessibilityIdentifier("triggers.nameAdd")
            }
        }
        .padding(16)
        .onAppear { category = categories?.first ?? "" }
    }

    private func finish() {
        guard !name.isEmpty else { return }
        done(name, category)
        dismiss()
    }
}

/// The selected trigger: name, comment, flags, then its lines or its text.
struct TriggerDetail: View {
    @Environment(EditorModel.self) private var editor
    let trigger: TriggerItem
    @Binding var showText: Bool
    @Binding var sheet: TriggerSheet?
    @Binding var focusedLine: String
    let rename: (String) -> Void
    @State private var name = ""
    @State private var comment = ""

    private var lines: [TriggerLineItem] { editor.mapTriggers.lines.filter { $0.triggerId == trigger.id } }

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack {
                TextField("Name", text: $name)
                    .font(.title3)
                    .foregroundStyle(trigger.purple ? triggerPurple : .primary)
                    .accessibilityIdentifier("trigger.name")
                    .onSubmit {
                        guard !name.isEmpty, name != trigger.name else { return }
                        editor.send(editorCommand("triggers.rename", trigger.name, name))
                        rename(name)
                    }
                Picker("Category", selection: Binding(get: { trigger.category }, set: {
                    editor.send(editorCommand("triggers.move", trigger.name, $0, "1000000"))
                })) {
                    Text("(none)").tag("")
                    ForEach(editor.mapTriggers.categories, id: \.name) { Text($0.name).tag($0.name) }
                }
                .frame(width: 220)
                .accessibilityIdentifier("trigger.category")
                Button("Delete", role: .destructive) { editor.send(editorCommand("triggers.delete", trigger.name)) }
                    .accessibilityIdentifier("trigger.delete")
            }
            HStack(spacing: 6) {
                let count = editor.mapTriggers.triggers.count
                Text("Run order: \(trigger.position + 1) of \(count)")
                    .accessibilityIdentifier("trigger.runOrder")
                Button("Earlier") {
                    editor.send(editorCommand("triggers.run_order", trigger.name, String(trigger.position - 1)))
                }
                .disabled(trigger.position == 0)
                .accessibilityIdentifier("trigger.runEarlier")
                Button("Later") {
                    editor.send(editorCommand("triggers.run_order", trigger.name, String(trigger.position + 1)))
                }
                .disabled(trigger.position + 1 >= count)
                .accessibilityIdentifier("trigger.runLater")
                HelpMark(text: editor.editorTerms["run_order"]?.help ?? "", id: "trigger.help.run_order")
            }
            HStack(spacing: 16) {
                Toggle("Enabled", isOn: Binding(get: { trigger.enabled }, set: {
                    editor.send(editorCommand("triggers.flags", trigger.name, $0 ? "1" : "0", trigger.initiallyOn ? "1" : "0"))
                }))
                .accessibilityIdentifier("trigger.enabled")
                Toggle("Initially on", isOn: Binding(get: { trigger.initiallyOn }, set: {
                    editor.send(editorCommand("triggers.flags", trigger.name, trigger.enabled ? "1" : "0", $0 ? "1" : "0"))
                }))
                .accessibilityIdentifier("trigger.initiallyOn")
                Spacer()
                Picker("Show", selection: $showText) {
                    Text("Lines").tag(false)
                    Text("Text").tag(true)
                }
                .pickerStyle(.segmented)
                .frame(width: 160)
                .labelsHidden()
                .accessibilityIdentifier("trigger.view")
            }
            .toggleStyle(.checkbox)
            TextField("Comment", text: $comment, axis: .vertical)
                .lineLimit(1...4)
                .accessibilityIdentifier("trigger.comment")
                .onSubmit { editor.send(editorCommand("triggers.comment", trigger.name, comment)) }
            Divider()
            if showText {
                TriggerTextView(trigger: trigger)
            } else {
                TriggerLinesView(trigger: trigger, lines: lines, sheet: $sheet, focusedLine: $focusedLine)
            }
        }
        .padding(12)
        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
        .onAppear {
            name = trigger.name
            comment = trigger.comment
        }
        .onChange(of: trigger.comment) { _, fresh in comment = fresh }
    }
}

/// The row frames of the lines list, for a drag: the row under the cursor is where it goes.
struct LineFramesKey: PreferenceKey {
    static let defaultValue: [Int64: CGRect] = [:]
    static func reduce(value: inout [Int64: CGRect], nextValue: () -> [Int64: CGRect]) {
        value.merge(nextValue()) { $1 }
    }
}

/// Events, conditions and actions as phrases. A line is dragged by its handle (≡) onto another row:
/// it goes after that row (onto a header: to the start of its list). A line the last test play failed
/// at is red with the error; the focused one (chosen in the test play's errors) is marked and
/// scrolled to.
struct TriggerLinesView: View {
    @Environment(EditorModel.self) private var editor
    let trigger: TriggerItem
    let lines: [TriggerLineItem]
    @Binding var sheet: TriggerSheet?
    @Binding var focusedLine: String
    @State private var frames: [Int64: CGRect] = [:]
    @State private var dragging: TriggerLineItem?
    @State private var dragPoint: CGPoint?

    private var target: TriggerLineItem? {
        guard let dragPoint, let dragging else { return nil }
        return lines.first { $0.id != dragging.id && (frames[$0.id]?.contains(dragPoint) ?? false) }
    }

    private func rowBackground(_ line: TriggerLineItem) -> Color {
        if target?.id == line.id { return Color.accentColor.opacity(0.25) }
        if !line.isHeader && !focusedLine.isEmpty && line.path == focusedLine { return Color.red.opacity(0.15) }
        return Color.clear
    }

    var body: some View {
        ScrollViewReader { proxy in
            ScrollView {
                VStack(alignment: .leading, spacing: 2) {
                    ForEach(lines) { line in
                        row(line)
                            .background(GeometryReader { geometry in
                                Color.clear.preference(key: LineFramesKey.self,
                                                       value: [line.id: geometry.frame(in: .named("triggerLines"))])
                            })
                            .background(rowBackground(line))
                            .id(line.id)
                    }
                }
                .padding(.vertical, 4)
                .frame(maxWidth: .infinity, alignment: .leading)
            }
            .coordinateSpace(name: "triggerLines")
            .onPreferenceChange(LineFramesKey.self) { frames = $0 }
            .onAppear { scroll(proxy) }
            .onChange(of: focusedLine) { _, _ in scroll(proxy) }
        }
        .accessibilityIdentifier("trigger.lines")
    }

    private func scroll(_ proxy: ScrollViewProxy) {
        guard !focusedLine.isEmpty, let line = lines.first(where: { !$0.isHeader && $0.path == focusedLine }) else { return }
        proxy.scrollTo(line.id, anchor: .center)
    }

    @ViewBuilder private func row(_ line: TriggerLineItem) -> some View {
        let indent = CGFloat(line.depth) * 22
        if line.isHeader {
            HStack(alignment: .firstTextBaseline) {
                if line.kind == "section" {
                    Text(TriggerSectionIcon.of(line.section)).font(.headline).accessibilityHidden(true)
                }
                Text(line.phrase).font(line.kind == "section" ? .headline : .subheadline.bold())
                Button {
                    sheet = .newLine(section: line.section, path: line.addPath)
                } label: { Image(systemName: "plus.circle") }
                .buttonStyle(.borderless)
                .help("New \(line.section == "events" ? "event" : line.section == "conditions" ? "condition" : "action")")
                .accessibilityIdentifier("trigger.add.\(line.addPath)")
            }
            .padding(.leading, indent)
            .padding(.top, line.kind == "section" ? 8 : 2)
            .accessibilityElement(children: .contain)
            .accessibilityIdentifier("trigger.header.\(line.path).\(line.kind)")
        } else {
            VStack(alignment: .leading, spacing: 1) {
                HStack(alignment: .firstTextBaseline, spacing: 6) {
                    Image(systemName: "line.3.horizontal")
                        .foregroundStyle(.secondary)
                        .accessibilityIdentifier("trigger.handle.\(line.path)")
                        .gesture(DragGesture(minimumDistance: 4, coordinateSpace: .named("triggerLines"))
                            .onChanged { value in
                                dragging = line
                                dragPoint = value.location
                            }
                            .onEnded { value in
                                dragPoint = value.location
                                if let target {
                                    editor.send(editorCommand("triggers.line.move", trigger.name, line.path, target.dropPath))
                                }
                                dragging = nil
                                dragPoint = nil
                            })
                    PhraseView(line: line) { part in sheet = .argument(part) }
                    if !line.help.isEmpty {
                        HelpMark(text: line.help, id: "trigger.help.\(line.path)")
                    }
                }
                if !line.error.isEmpty {
                    Text(line.error).font(.caption).foregroundStyle(.red).padding(.leading, 22)
                }
                if !line.runError.isEmpty {
                    Label("Test play: \(line.runError)", systemImage: "exclamationmark.triangle.fill")
                        .font(.caption).foregroundStyle(.red).padding(.leading, 22)
                        .accessibilityIdentifier("trigger.runError.\(line.path)")
                }
            }
            .padding(.leading, indent + 12)
            .opacity(line.enabled ? 1 : 0.45)
            .contentShape(Rectangle())
            .onTapGesture { focusedLine = line.path }
            .contextMenu {
                Button("Edit Line…") { sheet = .editLine(line) }
                if line.kind != "if" && line.kind != "comment" || !line.enabled {
                    Button(line.enabled ? "Turn Off" : "Turn On") {
                        editor.send(editorCommand("triggers.line.enable", trigger.name, line.path, line.enabled ? "0" : "1"))
                    }
                }
                Button("Delete", role: .destructive) { editor.send(editorCommand("triggers.line.delete", trigger.name, line.path)) }
            }
            .accessibilityElement(children: .contain)
            .accessibilityIdentifier("trigger.line.\(line.path)")
        }
    }
}

/// The "?" of an engine term (AGENTS.md, "The editor follows the engine"): hover shows its help as a
/// tooltip, a click opens it in a popover. The text is the core's (trigger_functions.help,
/// map_trigger_lines.help, map_trigger_parts.help): what the term is in the engine, in plain words.
struct HelpMark: View {
    let text: String
    let id: String
    @State private var shown = false

    var body: some View {
        Button { shown.toggle() } label: {
            Image(systemName: "questionmark.circle").foregroundStyle(.secondary)
        }
        .buttonStyle(.borderless)
        .help(text)
        .accessibilityIdentifier(id)
        .accessibilityValue(text)
        .popover(isPresented: $shown, arrowEdge: .bottom) {
            ScrollView {
                Text(text)
                    .textSelection(.enabled)
                    .fixedSize(horizontal: false, vertical: true)
                    .frame(width: 440, alignment: .leading)
                    .padding(14)
                    .accessibilityIdentifier("\(id).text")
            }
            .frame(maxHeight: 420)
        }
    }
}

/// A line's phrase: plain words, the arguments underlined and clickable (a nested argument by its
/// own words), the line red when the checker has an error on it or the last test play failed there,
/// grey when it is turned off.
struct PhraseView: View {
    let line: TriggerLineItem
    let open: (TriggerPartItem) -> Void

    private var red: Bool { !line.error.isEmpty || !line.runError.isEmpty }

    var body: some View {
        FlowLayout(spacing: 0) {
            ForEach(Array(line.parts.enumerated()), id: \.offset) { _, part in
                if part.path.isEmpty || !line.enabled {
                    Text(part.text).foregroundStyle(red ? Color.red : Color.primary)
                } else {
                    Button { open(part) } label: {
                        Text(part.text).underline().foregroundStyle(red ? Color.red : Color.accentColor)
                    }
                    .buttonStyle(.plain)
                    .help("\(part.valueType): \(part.textForm)")
                    .accessibilityIdentifier("trigger.arg.\(part.path)")
                }
            }
        }
        .accessibilityElement(children: .contain)
        .accessibilityValue(line.phrase)
    }
}

/// Lays its views out left to right, wrapping to the next line.
struct FlowLayout: Layout {
    var spacing: CGFloat = 0
    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        let width = proposal.width ?? 10000
        var x: CGFloat = 0, y: CGFloat = 0, lineHeight: CGFloat = 0, widest: CGFloat = 0
        for subview in subviews {
            let size = subview.sizeThatFits(.unspecified)
            if x + size.width > width && x > 0 { x = 0; y += lineHeight; lineHeight = 0 }
            x += size.width + spacing
            widest = max(widest, x)
            lineHeight = max(lineHeight, size.height)
        }
        return CGSize(width: min(widest, width), height: y + lineHeight)
    }
    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        var x = bounds.minX, y = bounds.minY, lineHeight: CGFloat = 0
        for subview in subviews {
            let size = subview.sizeThatFits(.unspecified)
            if x + size.width > bounds.maxX && x > bounds.minX { x = bounds.minX; y += lineHeight; lineHeight = 0 }
            subview.place(at: CGPoint(x: x, y: y), proposal: .unspecified)
            x += size.width + spacing
            lineHeight = max(lineHeight, size.height)
        }
    }
}

/// The trigger as text (its canonical text form), editable; Apply sends it; the parse error of the
/// last Apply, the checker's errors and the last test play's runtime errors are listed at their line
/// and column, the line shown with a caret under the column.
struct TriggerTextView: View {
    @Environment(EditorModel.self) private var editor
    let trigger: TriggerItem
    @State private var draft = ""
    @State private var appliedSerial: Int64 = -1

    private struct Problem: Hashable { var line: Int, column: Int, message: String }

    private var problems: [Problem] {
        var result: [Problem] = []
        let apply = editor.mapTriggers.apply
        if apply.serial == appliedSerial && !apply.ok && apply.triggerName == trigger.name {
            result.append(Problem(line: apply.line, column: apply.column, message: apply.message))
        }
        if draft == trigger.text {
            result += editor.mapTriggers.errors.filter { $0.triggerId == trigger.id }
                .map { Problem(line: $0.line, column: $0.column, message: $0.message) }
            result += editor.mapTriggers.runErrors.filter { $0.triggerId == trigger.id }
                .map { Problem(line: $0.line, column: $0.column, message: "test play: " + $0.message) }
        }
        return result
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            CodeTextView(text: $draft)
                .frame(minHeight: 200, maxHeight: .infinity)
                .border(Color.secondary.opacity(0.3))
            HStack {
                Button("Apply") {
                    appliedSerial = editor.mapTriggers.apply.serial + 1
                    editor.send(editorCommand("triggers.set_text", trigger.name, draft))
                }
                .disabled(draft == trigger.text)
                .accessibilityIdentifier("trigger.apply")
                Button("Revert") { draft = trigger.text }.disabled(draft == trigger.text)
                Spacer()
                Text("errors: \(problems.count)").foregroundStyle(problems.isEmpty ? Color.secondary : Color.red)
                    .accessibilityIdentifier("trigger.textErrors")
            }
            ForEach(problems, id: \.self) { problem in
                let lines = draft.components(separatedBy: "\n")
                let shown = problem.line >= 1 && problem.line <= lines.count ? lines[problem.line - 1] : ""
                VStack(alignment: .leading, spacing: 0) {
                    Text("line \(problem.line), column \(problem.column): \(problem.message)").foregroundStyle(.red)
                    Text(shown).font(.system(.caption, design: .monospaced))
                    Text(String(repeating: " ", count: max(0, problem.column - 1)) + "^")
                        .font(.system(.caption, design: .monospaced)).foregroundStyle(.red)
                }
                .accessibilityElement(children: .combine)
                .accessibilityIdentifier("trigger.textError")
            }
        }
        .onAppear { draft = trigger.text }
        .onChange(of: trigger.text) { _, fresh in draft = fresh }
    }
}

/// A plain text editor for code: no smart quotes, dashes or replacements (a SwiftUI TextEditor turns
/// " into “, which the text form does not read), monospaced, colored by the core's tokens
/// (TriggerSyntax): every edit colors its lines again at once.
struct CodeTextView: NSViewRepresentable {
    @Binding var text: String

    func makeNSView(context: Context) -> NSScrollView {
        let scroll = NSTextView.scrollableTextView()
        guard let textView = scroll.documentView as? NSTextView else { return scroll }
        textView.isAutomaticQuoteSubstitutionEnabled = false
        textView.isAutomaticDashSubstitutionEnabled = false
        textView.isAutomaticTextReplacementEnabled = false
        textView.isAutomaticSpellingCorrectionEnabled = false
        textView.isContinuousSpellCheckingEnabled = false
        textView.isRichText = false
        textView.allowsUndo = true
        textView.font = TriggerSyntax.font
        textView.textStorage?.delegate = context.coordinator
        textView.string = text
        textView.delegate = context.coordinator
        textView.setAccessibilityIdentifier("trigger.text")
        return scroll
    }

    func updateNSView(_ scroll: NSScrollView, context: Context) {
        guard let textView = scroll.documentView as? NSTextView, textView.string != text else { return }
        textView.string = text
    }

    func makeCoordinator() -> Coordinator { Coordinator(text: $text) }

    final class Coordinator: NSObject, NSTextViewDelegate, NSTextStorageDelegate {
        var text: Binding<String>
        init(text: Binding<String>) { self.text = text }
        func textStorage(_ textStorage: NSTextStorage, didProcessEditing editedMask: NSTextStorageEditActions,
                         range editedRange: NSRange, changeInLength delta: Int) {
            guard editedMask.contains(.editedCharacters) else { return }
            TriggerSyntax.color(textStorage, in: editedRange)
        }
        func textDidChange(_ notification: Notification) {
            guard let textView = notification.object as? NSTextView else { return }
            text.wrappedValue = textView.string
        }
    }
}

/// A new line (or a line written again): a function from the table with its default arguments, a
/// set or an if, or the line typed as text.
struct NewLineSheet: View {
    @Environment(EditorModel.self) private var editor
    @Environment(\.dismiss) private var dismiss
    let triggerName: String, section: String, path: String
    let line: TriggerLineItem?
    @State private var search = ""
    @State private var text = ""

    private var choices: [TriggerFunctionItem] {
        let all = editor.mapTriggers.functions.filter { function in
            switch section {
            case "events": return function.kind == "event"
            case "conditions": return function.kind == "call" && function.returnType == "boolean"
            default: return function.kind == "action"
            }
        }
        let needle = search.lowercased()
        return needle.isEmpty ? all : all.filter { ($0.name + " " + $0.category + " " + $0.functionId).lowercased().contains(needle) }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text(line == nil ? "New line in \(section)" : "Line \(path)").font(.headline)
            TextField("Search functions", text: $search).accessibilityIdentifier("newLine.search")
            List(choices, id: \.functionId) { function in
                // The "?" beside the function's button, not inside it: a button in a button's label is
                // neither clickable nor in the accessibility tree.
                HStack(alignment: .firstTextBaseline) {
                    Button {
                        text = function.defaultText
                    } label: {
                        VStack(alignment: .leading) {
                            Text("\(function.category): \(function.name)")
                            Text(function.hint).font(.caption).foregroundStyle(.secondary)
                        }
                    }
                    .buttonStyle(.plain)
                    .accessibilityIdentifier("newLine.function.\(function.functionId)")
                    if !function.help.isEmpty {
                        Spacer()
                        HelpMark(text: function.help, id: "newLine.help.\(function.functionId)")
                    }
                }
            }
            .frame(height: 220)
            if section == "actions" {
                HStack {
                    Button("Set Variable") {
                        let variable = editor.mapTriggers.variables.first?.name ?? "Variable"
                        text = "set \(variable) = 0"
                    }
                    .accessibilityIdentifier("newLine.set")
                    Button("If / Then / Else") { text = "if true" }.accessibilityIdentifier("newLine.if")
                    Button("Comment") { text = "// " }
                }
            }
            if section == "conditions" {
                Button("Comparison") { text = "0 == 0" }.accessibilityIdentifier("newLine.comparison")
            }
            TextField("The line as text", text: $text).font(.system(.body, design: .monospaced))
                .accessibilityIdentifier("newLine.text")
            HStack {
                Spacer()
                Button("Cancel") { dismiss() }.keyboardShortcut(.cancelAction)
                Button(line == nil ? "Add" : "Change") {
                    editor.send(editorCommand(line == nil ? "triggers.line.add" : "triggers.line.set", triggerName, path, text))
                    dismiss()
                }
                .keyboardShortcut(.defaultAction)
                .disabled(text.isEmpty)
                .accessibilityIdentifier("newLine.add")
            }
        }
        .padding(16)
        .frame(width: 520)
        .onAppear { text = line?.text ?? "" }
    }
}

/// An argument (WC3's parameter window): a preset of its type, a variable, a function returning the
/// type (with its default arguments, changed afterwards by clicking them), a value, for integers
/// arithmetic, or the expression as text.
struct ArgumentSheet: View {
    @Environment(EditorModel.self) private var editor
    @Environment(\.dismiss) private var dismiss
    let triggerName: String
    let part: TriggerPartItem
    @State private var kind = "Value"
    @State private var text = ""
    @State private var value = ""
    @State private var left = "0"
    @State private var right = "0"
    @State private var operation = "+"

    private var type: String { part.valueType }
    private var presets: [TriggerPresetItem] { editor.mapTriggers.presets.filter { $0.valueType == type } }
    private var variables: [String] {
        editor.mapTriggers.variables.filter { type.isEmpty || $0.type == type }.map(\.name)
            + editor.mapTriggers.predefined.filter { type.isEmpty || $0.valueType == type }.map(\.reference)
    }
    private var functions: [TriggerFunctionItem] {
        editor.mapTriggers.functions.filter { $0.kind == "call" && (type.isEmpty || $0.returnType == type) }
    }
    private var kinds: [String] {
        if part.slot == "variable" { return ["Variable", "Text"] }
        return ["Preset", "Variable", "Function", "Value"] + (type == "integer" ? ["Arithmetic"] : []) + ["Text"]
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack {
                Text("Argument: \(type.isEmpty ? "any type" : type)").font(.headline)
                if !part.help.isEmpty {
                    HelpMark(text: part.help, id: "argument.help")
                }
            }
            Text(part.textForm).font(.system(.body, design: .monospaced)).foregroundStyle(.secondary)
            Picker("", selection: $kind) { ForEach(kinds, id: \.self) { Text($0).tag($0) } }
                .pickerStyle(.segmented).labelsHidden()
                .accessibilityIdentifier("argument.kind")
            Group {
                switch kind {
                case "Preset":
                    List(presets, id: \.textForm) { preset in
                        Button(preset.label) { text = preset.textForm }.buttonStyle(.plain)
                            .accessibilityIdentifier("argument.preset.\(preset.label)")
                    }
                case "Variable":
                    List(variables, id: \.self) { name in
                        Button(name) { text = name }.buttonStyle(.plain).accessibilityIdentifier("argument.variable.\(name)")
                    }
                case "Function":
                    List(functions, id: \.functionId) { function in
                        HStack {
                            Button("\(function.category): \(function.name)") { text = function.defaultText }.buttonStyle(.plain)
                                .accessibilityIdentifier("argument.function.\(function.functionId)")
                            if !function.help.isEmpty {
                                Spacer()
                                HelpMark(text: function.help, id: "argument.functionHelp.\(function.functionId)")
                            }
                        }
                    }
                case "Value":
                    TextField(type == "text" ? "Text" : "Value", text: $value)
                        .accessibilityIdentifier("argument.value")
                        .onChange(of: value) { _, fresh in text = type == "text" ? triggerQuoted(fresh) : fresh }
                case "Arithmetic":
                    HStack {
                        TextField("Left", text: $left).accessibilityIdentifier("argument.left")
                        Picker("", selection: $operation) {
                            ForEach(["+", "-", "*", "/", "%", "&+", "&-", "&*"], id: \.self) { Text($0).tag($0) }
                        }
                        .labelsHidden().frame(width: 70)
                        TextField("Right", text: $right).accessibilityIdentifier("argument.right")
                    }
                    .onChange(of: [left, operation, right]) { _, _ in text = "(\(left)) \(operation) (\(right))" }
                default:
                    EmptyView()
                }
            }
            .frame(height: kind == "Value" || kind == "Arithmetic" || kind == "Text" ? 40 : 200)
            TextField("The argument as text", text: $text).font(.system(.body, design: .monospaced))
                .accessibilityIdentifier("argument.text")
            HStack {
                Spacer()
                Button("Cancel") { dismiss() }.keyboardShortcut(.cancelAction)
                Button("OK") {
                    editor.send(editorCommand("triggers.arg.set", triggerName, part.path, text))
                    dismiss()
                }
                .keyboardShortcut(.defaultAction)
                .disabled(text.isEmpty)
                .accessibilityIdentifier("argument.ok")
            }
        }
        .padding(16)
        .frame(width: 480)
        .onAppear {
            text = part.textForm
            kind = part.slot == "variable" ? "Variable" : "Text"
        }
    }
}

/// The map's variables (name, type, initial value) and the predefined variables with their keys,
/// default and the map's start value; purple where it differs from its default.
struct VariablesSheet: View {
    @Environment(EditorModel.self) private var editor
    @Environment(\.dismiss) private var dismiss
    @State private var name = ""
    @State private var type = "integer"
    @State private var initial = "0"
    @State private var initials: [String: String] = [:]

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text("Variables").font(.headline)
            Text("variables: \(editor.mapTriggers.variables.count)").font(.caption).foregroundStyle(.secondary)
            Grid(alignment: .leading, horizontalSpacing: 12, verticalSpacing: 4) {
                GridRow {
                    Text("Name").bold()
                    Text("Type").bold()
                    Text("Initial value").bold()
                    Text("")
                }
                ForEach(editor.mapTriggers.variables, id: \.name) { variable in
                    GridRow {
                        Text(variable.name).foregroundStyle(variable.purple ? triggerPurple : .primary)
                        Text(variable.type)
                        Text(variable.initialValue)
                        Button("Delete") { editor.send(editorCommand("triggers.variable.delete", variable.name)) }
                            .accessibilityIdentifier("variables.delete.\(variable.name)")
                    }
                    if !variable.error.isEmpty {
                        GridRow { Text(variable.error).foregroundStyle(.red).gridCellColumns(4) }
                    }
                }
            }
            HStack {
                TextField("New variable", text: $name).frame(width: 160).accessibilityIdentifier("variables.name")
                Picker("", selection: $type) {
                    ForEach(["integer", "boolean", "player", "object", "position", "fixed", "object_type", "area", "text", "trigger"], id: \.self) {
                        Text($0).tag($0)
                    }
                }
                .labelsHidden().frame(width: 110)
                TextField("Initial value", text: $initial).frame(width: 120).accessibilityIdentifier("variables.initial")
                Button("Add") {
                    editor.send(editorCommand("triggers.variable.add", name, type, initial))
                    name = ""
                }
                .disabled(name.isEmpty)
                .accessibilityIdentifier("variables.add")
            }
            Divider()
            Text("Predefined variables").font(.headline)
            Text("A start value other than the game's is purple; the game's value stores nothing.")
                .font(.caption).foregroundStyle(.secondary)
            ScrollView {
                Grid(alignment: .leading, horizontalSpacing: 12, verticalSpacing: 4) {
                    GridRow {
                        Text("Variable").bold()
                        Text("Game's value").bold()
                        Text("This map").bold()
                        Text("")
                    }
                    ForEach(editor.mapTriggers.predefined, id: \.reference) { item in
                        GridRow {
                            Text("\(item.displayName) of \(item.label)")
                                .foregroundStyle(item.purple ? triggerPurple : .primary)
                                .help(item.reference)
                                .accessibilityIdentifier("predefined.\(item.label)")
                                .accessibilityValue(item.purple ? "purple" : "plain")
                            Text(item.defaultValue.isEmpty ? "?" : item.defaultValue)
                            TextField(item.defaultValue, text: Binding(get: { initials[item.reference] ?? item.initialValue },
                                                                       set: { initials[item.reference] = $0 }))
                                .frame(width: 100)
                                .foregroundStyle(item.purple ? triggerPurple : .primary)
                                .accessibilityIdentifier("predefined.value.\(item.label)")
                                .onSubmit {
                                    let fresh = initials[item.reference] ?? ""
                                    editor.send(fresh.isEmpty ? editorCommand("triggers.initial.clear", item.reference)
                                                              : editorCommand("triggers.initial.set", item.reference, fresh))
                                    initials[item.reference] = nil
                                }
                            Text(item.error).foregroundStyle(.red)
                        }
                    }
                }
            }
            .frame(height: 200)
            HStack {
                Spacer()
                Button("Done") { dismiss() }.keyboardShortcut(.defaultAction).accessibilityIdentifier("variables.done")
            }
        }
        .padding(16)
        .frame(width: 640)
    }
}
