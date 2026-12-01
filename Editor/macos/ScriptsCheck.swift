// `END Editor --ui-check-scripts <zh> <base> <campaign map> <search text> <multiplayer map> <map without scripts> <out.txt>`
// walks the Scripts pane of the Maps mode with real input, like --ui-check (UICheck.swift, whose
// helpers it uses): a campaign map opened from the map list, the Scripts segment clicked, the player
// with the most scripts clicked in the tree and opened with → (like a user's key), a group of it, a
// script of that group; what the details show (each condition and action sentence, by its
// accessibility value) is compared with the store; then a search typed into the tree's field, a
// found script clicked; then a multiplayer map: its FactionCivilian player and an AI template player
// with their hints; then a map without scripts: it says so above the tree, no player can be opened
// (no disclosure arrow), a player's details say it has none. At the named points it writes "SHOT <name>" and waits 3 s (a screenshot can be
// taken from outside). The exit code is the number of failed checks.
import AppKit
import ApplicationServices

enum ScriptsCheck {
    struct Request {
        let zh: String, base: String, campaign: String, search: String, multiplayer: String, empty: String, out: String
    }
    static var request: Request?

    @MainActor static func parseArguments() {
        let arguments = CommandLine.arguments
        guard let at = arguments.firstIndex(of: "--ui-check-scripts") else { return }
        let values = Array(arguments[(at + 1)...])
        guard values.count == 7 else {
            FileHandle.standardError.write(
                ("usage: --ui-check-scripts <zh> <base> <campaign map> <search text> <multiplayer map> "
                    + "<map without scripts> <out.txt>\n").data(using: .utf8)!)
            exit(2)
        }
        request = Request(zh: values[0], base: values[1], campaign: values[2], search: values[3], multiplayer: values[4],
                          empty: values[5], out: values[6])
        UserDefaults.standard.set(EditorMode.maps.rawValue, forKey: "editorMode")
        UserDefaults.standard.set(MapPane.map.rawValue, forKey: "mapPane")
        UserDefaults.standard.set(values[1], forKey: "baseGameDir")
        UserDefaults.standard.set(values[0], forKey: "lastGameDir")
    }

    @MainActor static func run(_ editor: EditorModel) {
        guard let request else { return }
        Task { @MainActor in
            var report: [String] = []
            var failures: Int32 = 0
            @MainActor func log(_ line: String) {
                report.append(line)
                print(line)
                fflush(stdout)
                try? report.joined(separator: "\n").appending("\n").write(toFile: request.out, atomically: true, encoding: .utf8)
            }
            @MainActor func check(_ what: String, _ ok: Bool) {
                log((ok ? "ok    " : "FAIL  ") + what + (ok || UICheck.diagnostic.isEmpty ? "" : "\n" + UICheck.diagnostic))
                UICheck.diagnostic = ""
                if !ok { failures += 1 }
            }
            @MainActor func wait(_ what: String, timeout: Double = 30, until done: () -> Bool) async {
                let start = Date()
                while !done() {
                    if Date().timeIntervalSince(start) > timeout { check("timeout: \(what)", false); break }
                    try? await Task.sleep(nanoseconds: 20_000_000)
                }
            }
            @MainActor func settle(_ seconds: Double = 0.4) async { try? await Task.sleep(nanoseconds: UInt64(seconds * 1e9)) }
            @MainActor func shot(_ name: String) async {
                log("SHOT \(name)")
                await settle(3)
            }
            /// The text an element shows (its accessibility value, title or description).
            @MainActor func shown(_ id: String) -> String {
                guard let element = UICheck.axFind(id) else { return "" }
                return UICheck.axText(element).first { !$0.isEmpty } ?? ""
            }

            await wait("game", timeout: 180) { editor.status.state == "ready" }
            await wait("the window", timeout: 20) { NSApp.windows.contains { $0.isVisible && $0.contentView != nil } }
            guard let window = NSApp.windows.first(where: { $0.isVisible && $0.contentView != nil }),
                  let content = window.contentView else { log("no window"); exit(1) }
            NSApp.activate(ignoringOtherApps: true)
            window.makeKeyAndOrderFront(nil)
            if let screen = window.screen ?? NSScreen.main { window.setFrame(screen.visibleFrame, display: true) }
            await settle()

            @MainActor func openMap(_ name: String) async {
                if let search = PerfHarness.find(NSSearchField.self, in: content) {
                    UICheck.click(at: search.convert(NSPoint(x: search.bounds.midX, y: search.bounds.midY), to: nil), window: window)
                    await settle(0.2)
                    UICheck.post(key: "a", code: 0, modifiers: .command, window: window)
                    UICheck.typeText(name, window: window)
                    await settle(0.8)
                    if search.stringValue != name {
                        // The click did not take the focus from the scripts' search field (it keeps it
                        // after a ⌘A that emptied it): a second click, as a user clicks again.
                        log("     the map list's search had \"\(search.stringValue)\": clicked again")
                        UICheck.click(at: search.convert(NSPoint(x: search.bounds.midX, y: search.bounds.midY), to: nil),
                                      window: window)
                        await settle(0.4)
                        if search.currentEditor() == nil { window.makeFirstResponder(search) }
                        UICheck.post(key: "a", code: 0, modifiers: .command, window: window)
                        UICheck.typeText(name, window: window)
                        await settle(0.8)
                    }
                    check("the map list's search has \"\(name)\"", search.stringValue == name)
                }
                let list = editor.maps.filter { $0.name.localizedCaseInsensitiveContains(name) }
                let index = list.firstIndex { $0.name.localizedCaseInsensitiveCompare(name) == .orderedSame }
                check("the map \(name) is clicked in the map list",
                      index.map { UICheck.clickRow(showing: list[$0].name) || UICheck.clickRow($0, rows: list.count, in: window) } ?? false)
                await settle(0.5)
                await wait("the map \(name)", timeout: 90) {
                    editor.mapState == "ready" && editor.mapScene.name.localizedCaseInsensitiveCompare(name) == .orderedSame
                }
                check("the map \(name) is open", editor.mapState == "ready")
            }
            /// A click on the text a row of the tree shows (scrolled into view first).
            /// The tree's scroll view: the scrolled view under the middle of the tree's frame.
            @MainActor func treeScroll() -> NSScrollView? {
                guard let tree = UICheck.axFind("scripts.tree"), let frame = UICheck.axFrame(tree) else { return nil }
                let middle = window.convertPoint(fromScreen: NSPoint(x: frame.midX, y: frame.midY))
                return UICheck.views().filter { $0.1 === window }.compactMap { $0.0 as? NSScrollView }
                    .filter { UICheck.windowFrame(of: $0).contains(middle) }
                    .min { UICheck.windowFrame(of: $0).width < UICheck.windowFrame(of: $1).width }
            }
            /// The row `id`, scrolled to as a user scrolls the tree (the List makes rows only when shown):
            /// from the top, a page at a time.
            @MainActor func reveal(_ id: String) async -> AXUIElement? {
                guard let scroll = treeScroll() else { return UICheck.axFind(id) }
                let clip = scroll.contentView
                let limit = max((scroll.documentView?.frame.height ?? 0) - clip.bounds.height, 0)
                var y: CGFloat = 0
                while true {
                    clip.scroll(to: NSPoint(x: clip.bounds.origin.x, y: y))
                    scroll.reflectScrolledClipView(clip)
                    await settle(0.4)
                    if let node = UICheck.axFind(id), let frame = UICheck.axFrame(node),
                       let tree = UICheck.axFind("scripts.tree"), let treeFrame = UICheck.axFrame(tree),
                       treeFrame.contains(NSPoint(x: frame.midX, y: frame.midY)) { return node }
                    if y >= limit { return UICheck.axFind(id) }
                    y = min(y + clip.bounds.height * 0.6, limit)
                }
            }
            @MainActor func clickTreeText(_ id: String) async -> Bool {
                guard let node = await reveal(id) else {
                    UICheck.diagnostic = "  no row \(id)"
                    return false
                }
                UICheck.scrollToVisible(node)
                guard let rect = UICheck.axFrame(node) else { return false }
                return UICheck.click(screen: rect)
            }
            /// Selects a tree row by a click on it, and waits for the details to show it.
            @MainActor func clickTreeRow(_ id: String, _ text: String, _ what: String, detail: String) async -> Bool {
                let clicked = await clickTreeText(id)
                check("\(what) \"\(text)\" is clicked in the tree", clicked)
                guard clicked else { return false }
                await wait("its details", timeout: 10) { shown("scripts.detail.name") == detail }
                let ok = shown("scripts.detail.name") == detail
                check("the details show \"\(detail)\"", ok)
                return ok
            }
            /// Whether the tree's row with the element `id` has a disclosure arrow (nil: no such row).
            @MainActor func hasDisclosure(_ id: String) async -> Bool? {
                guard await reveal(id) != nil else { return nil }
                let app = AXUIElementCreateApplication(getpid())
                guard let row = UICheck.axFirst(under: app, { node in
                    (UICheck.axValue(node, kAXRoleAttribute) as? String) == (kAXRowRole as String)
                        && UICheck.axFirst(under: node, limit: 80, { (UICheck.axValue($0, "AXIdentifier") as? String) == id }) != nil
                }) else { return nil }
                return UICheck.axFirst(under: row, limit: 80, {
                    (UICheck.axValue($0, kAXRoleAttribute) as? String) == (kAXDisclosureTriangleRole as String)
                }) != nil
            }
            /// → opens the selected row of the tree, as a user's key does.
            @MainActor func expandSelected() async {
                UICheck.post(key: "\u{F703}", code: 124, window: window)
                await settle(0.6)
            }
            /// Every line of the script shows the store's sentence.
            @MainActor func checkLines(of script: ScriptNode) {
                let detail = editor.scriptDetail(script.id)
                let conditions = detail.lines.filter { $0.section == "if" }
                let actions = detail.lines.filter { $0.section == "then" }
                let falseActions = detail.lines.filter { $0.section == "else" }
                check("the store has its \(conditions.count) conditions in \(Set(conditions.map(\.clause)).count) OR blocks, "
                      + "\(actions.count) actions, \(falseActions.count) false actions",
                      conditions.count == script.conditionCount && actions.count == script.actionCount
                          && falseActions.count == script.falseActionCount)
                check("If and Then are shown", UICheck.exists("scripts.section.if") && UICheck.exists("scripts.section.then"))
                check("Else is shown when it has false actions",
                      UICheck.exists("scripts.section.else") == !falseActions.isEmpty)
                var wrong: [String] = []
                for line in detail.lines where shown("scripts.line.\(line.id)") != line.text {
                    wrong.append("\(line.section) \(line.clause).\(line.position): shown \"\(shown("scripts.line.\(line.id)"))\""
                                 + ", the store \"\(line.text)\"")
                }
                UICheck.diagnostic = wrong.prefix(5).map { "  " + $0 }.joined(separator: "\n")
                check("each of its \(detail.lines.count) sentences is shown as the store has it", wrong.isEmpty)
                let firstValue = detail.lines.flatMap(\.parts).first { $0.value }
                check("a sentence's parameter is one of its parts (\(firstValue?.parameterType ?? "none"): "
                      + "\"\(firstValue?.text ?? "")\")", firstValue != nil || detail.lines.isEmpty)
                if !detail.hints.isEmpty {
                    check("its \(detail.hints.count) hints are shown (\(detail.hints.map(\.topic).joined(separator: ", ")))",
                          detail.hints.allSatisfy { UICheck.exists(value: $0.text) })
                }
            }

            // A campaign map: the player with the most scripts, a group, a script.
            await openMap(request.campaign)
            let scripts = editor.mapScripts
            check("the store has its scripts: \(scripts.nodes.filter { !$0.isGroup }.count) scripts, "
                  + "\(scripts.nodes.filter(\.isGroup).count) groups, \(scripts.players.count) players",
                  scripts.nodes.contains { !$0.isGroup })
            check("the Scripts segment is clicked", UICheck.clickSegment("Legacy scripts"))
            await wait("the tree", timeout: 10) { UICheck.exists("scripts.tree") }
            check("the tree is shown", UICheck.exists("scripts.tree"))
            check("the map's hints are shown before anything is selected",
                  scripts.hints.allSatisfy { UICheck.exists(value: $0.text) })
            guard let player = scripts.players.max(by: { $0.scriptCount < $1.scriptCount }), player.scriptCount > 0 else {
                log("no player with scripts")
                exit(failures + 1)
            }
            check("the player \(player.label) with scripts has a disclosure arrow",
                  await hasDisclosure("scripts.player.\(player.id)") == true)
            if await clickTreeRow("scripts.player.\(player.id)", player.label, "the player", detail: player.label) {
                check("its hint is shown: \(player.hint)", UICheck.exists(value: player.hint))
                let count = scriptCountText(scripts: player.scriptCount, groups: player.groupCount)
                check("its count says \"\(count)\"", shown("scripts.detail.count") == count)
                await shot("campaign-player")
            }
            await expandSelected()
            let mine = scripts.nodes.filter { $0.playerId == player.id }
            var script = mine.first { !$0.isGroup && $0.groupId == 0 }
            if let group = mine.first(where: { $0.isGroup && $0.scriptCount > 0 }) {
                if await clickTreeRow("scripts.node.\(group.id)", group.name, "its group", detail: group.name) {
                    await expandSelected()
                    script = mine.first { $0.groupId == group.id }
                }
            }
            await shot("campaign-tree")
            if let script {
                if await clickTreeRow("scripts.node.\(script.id)", script.name, "the script", detail: script.name) {
                    checkLines(of: script)
                    check("its WorldBuilder label is shown", UICheck.exists(value: "WorldBuilder: " + script.label))
                }
                await shot("campaign-script")
            }

            // Search: the field, a found script.
            let needle = request.search.lowercased()
            let found = scripts.nodes.filter { !$0.isGroup && $0.searchText.contains(needle) }
            check("\"\(request.search)\" is typed into the search field",
                  await UICheck.fill("", id: "scripts.search", with: request.search, returnKey: false))
            await settle(1)
            check("the tree says scripts found: \(found.count)", shown("scripts.found") == "scripts found: \(found.count)")
            // The script with the most OR blocks among them, else the first.
            if let hit = found.max(by: { ($0.orCount, $0.falseActionCount) < ($1.orCount, $1.falseActionCount) }) {
                if await clickTreeRow("scripts.node.\(hit.id)", hit.name, "the found script", detail: hit.name) {
                    checkLines(of: hit)
                    let detail = editor.scriptDetail(hit.id)
                    check("its text has \"\(request.search)\"",
                          (hit.name + hit.comment + detail.lines.map(\.text).joined()).lowercased().contains(needle))
                }
                await shot("campaign-search")
            }
            check("the search field is cleared", await UICheck.fill("", id: "scripts.search", with: "", returnKey: false))
            await settle(0.5)

            // A multiplayer map: the civilian player (the map's rules there) and an AI template.
            await openMap(request.multiplayer)
            await wait("its scripts", timeout: 10) { UICheck.exists("scripts.tree") }
            let multiplayer = editor.mapScripts
            check("the multiplayer hint is shown", multiplayer.hints.contains { $0.topic == "multiplayer" }
                  && multiplayer.hints.allSatisfy { UICheck.exists(value: $0.text) })
            if let civilian = multiplayer.players.first(where: { $0.role == "civilian" }) {
                if await clickTreeRow("scripts.player.\(civilian.id)", civilian.label, "the FactionCivilian player", detail: civilian.label) {
                    check("its role says what the game keeps: \(civilian.hint)", UICheck.exists(value: civilian.hint))
                    check("the tree marks it \"map rules\"", UICheck.axFind("scripts.player.\(civilian.id)")
                        .map { UICheck.axText($0).joined(separator: " ").contains("map rules") } ?? false)
                }
                await expandSelected()
                if let first = multiplayer.nodes.first(where: { $0.playerId == civilian.id && !$0.isGroup && $0.groupId == 0 }) {
                    if await clickTreeRow("scripts.node.\(first.id)", first.name, "its script", detail: first.name) { checkLines(of: first) }
                }
                await shot("multiplayer-civilian")
            } else {
                check("the map has a FactionCivilian player", false)
            }
            if let template = multiplayer.players.first(where: { $0.role == "skirmish" }) {
                if await clickTreeRow("scripts.player.\(template.id)", template.label, "an AI template player", detail: template.label) {
                    check("its hint: \(template.hint)", UICheck.exists(value: template.hint))
                }
                await shot("multiplayer-ai-template")
            }

            // A map without scripts: it says so, nothing can be opened.
            await openMap(request.empty)
            await wait("its scripts", timeout: 10) { UICheck.exists("scripts.tree") }
            await settle(0.6)
            let empty = editor.mapScripts
            check("the store has no scripts for it, \(empty.players.count) players", empty.nodes.isEmpty && !empty.players.isEmpty)
            check("it says \"This map has no scripts.\" above the tree",
                  UICheck.exists("scripts.empty") && UICheck.exists(value: "This map has no scripts."))
            if let meaning = empty.hints.first(where: { $0.topic == "empty_play" }) {
                check("and what that means: \(meaning.text)", UICheck.exists(value: meaning.text))
            } else {
                check("the store says what no scripts means in play", false)
            }
            check("no search field without scripts", !UICheck.exists("scripts.search"))
            await shot("empty-map")
            var arrows: [String] = []
            for player in empty.players where await hasDisclosure("scripts.player.\(player.id)") != false {
                arrows.append(player.label)
            }
            UICheck.diagnostic = arrows.isEmpty ? "" : "  with an arrow or not found: " + arrows.joined(separator: ", ")
            check("none of its \(empty.players.count) players has a disclosure arrow", arrows.isEmpty)
            if let template = empty.players.first(where: { $0.role == "skirmish" }) {
                if await clickTreeRow("scripts.player.\(template.id)", template.label, "an AI template player", detail: template.label) {
                    check("its count says \"No scripts\"", shown("scripts.detail.count") == "No scripts")
                    check("its hint: \(template.hint)", UICheck.exists(value: template.hint))
                }
                await shot("empty-ai-template")
            }
            if let civilian = empty.players.first(where: { $0.role == "civilian" }) {
                if await clickTreeRow("scripts.player.\(civilian.id)", civilian.label, "the FactionCivilian player", detail: civilian.label) {
                    check("its hint: \(civilian.hint)", UICheck.exists(value: civilian.hint))
                }
                await shot("empty-civilian")
            }
            check("the Map segment is clicked: the map is shown again",
                  UICheck.clickSegment("Map"))
            await settle(1)
            check("the scripts are gone", !UICheck.exists("scripts.tree"))
            log(failures == 0 ? "all checks passed" : "\(failures) checks failed")
            exit(failures)
        }
    }
}
