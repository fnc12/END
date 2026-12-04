// `END Editor --ui-check-polygons <zh> <base> <map> <out.txt>` walks the polygon triggers of the Maps
// mode with real input, like --ui-check (UICheck.swift, whose helpers it uses): the map opened from
// the map list; the "Polygon triggers" checkbox clicked (the layer and its list appear, every one with
// its name label on the map); the list searched and a row clicked (selected on the map) and framed;
// the "?" of the term opened (the core's help); the Polygon Trigger tool of the placement bar, four
// right clicks on the ground and a right click on the first point (a new one, "Area <id>", purple);
// renamed in its name field; one of its points dragged on the map; ⌘Z and Edit > Redo; deleted with its
// Delete button and undone; the checkbox clicked off; the polygon tool picked with the layer off (all
// drawn, the checkbox stays off), another tool picked (none drawn), the layer on (drawn with any tool).
// Everything is compared with the store. At the
// named points it writes "SHOT <name>" and waits 3 s (a screenshot can be taken from outside). The
// exit code is the number of failed checks.
import AppKit
import ApplicationServices
import simd

enum PolygonTriggersCheck {
    struct Request {
        let zh: String, base: String, map: String, out: String
    }
    static var request: Request?

    @MainActor static func parseArguments() {
        let arguments = CommandLine.arguments
        guard let at = arguments.firstIndex(of: "--ui-check-polygons") else { return }
        let values = Array(arguments[(at + 1)...])
        guard values.count == 4 else {
            FileHandle.standardError.write("usage: --ui-check-polygons <zh> <base> <map> <out.txt>\n".data(using: .utf8)!)
            exit(2)
        }
        request = Request(zh: values[0], base: values[1], map: values[2], out: values[3])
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
            @MainActor func finish() -> Never {
                log(failures == 0 ? "all checks passed" : "\(failures) checks failed")
                exit(failures)
            }
            @MainActor func shown(_ id: String) -> String {
                guard let element = UICheck.axFind(id) else { return "" }
                return UICheck.axText(element).first { !$0.isEmpty } ?? ""
            }
            @MainActor func clickElement(_ id: String) -> Bool {
                guard let element = UICheck.axFind(id) else {
                    UICheck.diagnostic = "  no element \(id)"
                    return false
                }
                UICheck.scrollToVisible(element)
                if let rect = UICheck.axFrame(element), UICheck.click(screen: rect) { return true }
                // Off the screen (a small screen's window): pressed the way VoiceOver presses it.
                return AXUIElementPerformAction(element, kAXPressAction as CFString) == .success
            }

            await wait("game", timeout: 180) { editor.status.state == "ready" }
            await wait("the window", timeout: 20) { NSApp.windows.contains { $0.isVisible && $0.contentView != nil } }
            guard let window = NSApp.windows.first(where: { $0.isVisible && $0.contentView != nil }),
                  let content = window.contentView else { log("no window"); exit(1) }
            NSApp.activate(ignoringOtherApps: true)
            window.makeKeyAndOrderFront(nil)
            if let screen = window.screen ?? NSScreen.main { window.setFrame(screen.visibleFrame, display: true) }
            await settle()

            // The map, from the map list.
            await wait("the map list", timeout: 60) { !editor.maps.isEmpty }
            let name = editor.maps.first { $0.path == request.map }?.name
                ?? URL(fileURLWithPath: request.map).deletingPathExtension().lastPathComponent
            // Opening the map is the precondition, not what this check is about: from the map list when it
            // can be clicked, else through the model (logged).
            let list = editor.maps.filter { $0.name.localizedCaseInsensitiveContains(name) }
            let index = editor.maps.firstIndex { $0.path == request.map }
            var clicked = false
            if let index, UICheck.clickRow(index, rows: editor.maps.count, in: window) {
                let start = Date()
                while editor.mapState != "loading" && !editor.mapScene.key.hasPrefix(request.map + "#")
                    && Date().timeIntervalSince(start) < 8 {
                    try? await Task.sleep(nanoseconds: 50_000_000)
                }
                clicked = editor.mapState == "loading" || editor.mapScene.key.hasPrefix(request.map + "#")
            }
            if clicked {
                log("ok    the map \(name) is clicked in the map list")
            } else {
                log("      the map list's row was not reachable (\(list.count) rows match): \(name) opened through the model")
                editor.openMap(request.map)
            }
            await wait("the map", timeout: 90) { editor.mapState == "ready" && editor.mapScene.key.hasPrefix(request.map + "#") }
            guard let view = PerfHarness.find(MapMTKView.self, in: content), let renderer = view.renderer,
                  let state = view.state else { log("no map view"); exit(1) }
            await wait("the map view's upload", timeout: 30) { renderer.shownSceneKey == editor.mapScene.key }
            await settle()
            // The map list is not needed any more: hidden, as a user on a small screen does, so the
            // inspector column with the polygon triggers fits on the screen.
            let app = AXUIElementCreateApplication(getpid())
            if let toggle = UICheck.axFirst(under: app, { node in
                (UICheck.axValue(node, kAXRoleAttribute) as? String) == (kAXButtonRole as String)
                    && UICheck.axText(node).contains { $0.localizedCaseInsensitiveContains("sidebar") }
            }) {
                let pressed = AXUIElementPerformAction(toggle, kAXPressAction as CFString) == .success
                log("      the toolbar's sidebar button is pressed (\(pressed)): the map list is hidden")
            } else {
                let items = NSApp.mainMenu?.items.first { $0.title == "View" }?.submenu?.items.map(\.title) ?? []
                log("      no sidebar button; View menu: " + items.joined(separator: ", "))
            }
            await settle(1.2)
            let stored = editor.mapScene.polygonTriggers
            log("map \(editor.mapScene.name): \(stored.count) polygon triggers ("
                + "\(stored.filter { $0.kind == "area" }.count) areas, \(stored.filter { $0.kind != "area" }.count) water/river)")
            check("the store has the map's polygon triggers with their points", !stored.isEmpty && stored.allSatisfy { $0.points.count >= 2 })
            guard !stored.isEmpty else { finish() }
            check("the layer is off at first, no name labels", !editor.polygonTriggerEditor.shown && renderer.polygonLabels.isEmpty)
            await shot("map-open")

            @MainActor func windowPoint(_ p: CGPoint) -> NSPoint { view.convert(NSPoint(x: p.x, y: view.bounds.height - p.y), to: nil) }
            @MainActor func ground(_ p: CGPoint) -> SIMD3<Float>? { state.groundPoint(at: p, size: view.bounds.size, scene: renderer.scene) }
            @MainActor func layoutSettled() async {
                var last = view.bounds.size, stable = 0
                let start = Date()
                while stable < 3 && Date().timeIntervalSince(start) < 5 {
                    try? await Task.sleep(nanoseconds: 150_000_000)
                    stable = view.bounds.size == last ? stable + 1 : 0
                    last = view.bounds.size
                }
            }

            // 1. The layer: the checkbox, the list, a name label for each one in view.
            check("the \"Polygon triggers\" checkbox is clicked", clickElement("map.showPolygons"))
            await wait("the layer", timeout: 10) { editor.polygonTriggerEditor.shown }
            check("the store says the layer is shown", editor.polygonTriggerEditor.shown)
            await layoutSettled()
            await wait("the list", timeout: 10) { UICheck.exists("polygons.list") }
            check("the list of polygon triggers is shown with the count \(stored.count)", shown("polygons.count") == "\(stored.count)")
            state.frame(renderer.scene, top: true)
            await settle(0.8)
            let inView = stored.filter { state.viewPoint(of: SIMD3($0.center.x, $0.center.y, 0), size: view.bounds.size).map {
                view.bounds.contains($0) } ?? false }
            check("the map draws a name label for each of the \(inView.count) in view (\(renderer.polygonLabels.count) drawn)",
                  renderer.polygonLabels.count >= inView.count && !renderer.polygonLabels.isEmpty)
            await shot("layer-on")

            // 2. The "?" of the term: the core's help.
            if let help = editor.polygonTriggerTerms["polygon_trigger"] {
                check("the \"?\" of polygon triggers (by the checkbox) is clicked", clickElement("polygon.help.layer"))
                await settle(0.6)
                check("its popover shows the core's help", UICheck.exists(value: help.help))
                UICheck.post(key: "\u{1b}", code: 53, window: window)
                await settle(0.4)
            } else {
                check("the store has the help of the term polygon_trigger", false)
            }

            // 3. Search and select: a row clicked selects it on the map; Frame moves the camera to it.
            let target = stored.first { $0.kind == "area" } ?? stored[0]
            check("\"\(target.name)\" is typed into the list's search", await UICheck.fill("", id: "polygons.search", with: target.name,
                                                                                           returnKey: false))
            await settle(0.6)
            check("its row is clicked", UICheck.clickRow(showing: target.name) || clickElement("polygons.row.\(target.id)"))
            await wait("the selection", timeout: 10) { editor.polygonTriggerEditor.selected == target.id }
            check("the store selected polygon trigger \(target.id)", editor.polygonTriggerEditor.selected == target.id)
            await wait("its details", timeout: 10) { UICheck.exists("polygons.frame") }
            check("its name is in the name field", shown("polygons.name") == target.name)
            check("its kind is shown: \(target.kindTitle)", shown("polygons.kind") == target.kindTitle)
            let before = state.target
            check("Frame is clicked", clickElement("polygons.frame"))
            await settle(0.6)
            check("the camera looks at it", simd_distance(SIMD2(state.target.x, state.target.y), target.center) < 1
                  && simd_distance(before, state.target) > 0.001 || simd_distance(SIMD2(before.x, before.y), target.center) < 1)
            await shot("selected-framed")
            let cleared = await UICheck.fill("", id: "polygons.search", with: "", returnKey: false)
            if let window = NSApp.keyWindow { UICheck.post(key: "\u{8}", code: 51, window: window) }  // Delete
            await settle(0.4)
            check("the search field is selected and emptied", cleared)

            // 4. The polygon tool: four right clicks, then the first point again.
            state.frame(renderer.scene, top: true)
            await settle(0.6)
            check("the Polygon Trigger tool is chosen in the placement bar", UICheck.clickSegment("Polygon Trigger"))
            await wait("the tool", timeout: 10) { editor.mapEditor.tool == "polygon" }
            check("the store's tool is polygon", editor.mapEditor.tool == "polygon")
            let middle = CGPoint(x: view.bounds.midX, y: view.bounds.midY)
            let corners = [CGPoint(x: middle.x - 90, y: middle.y - 60), CGPoint(x: middle.x + 90, y: middle.y - 60),
                           CGPoint(x: middle.x + 110, y: middle.y + 70), CGPoint(x: middle.x - 80, y: middle.y + 60)]
            guard corners.allSatisfy({ ground($0) != nil }) else { check("the four points are on the ground", false); finish() }
            let countBefore = editor.mapScene.polygonTriggers.count
            for (n, corner) in corners.enumerated() {
                PerfHarness.post(mouse: .rightMouseDown, at: windowPoint(corner), window: window)
                PerfHarness.post(mouse: .rightMouseUp, at: windowPoint(corner), window: window)
                await wait("point \(n + 1)", timeout: 10) { editor.polygonTriggerEditor.draft.count == n + 1 }
            }
            check("four right clicks: four points drawn (the store's map_polygon_draft)", editor.polygonTriggerEditor.draft.count == 4)
            await shot("drawing")
            PerfHarness.post(mouse: .rightMouseDown, at: windowPoint(CGPoint(x: corners[0].x + 2, y: corners[0].y + 1)), window: window)
            PerfHarness.post(mouse: .rightMouseUp, at: windowPoint(CGPoint(x: corners[0].x + 2, y: corners[0].y + 1)), window: window)
            await wait("the new polygon trigger", timeout: 10) { editor.mapScene.polygonTriggers.count == countBefore + 1 }
            guard let made = editor.mapScene.polygonTriggers.last, editor.mapScene.polygonTriggers.count == countBefore + 1 else {
                check("a right click on the first point made it", false)
                finish()
            }
            check("a right click on the first point made \"\(made.name)\" with 4 points", made.points.count == 4
                  && made.name == "Area \(made.id)")
            check("it is new, so purple, and selected", made.added && made.changed && editor.polygonTriggerEditor.selected == made.id)
            check("its points are on the ground (whole units)", made.points.allSatisfy {
                abs($0.z - renderer.scene.groundHeight(x: $0.x, y: $0.y)) <= 1 && $0.x == $0.x.rounded() })
            let undoAfterCreate = editor.mapEdit.undoCount
            await shot("created")

            // 5. Renamed in its name field.
            check("\"Strait\" is typed into its name field", await UICheck.fill("", id: "polygons.name", with: "Strait"))
            await wait("the name", timeout: 10) { editor.mapScene.polygonTriggers.last?.name == "Strait" }
            check("the store renamed it Strait, one undo step", editor.mapScene.polygonTriggers.last?.name == "Strait"
                  && editor.mapEdit.undoCount == undoAfterCreate + 1)

            // 6. A point dragged on the map: one step when released, the point where the mouse went.
            check("the Object tool is chosen again", UICheck.clickSegment("Object"))
            await settle(0.4)
            guard let corner = state.viewPoint(of: made.points[2], size: view.bounds.size) else { finish() }
            let start = windowPoint(corner)
            PerfHarness.post(mouse: .leftMouseDown, at: start, window: window)
            await settle(0.3)
            check("the press took its point 2 (\(editor.mapGesture.kind))", editor.polygonTriggerEditor.point == 2)
            for step in 1...12 {
                PerfHarness.post(mouse: .leftMouseDragged, at: NSPoint(x: start.x + CGFloat(step) * 4, y: start.y + CGFloat(step) * 2),
                                 window: window)
                try? await Task.sleep(nanoseconds: 16_000_000)
            }
            let end = NSPoint(x: start.x + 48, y: start.y + 24)
            PerfHarness.post(mouse: .leftMouseUp, at: end, window: window)
            await wait("the moved point", timeout: 10) { editor.mapScene.polygonTriggers.last?.points[2] != made.points[2] }
            let moved = editor.mapScene.polygonTriggers.last
            let endGround = ground(CGPoint(x: corner.x + 48, y: corner.y - 24))
            check("its point 2 is where the mouse let go (\(moved.map { "\($0.points[2])" } ?? "-"))",
                  moved.map { p in endGround.map { simd_distance(SIMD2(p.points[2].x, p.points[2].y), SIMD2($0.x, $0.y)) < 8 } ?? false } ?? false)
            check("one undo step", editor.mapEdit.undoCount == undoAfterCreate + 2)
            await shot("point-dragged")

            // 7. ⌘Z undoes the drag, Edit > Redo puts it back.
            UICheck.post(key: "z", code: 6, modifiers: .command, window: window)
            await wait("undo", timeout: 10) { editor.mapScene.polygonTriggers.last?.points[2] == made.points[2] }
            check("⌘Z put point 2 back", editor.mapScene.polygonTriggers.last?.points[2] == made.points[2])
            check("Edit > Redo is chosen", UICheck.menuBar("Edit", "Redo"))
            await wait("redo", timeout: 10) { editor.mapScene.polygonTriggers.last?.points[2] == moved?.points[2] }
            check("and it moved again", editor.mapScene.polygonTriggers.last?.points[2] == moved?.points[2])

            // 8. Deleted with its Delete button, then undone.
            check("its Delete button is clicked", clickElement("polygons.delete"))
            await wait("deleted", timeout: 10) { editor.mapScene.polygonTriggers.count == countBefore }
            check("the store deleted it", editor.mapScene.polygonTriggers.count == countBefore)
            UICheck.post(key: "z", code: 6, modifiers: .command, window: window)
            await wait("back", timeout: 10) { editor.mapScene.polygonTriggers.count == countBefore + 1 }
            check("⌘Z brought Strait back, selected", editor.mapScene.polygonTriggers.last?.name == "Strait"
                  && editor.polygonTriggerEditor.selected == made.id)
            await shot("strait")

            // 9. The layer off: the labels go, the selected one stays drawn.
            check("the checkbox is clicked off", clickElement("map.showPolygons"))
            await wait("hidden", timeout: 10) { !editor.polygonTriggerEditor.shown }
            await settle(0.6)
            check("the store says hidden; only the selected one's label is left (\(renderer.polygonLabels.count))",
                  !editor.polygonTriggerEditor.shown && renderer.polygonLabels.allSatisfy { $0.id == made.id })

            // 10. The polygon tool draws them without turning the layer on; another tool draws none.
            @MainActor func checkboxOn() -> Bool? {
                guard let element = UICheck.axFind("map.showPolygons") else { return nil }
                return (UICheck.axValue(element, kAXValueAttribute) as? NSNumber)?.boolValue
            }
            state.frame(renderer.scene, top: true)
            await settle(0.6)
            let inViewNow = stored.filter { state.viewPoint(of: SIMD3($0.center.x, $0.center.y, 0), size: view.bounds.size).map {
                view.bounds.contains($0) } ?? false }
            check("the Polygon Trigger tool is chosen with the layer off", UICheck.clickSegment("Polygon Trigger"))
            await wait("the tool", timeout: 10) { editor.mapEditor.tool == "polygon" }
            await wait("drawn", timeout: 10) { editor.polygonTriggerEditor.visible }
            await settle(0.6)
            check("the store says drawn, the layer still off", editor.polygonTriggerEditor.visible && !editor.polygonTriggerEditor.shown)
            check("the checkbox stays off (\(checkboxOn().map { "\($0)" } ?? "-"))", checkboxOn() == false)
            check("the map draws a name label for each of the \(inViewNow.count) in view (\(renderer.polygonLabels.count) drawn)",
                  renderer.polygonLabels.count >= inViewNow.count && !renderer.polygonLabels.isEmpty)
            await shot("tool-draws")
            check("the Object tool is chosen", UICheck.clickSegment("Object"))
            await wait("not drawn", timeout: 10) { editor.mapEditor.tool == "object" && !editor.polygonTriggerEditor.visible }
            await settle(0.6)
            check("the store says not drawn, none selected", !editor.polygonTriggerEditor.visible
                  && editor.polygonTriggerEditor.selected == nil)
            check("the map draws no polygon trigger (\(renderer.polygonLabels.count) labels)", renderer.polygonLabels.isEmpty)
            check("the polygon list is gone from the inspector", !UICheck.exists("polygons.list"))
            await shot("tool-left")
            check("the checkbox is clicked on", clickElement("map.showPolygons"))
            await wait("the layer", timeout: 10) { editor.polygonTriggerEditor.shown && editor.polygonTriggerEditor.visible }
            check("the Waypoint tool is chosen", UICheck.clickSegment("Waypoint"))
            await wait("the waypoint tool", timeout: 10) { editor.mapEditor.tool == "waypoint" }
            await settle(0.6)
            check("with the layer on they are drawn with the Waypoint tool too (\(renderer.polygonLabels.count) labels)",
                  editor.polygonTriggerEditor.visible && renderer.polygonLabels.count >= inViewNow.count
                  && !renderer.polygonLabels.isEmpty)
            finish()
        }
    }
}
