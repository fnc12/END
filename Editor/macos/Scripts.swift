// The open map's scripts, read-only, as WorldBuilder's script dialog shows them: a tree of the
// SidesList's players, their script groups and scripts, and the selected script's conditions
// ("If": OR blocks of AND-ed conditions), actions ("Then") and false actions ("Else") as the
// sentences of their templates with the parameters put in. The core reads the file and writes it
// all into the store (map_script_players, map_scripts, map_script_lines, map_script_parts,
// map_script_hints); this view only shows it.
import SQLite3
import SwiftUI

struct ScriptPlayer: Identifiable, Hashable {
    var id: Int64, side: Int, name: String, label: String, displayName: String, faction: String, factionSide: String
    var human: Bool, groupCount: Int, scriptCount: Int, problemCount: Int, role: String, hint: String, hintSource: String
    var hasNothing: Bool { scriptCount == 0 && groupCount == 0 }
}

/// A script group (kind "group") or a script.
struct ScriptNode: Identifiable, Hashable {
    var id: Int64, playerId: Int64, groupId: Int64, kind: String, position: Int, name: String, label: String
    var comment: String, conditionComment: String, actionComment: String
    var active: Bool, oneShot: Bool, easy: Bool, normal: Bool, hard: Bool, subroutine: Bool, delaySeconds: Int
    var conditionCount: Int, orCount: Int, actionCount: Int, falseActionCount: Int, scriptCount: Int
    var problemCount: Int, problem: String, searchText: String
    var isGroup: Bool { kind == "group" }
}

/// A hint in plain words; `source` says where the engine does it (a tooltip).
struct ScriptHint: Hashable {
    var topic: String, text: String, source: String = ""
    /// "This map has no scripts." and what that means in play: the banner above the tree.
    var isEmptyMap: Bool { topic == "empty" || topic == "empty_play" }
}

struct MapScripts: Equatable {
    var players: [ScriptPlayer] = []
    var nodes: [ScriptNode] = []
    var hints: [ScriptHint] = []  // about the whole map
    var isEmpty: Bool { hints.contains { $0.topic == "empty" } }
}

struct ScriptPart: Hashable { var text: String, value: Bool, parameterType: String, raw: String }

struct ScriptLine: Identifiable, Hashable {
    var id: Int64, section: String, clause: Int, position: Int, type: Int, internalName: String, templateName: String
    var status: String, note: String, text: String, parts: [ScriptPart]
}

struct ScriptDetail: Equatable {
    var lines: [ScriptLine] = []
    var hints: [ScriptHint] = []
}

extension StoreReader {
    func mapScripts() -> MapScripts {
        var result = MapScripts()
        rows("""
            SELECT id, side, name, label, display_name, faction, faction_side, human, group_count, script_count,
                   problem_count, role, hint, hint_source FROM map_script_players ORDER BY id
            """) { s in
            result.players.append(ScriptPlayer(
                id: sqlite3_column_int64(s, 0), side: Int(sqlite3_column_int(s, 1)), name: Self.text(s, 2),
                label: Self.text(s, 3), displayName: Self.text(s, 4), faction: Self.text(s, 5), factionSide: Self.text(s, 6),
                human: sqlite3_column_int(s, 7) != 0, groupCount: Int(sqlite3_column_int(s, 8)),
                scriptCount: Int(sqlite3_column_int(s, 9)), problemCount: Int(sqlite3_column_int(s, 10)),
                role: Self.text(s, 11), hint: Self.text(s, 12), hintSource: Self.text(s, 13)))
        }
        rows("""
            SELECT id, player_id, group_id, kind, position, name, label, comment, condition_comment, action_comment,
                   active, one_shot, easy, normal, hard, subroutine, delay_seconds, condition_count, or_count,
                   action_count, false_action_count, script_count, problem_count, problem, search_text
            FROM map_scripts ORDER BY player_id, group_id, position
            """) { s in
            result.nodes.append(ScriptNode(
                id: sqlite3_column_int64(s, 0), playerId: sqlite3_column_int64(s, 1), groupId: sqlite3_column_int64(s, 2),
                kind: Self.text(s, 3), position: Int(sqlite3_column_int(s, 4)), name: Self.text(s, 5),
                label: Self.text(s, 6), comment: Self.text(s, 7), conditionComment: Self.text(s, 8),
                actionComment: Self.text(s, 9), active: sqlite3_column_int(s, 10) != 0,
                oneShot: sqlite3_column_int(s, 11) != 0, easy: sqlite3_column_int(s, 12) != 0,
                normal: sqlite3_column_int(s, 13) != 0, hard: sqlite3_column_int(s, 14) != 0,
                subroutine: sqlite3_column_int(s, 15) != 0, delaySeconds: Int(sqlite3_column_int(s, 16)),
                conditionCount: Int(sqlite3_column_int(s, 17)), orCount: Int(sqlite3_column_int(s, 18)),
                actionCount: Int(sqlite3_column_int(s, 19)), falseActionCount: Int(sqlite3_column_int(s, 20)),
                scriptCount: Int(sqlite3_column_int(s, 21)), problemCount: Int(sqlite3_column_int(s, 22)),
                problem: Self.text(s, 23), searchText: Self.text(s, 24)))
        }
        rows("SELECT topic, text, source FROM map_script_hints WHERE player_id = 0 AND script_id = 0 ORDER BY id") { s in
            result.hints.append(ScriptHint(topic: Self.text(s, 0), text: Self.text(s, 1), source: Self.text(s, 2)))
        }
        return result
    }

    /// One script's (or group's) lines with their parts, and its hints.
    func scriptDetail(_ id: Int64) -> ScriptDetail {
        var detail = ScriptDetail()
        var index: [Int64: Int] = [:]
        rows("""
            SELECT id, section, clause, position, type, internal_name, template_name, status, note, text
            FROM map_script_lines WHERE script_id = \(id)
            ORDER BY CASE section WHEN 'if' THEN 0 WHEN 'then' THEN 1 ELSE 2 END, clause, position
            """) { s in
            index[sqlite3_column_int64(s, 0)] = detail.lines.count
            detail.lines.append(ScriptLine(
                id: sqlite3_column_int64(s, 0), section: Self.text(s, 1), clause: Int(sqlite3_column_int(s, 2)),
                position: Int(sqlite3_column_int(s, 3)), type: Int(sqlite3_column_int(s, 4)), internalName: Self.text(s, 5),
                templateName: Self.text(s, 6), status: Self.text(s, 7), note: Self.text(s, 8), text: Self.text(s, 9),
                parts: []))
        }
        rows("""
            SELECT p.line_id, p.text, p.value, p.parameter_type, p.raw FROM map_script_parts p
            JOIN map_script_lines l ON l.id = p.line_id WHERE l.script_id = \(id) ORDER BY p.line_id, p.position
            """) { s in
            guard let at = index[sqlite3_column_int64(s, 0)] else { return }
            detail.lines[at].parts.append(ScriptPart(text: Self.text(s, 1), value: sqlite3_column_int(s, 2) != 0,
                                                     parameterType: Self.text(s, 3), raw: Self.text(s, 4)))
        }
        rows("SELECT topic, text, source FROM map_script_hints WHERE script_id = \(id) ORDER BY id") { s in
            detail.hints.append(ScriptHint(topic: Self.text(s, 0), text: Self.text(s, 1), source: Self.text(s, 2)))
        }
        return detail
    }
}

/// What the tree has selected.
enum ScriptSelection: Hashable {
    case player(Int64)
    case node(Int64)
}

/// The Scripts pane of the Maps mode: the tree on the left, the selection's details on the right.
struct ScriptsScreen: View {
    @Environment(EditorModel.self) private var editor
    @State private var search = ""
    @State private var selection: ScriptSelection?
    @State private var expanded: Set<ScriptSelection> = []
    @State private var detail = ScriptDetail()

    private var scripts: MapScripts { editor.mapScripts }
    private var needle: String { search.trimmingCharacters(in: .whitespaces).lowercased() }

    /// The nodes the search finds: scripts whose name, comments or lines have the text, and their
    /// groups; everything without a search.
    private var shown: [ScriptNode] {
        guard !needle.isEmpty else { return scripts.nodes }
        let hits = scripts.nodes.filter { $0.searchText.contains(needle) }
        let groups = Set(hits.map(\.groupId))
        return scripts.nodes.filter { node in hits.contains(node) || (node.isGroup && groups.contains(node.id)) }
    }

    var body: some View {
        let nodes = shown
        // An HStack, not an HSplitView: the details get the width left (an HSplitView proposed them their
        // text's whole width, which pushed the window past the screen).
        HStack(spacing: 0) {
            VStack(spacing: 0) {
                // A map without scripts says so where the search field would be: nothing to search.
                if scripts.isEmpty {
                    EmptyMapBanner(hints: scripts.hints.filter(\.isEmptyMap))
                    Divider()
                } else {
                    TextField("Search scripts: names, comments, conditions, actions", text: $search)
                        .textFieldStyle(.roundedBorder)
                        .padding(8)
                        .accessibilityIdentifier("scripts.search")
                }
                if !needle.isEmpty {
                    Text("\(nodes.filter { !$0.isGroup }.count) scripts found")
                        .font(.caption).foregroundStyle(.secondary).padding(.bottom, 4)
                        .accessibilityIdentifier("scripts.found")
                }
                List(selection: $selection) {
                    ForEach(scripts.players) { player in
                        let mine = nodes.filter { $0.playerId == player.id }
                        // Nothing inside: a plain row, no disclosure arrow to open.
                        if mine.isEmpty {
                            if needle.isEmpty { PlayerRow(player: player).tag(ScriptSelection.player(player.id)) }
                        } else {
                            DisclosureGroup(isExpanded: expansion(.player(player.id))) {
                                ForEach(mine.filter { $0.groupId == 0 }) { node in
                                    let inside = mine.filter { $0.groupId == node.id }
                                    if node.isGroup && !inside.isEmpty {
                                        DisclosureGroup(isExpanded: expansion(.node(node.id))) {
                                            ForEach(inside) { script in
                                                ScriptRow(node: script).tag(ScriptSelection.node(script.id))
                                            }
                                        } label: {
                                            ScriptRow(node: node)
                                        }
                                        .tag(ScriptSelection.node(node.id))
                                    } else {
                                        ScriptRow(node: node).tag(ScriptSelection.node(node.id))
                                    }
                                }
                            } label: {
                                PlayerRow(player: player)
                            }
                            .tag(ScriptSelection.player(player.id))
                        }
                    }
                }
                // As tall as the pane, never its rows' height: a List of plain rows only (a map without
                // scripts) otherwise asked for all of them and pushed the pane past the window.
                .frame(minHeight: 0, maxHeight: .infinity)
                .accessibilityIdentifier("scripts.tree")
            }
            .frame(width: 360)
            Divider()

            ScrollView {
                VStack(alignment: .leading, spacing: 12) {
                    switch selection {
                    case .player(let id):
                        if let player = scripts.players.first(where: { $0.id == id }) {
                            PlayerDetail(player: player)
                        }
                    case .node(let id):
                        if let node = scripts.nodes.first(where: { $0.id == id }) {
                            if node.isGroup {
                                GroupDetail(group: node, scripts: scripts.nodes.filter { $0.groupId == node.id },
                                            hints: detail.hints)
                            } else {
                                ScriptDetailView(script: node, detail: detail, highlight: needle)
                            }
                        }
                    case nil:
                        MapScriptsSummary(scripts: scripts)
                    }
                }
                .padding(16)
                .frame(maxWidth: .infinity, alignment: .leading)
                .textSelection(.enabled)
            }
            .frame(maxWidth: .infinity)
            .accessibilityIdentifier("scripts.detail")
        }
        .onChange(of: selection) { _, selected in
            if case .node(let id) = selected { detail = editor.scriptDetail(id) } else { detail = ScriptDetail() }
        }
        .onChange(of: scripts) { _, scripts in
            if scripts.isEmpty { search = "" }  // its field is not shown: nothing to search
            selection = nil
            expanded = []
            detail = ScriptDetail()
        }
    }

    /// A disclosure is open while it is expanded, and always while searching.
    private func expansion(_ item: ScriptSelection) -> Binding<Bool> {
        Binding(get: { !needle.isEmpty || expanded.contains(item) },
                set: { open in if open { expanded.insert(item) } else { expanded.remove(item) } })
    }
}

struct PlayerRow: View {
    let player: ScriptPlayer
    var body: some View {
        HStack(spacing: 6) {
            Image(systemName: player.name.isEmpty ? "circle.dashed" : player.human ? "person.fill" : "person")
                .foregroundStyle(.secondary)
            VStack(alignment: .leading, spacing: 1) {
                Text(player.label).fontWeight(.semibold)
                Text([player.faction.isEmpty ? nil : player.faction,
                      player.scriptCount == 0 ? "no scripts" : "\(player.scriptCount) scripts",
                      player.groupCount == 0 ? nil : "\(player.groupCount) groups"].compactMap { $0 }.joined(separator: " · "))
                    .font(.caption).foregroundStyle(player.hasNothing ? .tertiary : .secondary)
            }
            Spacer()
            RoleBadge(role: player.role)
            if player.problemCount > 0 { ProblemBadge(count: player.problemCount) }
        }
        .help(player.hint)
        .accessibilityElement(children: .combine)
        .accessibilityIdentifier("scripts.player.\(player.id)")
    }
}

struct RoleBadge: View {
    let role: String
    var body: some View {
        let title: String = switch role {
        case "neutral": "neutral"
        case "civilian": "map rules"
        case "skirmish": "AI template"
        case "unused": "not used in MP"
        default: ""
        }
        if !title.isEmpty {
            Text(title).font(.caption2).padding(.horizontal, 5).padding(.vertical, 1)
                .background(Color.secondary.opacity(0.15), in: Capsule())
        }
    }
}

struct ProblemBadge: View {
    let count: Int
    var body: some View {
        Label("\(count)", systemImage: "exclamationmark.triangle.fill").font(.caption2).foregroundStyle(.orange)
            .help("Conditions or actions shown as the file stores them: without a template, with other parameters "
                  + "than it, or parts that could not be read")
    }
}

/// A group or a script in the tree, with WorldBuilder's marks as tags.
struct ScriptRow: View {
    let node: ScriptNode
    var inTree = true  // the tree's rows have identifiers (the UI check clicks them), a group's list not
    var body: some View {
        HStack(spacing: 5) {
            Image(systemName: node.isGroup ? "folder" : "doc.text")
                .foregroundStyle(node.active ? Color.secondary : Color.secondary.opacity(0.4))
            Text(node.name.isEmpty ? "(no name)" : node.name)
                .foregroundStyle(node.active ? Color.primary : Color.secondary)
                .strikethrough(!node.active, color: .secondary)
                .lineLimit(1)
            Spacer(minLength: 4)
            if node.subroutine { Tag("S", "Subroutine: runs only when called") }
            if !node.isGroup {
                if node.oneShot { Tag("D", "Deactivate upon success") }
                if !(node.easy && node.normal && node.hard) {
                    Tag((node.easy ? "E" : "") + (node.normal ? "N" : "") + (node.hard ? "H" : ""),
                        "Runs only at these difficulties")
                }
                if node.delaySeconds > 0 { Tag("\(node.delaySeconds)s", "Evaluated every \(node.delaySeconds) seconds") }
            } else {
                Text("\(node.scriptCount)").font(.caption).foregroundStyle(.secondary)
            }
            if node.problemCount > 0 { ProblemBadge(count: node.problemCount) }
        }
        .help(node.label)
        .accessibilityElement(children: .combine)
        .accessibilityIdentifier(inTree ? "scripts.node.\(node.id)" : "")
    }
}

struct Tag: View {
    let text: String, help: String
    init(_ text: String, _ help: String) {
        self.text = text
        self.help = help
    }
    var body: some View {
        Text(text).font(.caption2.monospaced()).lineLimit(1).fixedSize().padding(.horizontal, 3)
            .background(Color.secondary.opacity(0.15), in: RoundedRectangle(cornerRadius: 3))
            .help(help)
    }
}

/// "This map has no scripts." and what that means in play, above the tree.
struct EmptyMapBanner: View {
    let hints: [ScriptHint]
    var body: some View {
        VStack(alignment: .leading, spacing: 3) {
            ForEach(hints, id: \.self) { hint in
                Text(hint.text)
                    .font(hint.topic == "empty" ? .title3.weight(.semibold) : .callout)
                    .foregroundStyle(hint.topic == "empty" ? Color.primary : Color.secondary)
                    .fixedSize(horizontal: false, vertical: true)
                    .help(hint.source)
            }
        }
        .padding(.horizontal, 14).padding(.vertical, 10)
        .frame(maxWidth: .infinity, alignment: .leading)
        .background(Color.accentColor.opacity(0.07))
        .accessibilityElement(children: .contain)
        .accessibilityIdentifier("scripts.empty")
    }
}

/// Its views side by side, on as many lines as the width needs.
struct WrapRow: Layout {
    var spacing: CGFloat = 6

    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        let width = proposal.width ?? .infinity
        var x: CGFloat = 0, y: CGFloat = 0, line: CGFloat = 0, widest: CGFloat = 0
        for view in subviews {
            let size = view.sizeThatFits(.unspecified)
            if x > 0 && x + size.width > width {
                y += line + spacing
                x = 0
                line = 0
            }
            x += size.width + spacing
            line = max(line, size.height)
            widest = max(widest, x - spacing)
        }
        return CGSize(width: min(widest, width), height: y + line)
    }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        var x = bounds.minX, y = bounds.minY, line: CGFloat = 0
        for view in subviews {
            let size = view.sizeThatFits(.unspecified)
            if x > bounds.minX && x + size.width > bounds.maxX {
                y += line + spacing
                x = bounds.minX
                line = 0
            }
            view.place(at: CGPoint(x: x, y: y), proposal: ProposedViewSize(size))
            x += size.width + spacing
            line = max(line, size.height)
        }
    }
}

/// Hints in plain words; where the engine does it is the tooltip.
struct HintBox: View {
    let hints: [ScriptHint]
    var body: some View {
        let hints = hints.filter { !$0.isEmptyMap && !$0.text.isEmpty }
        if !hints.isEmpty {
            VStack(alignment: .leading, spacing: 6) {
                ForEach(hints, id: \.self) { hint in
                    Label {
                        Text(hint.text).font(.callout).fixedSize(horizontal: false, vertical: true)
                    } icon: {
                        Image(systemName: hint.topic == "problem" ? "exclamationmark.triangle" : "info.circle")
                            .foregroundStyle(hint.topic == "problem" ? Color.orange : Color.accentColor)
                    }
                    .help(hint.source.isEmpty ? Text(verbatim: "") : Text(verbatim: "In the game's code: " + hint.source))
                }
            }
            .padding(10)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(Color.accentColor.opacity(0.07), in: RoundedRectangle(cornerRadius: 6))
            .accessibilityIdentifier("scripts.hints")
        }
    }
}

struct MapScriptsSummary: View {
    let scripts: MapScripts
    var body: some View {
        let count = scripts.nodes.filter { !$0.isGroup }.count
        Text("Scripts").font(.title2).fontWeight(.semibold)
        if scripts.isEmpty {
            Text("Select a player to see what the game does with it.").foregroundStyle(.secondary)
        } else {
            Text("\(count) scripts in \(scripts.nodes.filter(\.isGroup).count) groups of "
                 + "\(scripts.players.filter { $0.scriptCount > 0 }.count) of \(scripts.players.count) players. "
                 + "Select a player, a group or a script.")
                .foregroundStyle(.secondary)
        }
        HintBox(hints: scripts.hints)
    }
}

/// "No scripts", "3 scripts", "12 scripts, 2 groups".
func scriptCountText(scripts: Int, groups: Int) -> String {
    if scripts == 0 && groups == 0 { return "No scripts" }
    let count = scripts == 1 ? "1 script" : "\(scripts) scripts"
    return groups == 0 ? count : count + ", " + (groups == 1 ? "1 group" : "\(groups) groups")
}

struct PlayerDetail: View {
    let player: ScriptPlayer
    var body: some View {
        Text(player.label).font(.title2).fontWeight(.semibold).accessibilityIdentifier("scripts.detail.name")
        Grid(alignment: .leading, horizontalSpacing: 12, verticalSpacing: 4) {
            GridRow { Text("Name in the file").foregroundStyle(.secondary); Text(player.name.isEmpty ? "\"\"" : player.name) }
            GridRow { Text("Display name").foregroundStyle(.secondary); Text(player.displayName) }
            GridRow {
                Text("Faction").foregroundStyle(.secondary)
                Text(player.faction.isEmpty ? "—" : player.faction + (player.factionSide.isEmpty ? "" : " (side \(player.factionSide))"))
            }
            GridRow { Text("Human").foregroundStyle(.secondary); Text(player.human ? "yes" : "no") }
            GridRow {
                Text("Scripts").foregroundStyle(.secondary)
                Text(scriptCountText(scripts: player.scriptCount, groups: player.groupCount))
                    .accessibilityIdentifier("scripts.detail.count")
            }
        }
        HintBox(hints: [ScriptHint(topic: player.role, text: player.hint, source: player.hintSource)])
    }
}

struct GroupDetail: View {
    let group: ScriptNode
    let scripts: [ScriptNode]
    let hints: [ScriptHint]
    var body: some View {
        Text(group.name).font(.title2).fontWeight(.semibold).accessibilityIdentifier("scripts.detail.name")
        Text("WorldBuilder: " + group.label).font(.caption.monospaced()).foregroundStyle(.secondary)
        HStack {
            Tag(group.active ? "Active" : "Inactive", "")
            if group.subroutine { Tag("Subroutine", "") }
            Text("\(scripts.count) scripts").foregroundStyle(.secondary)
        }
        if !group.problem.isEmpty { Text(group.problem).foregroundStyle(.orange) }
        HintBox(hints: hints)
        ForEach(scripts) { script in ScriptRow(node: script, inTree: false) }
    }
}

/// A script: its name, comment and flags, then If, Then and Else.
struct ScriptDetailView: View {
    let script: ScriptNode
    let detail: ScriptDetail
    let highlight: String

    var body: some View {
        Text(script.name.isEmpty ? "(no name)" : script.name).font(.title2).fontWeight(.semibold)
            .accessibilityIdentifier("scripts.detail.name")
        Text("WorldBuilder: " + script.label).font(.caption.monospaced()).foregroundStyle(.secondary)
        if !script.comment.isEmpty {
            Text(script.comment).italic().fixedSize(horizontal: false, vertical: true)
                .accessibilityIdentifier("scripts.detail.comment")
        }
        // Wrapped, not one HStack: the tags side by side were wider than a small window's details and
        // squeezed the map list away.
        WrapRow(spacing: 6) {
            Tag(script.active ? "Active" : "Inactive", "")
            if script.subroutine { Tag("Subroutine", "") }
            if script.oneShot { Tag("Deactivate upon success", "") }
            Tag("Easy " + (script.easy ? "✓" : "–") + "  Normal " + (script.normal ? "✓" : "–")
                + "  Hard " + (script.hard ? "✓" : "–"), "")
            Tag(script.delaySeconds > 0 ? "Evaluate every \(script.delaySeconds) s" : "Evaluate every frame", "")
        }
        .accessibilityIdentifier("scripts.detail.flags")
        if !script.problem.isEmpty {
            Label(script.problem, systemImage: "exclamationmark.triangle").foregroundStyle(.orange)
        }
        HintBox(hints: detail.hints)

        section("If", comment: script.conditionComment, id: "if")
        let conditions = detail.lines.filter { $0.section == "if" }
        if conditions.isEmpty {
            Text("No conditions").foregroundStyle(.secondary).padding(.leading, 16)
        }
        let blocks = Array(Set(conditions.map(\.clause))).sorted()
        ForEach(Array(blocks.enumerated()), id: \.element) { index, clause in
            if index > 0 {
                Text("OR").font(.caption.bold()).foregroundStyle(.purple).padding(.leading, 16)
            }
            VStack(alignment: .leading, spacing: 4) {
                ForEach(Array(conditions.filter { $0.clause == clause }.enumerated()), id: \.element.id) { at, line in
                    LineView(line: line, joiner: at > 0 ? "AND" : nil, highlight: highlight)
                }
            }
            .padding(8)
            .frame(maxWidth: .infinity, alignment: .leading)
            .overlay(RoundedRectangle(cornerRadius: 6).stroke(Color.purple.opacity(0.35)))
            .padding(.leading, 16)
            .accessibilityElement(children: .contain)
            .accessibilityIdentifier("scripts.or.\(index)")
        }
        section("Then", comment: script.actionComment, id: "then")
        lines("then", empty: "No actions")
        let falseActions = detail.lines.filter { $0.section == "else" }
        if !falseActions.isEmpty {
            section("Else", comment: "", id: "else")
            lines("else", empty: "")
        }
    }

    @ViewBuilder private func section(_ title: String, comment: String, id: String) -> some View {
        Text(title).font(.headline).padding(.top, 6).accessibilityIdentifier("scripts.section." + id)
        if !comment.isEmpty {
            Text(comment).italic().foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
        }
    }

    @ViewBuilder private func lines(_ section: String, empty: String) -> some View {
        let all = detail.lines.filter { $0.section == section }
        if all.isEmpty && !empty.isEmpty {
            Text(empty).foregroundStyle(.secondary).padding(.leading, 16)
        }
        VStack(alignment: .leading, spacing: 4) {
            ForEach(all) { line in LineView(line: line, joiner: nil, highlight: highlight) }
        }
        .padding(.leading, 16)
    }
}

/// A condition or an action: its sentence with the parameters' values highlighted, the template it
/// is listed under, and a note when the game reads it otherwise than it looks.
struct LineView: View {
    let line: ScriptLine
    let joiner: String?
    let highlight: String

    var body: some View {
        HStack(alignment: .firstTextBaseline, spacing: 6) {
            if let joiner { Text(joiner).font(.caption.bold()).foregroundStyle(.purple).frame(width: 30, alignment: .trailing) }
            VStack(alignment: .leading, spacing: 2) {
                Text(sentence).fixedSize(horizontal: false, vertical: true)
                    .accessibilityIdentifier("scripts.line.\(line.id)")
                Text(line.templateName.isEmpty ? line.internalName : line.templateName + "  ·  " + line.internalName)
                    .font(.caption2).foregroundStyle(.tertiary)
                if !line.note.isEmpty {
                    Label(line.note, systemImage: line.status == "known" || line.status == "matched_by_name"
                          ? "info.circle" : "exclamationmark.triangle")
                        .font(.caption).foregroundStyle(line.status == "known" || line.status == "matched_by_name"
                                                        ? Color.secondary : Color.orange)
                        .fixedSize(horizontal: false, vertical: true)
                }
            }
        }
    }

    private var sentence: AttributedString {
        var text = AttributedString()
        for part in line.parts {
            var piece = AttributedString(part.text)
            if part.value {
                piece.foregroundColor = .accentColor
                piece.font = .body.bold()
                piece.backgroundColor = Color.accentColor.opacity(0.08)
            }
            if !highlight.isEmpty, part.text.lowercased().contains(highlight) {
                piece.backgroundColor = Color.yellow.opacity(0.35)
            }
            text += piece
        }
        return text
    }
}
