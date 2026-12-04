// `END Editor --ui-check-new-map <zh> <base> <name> <out.txt>` walks File > New Map… with real input, like
// --ui-check-water (UICheck.swift's helpers): the sheet from the File menu (⌘N's item), with the core's
// defaults and the "?" help of its terms; a name, size, border and base height typed, a texture and the
// number of start positions chosen in their pop-ups; Create; the new map made, saved into the game's Maps
// folder and shown in the Maps mode with its start labels; a start waypoint dragged with the mouse (one undo
// step, ⌘Z puts it back); the sheet again with the same name asks before it replaces the map. Everything is
// compared with the store. At the named points it writes "SHOT <name>" and waits 3 s. The exit code is the
// number of failed checks.
import AppKit
import ApplicationServices
import simd

enum NewMapCheck {
    struct Request {
        let zh: String, base: String, name: String, out: String
    }
    static var request: Request?

    @MainActor static func parseArguments() {
        let arguments = CommandLine.arguments
        guard let at = arguments.firstIndex(of: "--ui-check-new-map") else { return }
        let values = Array(arguments[(at + 1)...])
        guard values.count == 4 else {
            FileHandle.standardError.write("usage: --ui-check-new-map <zh> <base> <name> <out.txt>\n".data(using: .utf8)!)
            exit(2)
        }
        request = Request(zh: values[0], base: values[1], name: values[2], out: values[3])
        // Starts in the Objects mode: the new map must switch the window to the Maps mode.
        UserDefaults.standard.set(EditorMode.objects.rawValue, forKey: "editorMode")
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
            @MainActor func finish() -> Never {
                log(failures == 0 ? "all checks passed" : "\(failures) checks failed")
                exit(failures)
            }
            @MainActor func value(_ id: String) -> String {
                guard let element = UICheck.axFind(id) else { return "" }
                return (UICheck.axValue(element, kAXValueAttribute) as? String) ?? ""
            }

            await wait("game", timeout: 180) { editor.status.state == "ready" }
            await wait("the window", timeout: 20) { NSApp.windows.contains { $0.isVisible && $0.contentView != nil } }
            guard let window = NSApp.windows.first(where: { $0.isVisible && $0.contentView != nil }),
                  let content = window.contentView else { log("no window"); exit(1) }
            NSApp.activate(ignoringOtherApps: true)
            window.makeKeyAndOrderFront(nil)
            if let screen = window.screen ?? NSScreen.main { window.setFrame(screen.visibleFrame, display: true) }
            await settle()
            await wait("the new map defaults", timeout: 20) { !editor.newMapDefaults.texture.isEmpty }
            let maps = EditorModel.userMapsFolder(forGame: request.zh)
            let target = maps.appendingPathComponent(request.name, isDirectory: true)
                .appendingPathComponent(request.name + ".endmap").path
            try? FileManager.default.removeItem(atPath: (target as NSString).deletingLastPathComponent)
            @MainActor func sheetUp() -> Bool { window.attachedSheet?.isVisible == true }

            // 1. The sheet, from the File menu, with the core's defaults.
            let item = NSApp.mainMenu?.items.first { $0.title == "File" }?.submenu?.items.first { $0.title == "New Map…" }
            check("File > New Map… is in the menu with ⌘N", item?.keyEquivalent == "n" && item?.keyEquivalentModifierMask == .command)
            check("File > New Map… is chosen", UICheck.menuBar("File", "New Map…"))
            await wait("the sheet", timeout: 5) { sheetUp() }
            await settle()
            let defaults = editor.newMapDefaults
            check("the sheet shows WorldBuilder's defaults: \(value("newMap.width")) × \(value("newMap.height")), border "
                  + "\(value("newMap.border")), base height \(value("newMap.baseHeight"))",
                  sheetUp() && value("newMap.width") == "100" && value("newMap.height") == "100" && value("newMap.border") == "30"
                  && value("newMap.baseHeight") == "10" && defaults.width == 100 && defaults.border == 30)
            check("the texture pop-up starts at the core's default \(defaults.texture)",
                  UICheck.axFind("newMap.texture").map { UICheck.axText($0).contains { $0.hasPrefix(defaults.texture + " ") } } == true)
            // Its "?" help: the core's text, in a popover.
            for (id, term) in [("newMap.help.size", "size"), ("newMap.help.startPositions", "start_positions"),
                               ("newMap.help.defaultWater", "default_water"), ("newMap.help.sides", "sides")] {
                let help = editor.editorTerms[term]?.help ?? ""
                check("the \"?\" of \(term) is clicked", UICheck.press(id))
                await wait("its popover", timeout: 5) { UICheck.exists(id + ".text") }
                check("its popover shows the core's help: \(help.prefix(50))…", !help.isEmpty && UICheck.exists(value: help))
                UICheck.press(id)  // a second click closes it
                await wait("the popover to close", timeout: 5) { !UICheck.exists(id + ".text") }
            }
            await settle()

            // 2. A name, a size, border and height typed; a texture and four start positions chosen; Create.
            check("the name \(request.name) is typed", await UICheck.fill("Name of the map", id: "newMap.name", with: request.name, returnKey: false))
            check("120 is typed into the width", await UICheck.fill("Width", id: "newMap.width", with: "120", returnKey: false))
            check("100 is typed into the height", await UICheck.fill("Height", id: "newMap.height", with: "100", returnKey: false))
            check("20 is typed into the border", await UICheck.fill("Border", id: "newMap.border", with: "20", returnKey: false))
            let baseField = UICheck.field(id: "newMap.baseHeight")?.0
            check("12.5 is typed into the base height", await UICheck.fill("Base height", id: "newMap.baseHeight", with: "12.5", returnKey: false))
            await settle()
            log("      base height field: '\(baseField?.stringValue ?? "-")' placeholder '\(baseField?.placeholderString ?? "-")', "
                + "the element says '\(value("newMap.baseHeight"))', responder \(String(describing: (NSApp.keyWindow?.firstResponder as? NSTextView)?.string))")
            let texture = editor.terrainTextures.filter(\.available).dropFirst().first
            var texturePicked = false
            if let texture {
                texturePicked = await UICheck.pick(
                    texture.name + "  (" + texture.terrainClass + (texture.restrictConstruction ? ", no building" : "") + ")",
                    from: "newMap.texture")
            }
            check("a second texture \(texture?.name ?? "-") is chosen in the pop-up", texturePicked)
            check("4 start positions are chosen in the pop-up", await UICheck.pick("4", from: "newMap.startPositions"))
            await settle()
            check("the fields show what was typed: \(value("newMap.name")), \(value("newMap.width")) × \(value("newMap.height")), "
                  + "border \(value("newMap.border")), base height \(value("newMap.baseHeight"))",
                  value("newMap.width") == "120" && value("newMap.height") == "100" && value("newMap.border") == "20"
                  && value("newMap.baseHeight") == "12.5")
            await shot("new-map-sheet")
            check("Create is clicked", UICheck.press("newMap.create"))
            await wait("the new map", timeout: 120) { editor.mapState == "ready" && editor.mapEdit.savedPath == target }
            await wait("the sheet to close", timeout: 5) { !sheetUp() }
            check("the new map is made and opened, the sheet closed: \(editor.mapEditor.note)",
                  !sheetUp() && editor.mapEdit.savedPath == target && !editor.mapEdit.edited)
            check("saved in the game's Maps folder as \(request.name)/\(request.name).endmap",
                  (try? Data(contentsOf: URL(fileURLWithPath: target)).prefix(15)) == Data("SQLite format 3".utf8))
            await wait("the new map's scene", timeout: 20) { editor.mapScene.width == 160 }
            check("the map is 160 × 140 samples (120 × 100 cells, border 20) at 12.5: \(editor.mapScene.width) × "
                  + "\(editor.mapScene.height), \(editor.mapScene.groundHeight(x: 600, y: 500))",
                  editor.mapScene.width == 160 && editor.mapScene.height == 140
                  && abs(editor.mapScene.groundHeight(x: 600, y: 500) - 12.5) < 0.01)
            await wait("the Maps mode", timeout: 10) { PerfHarness.find(MapMTKView.self, in: content) != nil }
            guard let view = PerfHarness.find(MapMTKView.self, in: content), let renderer = view.renderer,
                  let state = view.state else { check("the window switched to the Maps mode and shows the map", false); finish() }
            await wait("the map view's upload", timeout: 30) { renderer.shownSceneKey == editor.mapScene.key }
            check("the window switched to the Maps mode and shows the new map", renderer.shownSceneKey == editor.mapScene.key)
            let starts = editor.mapScene.objects.filter { $0.start != 0 }.sorted { $0.start < $1.start }
            check("four start waypoints Player_1..4_Start: \(starts.map(\.start))", starts.map(\.start) == [1, 2, 3, 4])
            check("the map's players: the skirmish sides and four start positions (\(editor.mapPlayers.count))",
                  editor.mapPlayers.filter { $0.start != 0 }.count == 4 && editor.mapPlayers.contains { $0.team == "teamPlyrCivilian" })
            check("its water: the Default Water at \(defaults.waterHeight)",
                  editor.mapScene.polygonTriggers.contains { $0.name == "Default Water" && $0.kind == "water" })
            await settle(1)
            check("the view draws its four start labels (\(renderer.startLabels.count))", renderer.startLabels.count == 4)
            await shot("new-map-shown")

            // 3. A start waypoint dragged with the mouse: clicked, then dragged; one undo step, ⌘Z puts it back.
            @MainActor func windowPoint(_ p: CGPoint) -> NSPoint { view.convert(NSPoint(x: p.x, y: view.bounds.height - p.y), to: nil) }
            let first = starts[0]
            /// A point of the view where start 1's waypoint is the nearest object under the cursor.
            @MainActor func pointOnFirst() -> CGPoint? {
                guard let middle = state.viewPoint(of: first.position + SIMD3(0, 0, 3), size: view.bounds.size) else { return nil }
                for radius in stride(from: 0, through: 24, by: 3) {
                    for dx in stride(from: -radius, through: radius, by: 3) {
                        for dy in stride(from: -radius, through: radius, by: 3) where abs(dx) == radius || abs(dy) == radius {
                            let p = CGPoint(x: middle.x + CGFloat(dx), y: middle.y + CGFloat(dy))
                            if renderer.hits(at: p, size: view.bounds.size).first == first.id { return p }
                        }
                    }
                }
                return nil
            }
            /// Until the map view keeps its size (the inspector column opens with a selection, animated).
            @MainActor func layoutSettled() async {
                var last = view.bounds.size, stable = 0
                let start = Date()
                while stable < 3 && Date().timeIntervalSince(start) < 5 {
                    try? await Task.sleep(nanoseconds: 150_000_000)
                    stable = view.bounds.size == last ? stable + 1 : 0
                    last = view.bounds.size
                }
            }
            let on = pointOnFirst()
            check("start 1's waypoint is under the cursor somewhere in the view", on != nil)
            if var on {
                PerfHarness.post(mouse: .leftMouseDown, at: windowPoint(on), window: window)
                PerfHarness.post(mouse: .leftMouseUp, at: windowPoint(on), window: window)
                await settle(0.6)
                check("a click selected start 1", editor.mapSelection == [first.id])
                await layoutSettled()
                if let again = pointOnFirst() { on = again }
                let undoBefore = editor.mapEdit.undoCount
                PerfHarness.post(mouse: .leftMouseDown, at: windowPoint(on), window: window)
                await settle(0.3)
                log("      pressed: gesture '\(editor.mapGesture.kind)', hits \(renderer.hits(at: on, size: view.bounds.size))")
                for step in 1...16 {
                    PerfHarness.post(mouse: .leftMouseDragged, at: windowPoint(CGPoint(x: on.x + CGFloat(step) * 4, y: on.y)), window: window)
                    try? await Task.sleep(nanoseconds: 16_000_000)
                }
                log("      dragged: gesture '\(editor.mapGesture.kind)'")
                PerfHarness.post(mouse: .leftMouseUp, at: windowPoint(CGPoint(x: on.x + 64, y: on.y)), window: window)
                await settle(0.8)
                await wait("the move", timeout: 5) { editor.mapEdit.undoCount == undoBefore + 1 }
                let moved = editor.mapScene.objects.first { $0.id == first.id }
                log("      after the drag: \(editor.mapEditor.note) | undo \(undoBefore) -> \(editor.mapEdit.undoCount)")
                check("the drag moved start 1 (\(first.position.x), \(first.position.y) -> \(moved?.position.x ?? 0), \(moved?.position.y ?? 0)), one undo step",
                      moved.map { simd_distance(SIMD2($0.position.x, $0.position.y), SIMD2(first.position.x, first.position.y)) > 5 } == true
                      && editor.mapEdit.undoCount == undoBefore + 1 && editor.mapEdit.edited)
                UICheck.post(key: "z", code: 6, modifiers: .command, window: window)
                await settle(0.8)
                let back = editor.mapScene.objects.first { $0.id == first.id }
                check("⌘Z put it back", back.map { simd_distance($0.position, first.position) < 0.01 } == true)
            }

            // 4. The same name again: the sheet asks before it replaces the map; Cancel.
            check("File > New Map… is chosen again", UICheck.menuBar("File", "New Map…"))
            await wait("the sheet", timeout: 5) { sheetUp() }
            check("the name \(request.name) is typed again", await UICheck.fill("Name of the map", id: "newMap.name", with: request.name, returnKey: false))
            await settle()
            check("the sheet asks before it replaces \(request.name) (Replace)", UICheck.exists("newMap.conflict")
                  && UICheck.axFind("newMap.create").map { UICheck.axText($0).contains("Replace") } == true)
            check("its Cancel is clicked", UICheck.press("newMap.cancel"))
            await wait("the sheet to close", timeout: 5) { !sheetUp() }
            check("Cancel made nothing: the map is still the one made", !sheetUp() && editor.mapEdit.savedPath == target)
            finish()
        }
    }
}
