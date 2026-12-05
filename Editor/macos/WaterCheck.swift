// `END Editor --ui-check-water <zh> <base> <map> <out.txt>` walks the water tool of the Maps mode with
// real input, like --ui-check-polygons (PolygonTriggersCheck.swift, UICheck.swift's helpers): the map
// opened from the map list; the Water tool chosen in the placement bar (the water areas drawn and listed,
// the polygon trigger layer stays off); every tool and Undo, Redo, Save As shown whole on the large and the
// smallest window (with and without the map list); its "?" opened; the height typed into its field (10 above the
// ground in the middle of the view); four right clicks on the ground and one on the first point (a new
// water area, "Water Area <id>", every point at that height, drawn as water); its height changed in its
// Height field and undone with ⌘Z; Fill chosen and a right click in the middle (a second water area
// traced where the water meets the ground, every point at the height); a click on the ground picks a
// water area; the Object tool chosen (the water areas' outlines gone, nothing selected). Everything is
// compared with the store. At the named points it writes "SHOT <name>" and waits 3 s. The exit code is
// the number of failed checks.
import AppKit
import ApplicationServices
import simd

enum WaterCheck {
    struct Request {
        let zh: String, base: String, map: String, out: String
    }
    static var request: Request?

    @MainActor static func parseArguments() {
        let arguments = CommandLine.arguments
        guard let at = arguments.firstIndex(of: "--ui-check-water") else { return }
        let values = Array(arguments[(at + 1)...])
        guard values.count == 4 else {
            FileHandle.standardError.write("usage: --ui-check-water <zh> <base> <map> <out.txt>\n".data(using: .utf8)!)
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
            // The map list is the split view's sidebar item (its toolbar button may sit in the
            // toolbar's overflow menu on a small screen).
            @MainActor func showSidebar(_ shown: Bool) async {
                let items = UICheck.views().compactMap { ($0.0 as? NSSplitView)?.delegate as? NSSplitViewController }
                    .flatMap(\.splitViewItems).filter { $0.behavior == .sidebar }
                for item in items { item.isCollapsed = !shown }
                log("      the map list is \(shown ? "shown" : "hidden") (\(items.count) sidebar items)")
                await settle(1.2)
            }
            await showSidebar(false)
            let stored = editor.mapScene.polygonTriggers
            log("map \(editor.mapScene.name): \(stored.count) polygon triggers ("
                + "\(stored.filter { $0.kind == "area" }.count) areas, \(stored.filter { $0.kind != "area" }.count) water/river)")
            check("the store has the map's polygon triggers with their points", !stored.isEmpty && stored.allSatisfy { $0.points.count >= 2 })
            guard !stored.isEmpty else { finish() }
            check("the polygon trigger layer is off at first, no name labels", !editor.polygonTriggerEditor.shown
                  && renderer.polygonLabels.isEmpty)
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

            // 1. The Water tool: the water areas drawn and listed, the polygon trigger layer stays off.
            let waterBefore = stored.filter { $0.water }
            check("the Water tool is chosen in the placement bar", UICheck.clickSegment("Water"))
            await wait("the tool", timeout: 10) { editor.mapEditor.tool == "water" }
            await wait("drawn", timeout: 10) { editor.polygonTriggerEditor.waterVisible }
            check("the store's tool is water, its water areas drawn, the layer off",
                  editor.mapEditor.tool == "water" && editor.polygonTriggerEditor.waterVisible
                  && !editor.polygonTriggerEditor.visible && !editor.polygonTriggerEditor.shown)
            check("the tool's mode is Area, its height WorldBuilder's 7", editor.polygonTriggerEditor.waterMode == "area"
                  && editor.polygonTriggerEditor.waterHeight == 7)
            await layoutSettled()
            await wait("the list", timeout: 10) { UICheck.exists("polygons.list") }
            check("the inspector lists the \(waterBefore.count) water areas", shown("polygons.count") == "\(waterBefore.count)")
            state.frame(renderer.scene, top: true)
            await settle(0.8)
            let waterInView = waterBefore.filter { state.viewPoint(of: SIMD3($0.center.x, $0.center.y, 0), size: view.bounds.size).map {
                view.bounds.contains($0) } ?? false }
            check("the map labels the \(waterInView.count) water areas in view and no area (\(renderer.polygonLabels.count) labels)",
                  renderer.polygonLabels.count >= waterInView.count
                  && renderer.polygonLabels.allSatisfy { label in waterBefore.contains { $0.id == label.id } })
            await shot("water-tool")

            // 1b. The placement bar shows every tool and Undo, Redo and Save As whole, inside the map's
            // column: maximized, and on the smallest window (the inspector shown) with the map list
            // hidden and shown.
            var fullWidths: [String: CGFloat] = [:]
            @MainActor func barShown(_ place: String) async {
                await layoutSettled()
                await settle(0.6)
                // The map's column, and the window's content around it: a bar too wide for the column
                // pushes the column (and the inspector after it) out of the window.
                let column = UICheck.windowFrame(of: view)
                let shownArea = column.intersection(content.convert(content.bounds, to: nil))
                check(String(format: "%@: the map column (x %.0f to %.0f) is inside the window (%.0f wide)", place, column.minX,
                             column.maxX, content.bounds.width),
                      column.minX >= -0.5 && column.maxX <= content.bounds.width + 0.5)
                var frames: [(String, NSRect?)] = []
                for label in ["Object", "Waypoint", "Road", "Bridge", "Polygon Trigger", "Water", "Heights", "Textures"] {
                    // The segment's part of its picker (a picker's segments are equally wide).
                    guard let control = UICheck.views().lazy.compactMap({ $0.0 as? NSSegmentedControl }).first(where: { control in
                        !control.isHiddenOrHasHiddenAncestor && (0..<control.segmentCount).contains { control.label(forSegment: $0) == label }
                    }), let index = (0..<control.segmentCount).first(where: { control.label(forSegment: $0) == label }) else {
                        frames.append(("the tool " + label, nil))
                        continue
                    }
                    let rect = UICheck.windowFrame(of: control)
                    check(String(format: "%@: the picker of the tool %@ has the width it needs (%.0f of %.0f)", place, label, rect.width,
                                 control.intrinsicContentSize.width), rect.width >= control.intrinsicContentSize.width - 0.5)
                    let width = rect.width / CGFloat(control.segmentCount)
                    frames.append(("the tool " + label, NSRect(x: rect.minX + width * CGFloat(index), y: rect.minY, width: width, height: rect.height)))
                }
                // The inspector column keeps its minimum width (inspectorColumnWidth(min: 280)): a map column that
                // asks for more than the window has left squeezes it and cuts its text.
                let inspectors = UICheck.views().compactMap { ($0.0 as? NSSplitView)?.delegate as? NSSplitViewController }
                    .flatMap(\.splitViewItems).filter { $0.behavior == .inspector && !$0.isCollapsed }
                if let inspector = inspectors.first {
                    let width = inspector.viewController.view.frame.width
                    check(String(format: "%@: the inspector column keeps its width (%.0f, at least %.0f; the map column %.0f)", place,
                                 width, inspector.minimumThickness, column.width), width >= min(inspector.minimumThickness, 280) - 0.5)
                }
                for id in ["placement.undo", "placement.redo", "placement.saveAs"] {
                    frames.append((id, UICheck.axFind(id).flatMap { UICheck.axFrame($0) }.map { window.convertFromScreen($0) }))
                }
                for (id, frame) in frames {
                    guard let frame else {
                        check("\(place): \(id) is shown", false)
                        continue
                    }
                    // A button as wide as on the large window (a tool's segment is checked against its picker above).
                    let full = id.hasPrefix("the tool ") ? frame.width : (fullWidths[id] ?? frame.width)
                    if fullWidths[id] == nil { fullWidths[id] = frame.width }
                    check(String(format: "%@: %@ is shown whole (x %.0f to %.0f, shown %.0f to %.0f; %.0f wide of %.0f)",
                                 place, id, frame.minX, frame.maxX, shownArea.minX, shownArea.maxX, frame.width, full),
                          frame.minX >= shownArea.minX - 0.5 && frame.maxX <= shownArea.maxX + 0.5 && frame.width >= full - 0.5)
                }
            }
            await barShown("the window filling the screen")
            let fullFrame = window.frame
            window.setFrame(NSRect(x: fullFrame.minX, y: fullFrame.maxY - 700, width: 1000, height: 700), display: true)
            await barShown(String(format: "the smallest window (%.0f wide)", window.frame.width))
            await shot("water-small-window")
            await showSidebar(true)
            await barShown(String(format: "the smallest window (%.0f wide) with the map list", window.frame.width))
            await shot("water-small-window-list")
            await showSidebar(false)
            window.setFrame(fullFrame, display: true)
            await layoutSettled()
            state.frame(renderer.scene, top: true)
            await settle(0.8)

            // 2. Its "?": the core's help.
            if let help = editor.polygonTriggerTerms["water_tool"] {
                check("the \"?\" of the Water tool is clicked", clickElement("water.help.tool"))
                await settle(0.6)
                check("its popover shows the core's help", UICheck.exists(value: help.help))
                UICheck.post(key: "\u{1b}", code: 53, window: window)
                await settle(0.4)
            } else {
                check("the store has the help of the term water_tool", false)
            }

            // 3. The height: 10 above the ground in the middle of the view.
            let middle = CGPoint(x: view.bounds.midX, y: view.bounds.midY)
            guard let center = ground(middle) else { check("the middle of the view is on the ground", false); finish() }
            let height = min(159, Int((renderer.scene.groundHeight(x: center.x, y: center.y) + 10).rounded()))
            check("\(height) is typed into the tool's height field", await UICheck.fill("", id: "water.height", with: "\(height)"))
            await wait("the height", timeout: 10) { editor.polygonTriggerEditor.waterHeight == height }
            check("the store's water tool height is \(height)", editor.polygonTriggerEditor.waterHeight == height)

            // 4. Area: four right clicks, then the first point again.
            let corners = [CGPoint(x: middle.x - 90, y: middle.y - 60), CGPoint(x: middle.x + 90, y: middle.y - 60),
                           CGPoint(x: middle.x + 110, y: middle.y + 70), CGPoint(x: middle.x - 80, y: middle.y + 60)]
            guard corners.allSatisfy({ ground($0) != nil }) else { check("the four points are on the ground", false); finish() }
            let countBefore = editor.mapScene.polygonTriggers.count
            let meshesBefore = editor.mapScene.water.count
            for (n, corner) in corners.enumerated() {
                PerfHarness.post(mouse: .rightMouseDown, at: windowPoint(corner), window: window)
                PerfHarness.post(mouse: .rightMouseUp, at: windowPoint(corner), window: window)
                await wait("point \(n + 1)", timeout: 10) { editor.polygonTriggerEditor.draft.count == n + 1 }
            }
            check("four right clicks: four points drawn (the store's map_polygon_draft)", editor.polygonTriggerEditor.draft.count == 4)
            await shot("drawing")
            PerfHarness.post(mouse: .rightMouseDown, at: windowPoint(CGPoint(x: corners[0].x + 2, y: corners[0].y + 1)), window: window)
            PerfHarness.post(mouse: .rightMouseUp, at: windowPoint(CGPoint(x: corners[0].x + 2, y: corners[0].y + 1)), window: window)
            await wait("the new water area", timeout: 10) { editor.mapScene.polygonTriggers.count == countBefore + 1 }
            guard let made = editor.mapScene.polygonTriggers.last, editor.mapScene.polygonTriggers.count == countBefore + 1 else {
                check("a right click on the first point made it", false)
                finish()
            }
            check("a right click on the first point made \"\(made.name)\", a water area with 4 points",
                  made.points.count == 4 && made.name == "Water Area \(made.id)" && made.water && made.kind == "water")
            check("every point is at the height \(height)", made.points.allSatisfy { Int($0.z) == height })
            check("it is new, so purple, and selected", made.added && made.changed && editor.polygonTriggerEditor.selected == made.id)
            await wait("its water", timeout: 10) { editor.mapScene.water.count == meshesBefore + 1 }
            check("its water is in the scene (\(editor.mapScene.water.count) water meshes)", editor.mapScene.water.count == meshesBefore + 1)
            await settle(0.6)
            check("the map labels it", renderer.polygonLabels.contains { $0.id == made.id })
            let undoAfterCreate = editor.mapEdit.undoCount
            await shot("area-made")

            // 5. Its Height field: every point; ⌘Z puts it back.
            await wait("its details", timeout: 10) { UICheck.exists("polygons.waterHeight") }
            check("its Height field shows \(height)", shown("polygons.waterHeight") == "\(height)")
            if let help = editor.polygonTriggerTerms["water_height"] {
                check("the term's help is in the store", !help.help.isEmpty)
            }
            let raised = min(159, height + 5)
            check("\(raised) is typed into its Height field", await UICheck.fill("", id: "polygons.waterHeight", with: "\(raised)"))
            await wait("raised", timeout: 10) { editor.mapScene.polygonTriggers.last?.points.allSatisfy { Int($0.z) == raised } ?? false }
            check("the store has every point at \(raised), one undo step",
                  editor.mapScene.polygonTriggers.last?.points.allSatisfy { Int($0.z) == raised } ?? false
                  && editor.mapEdit.undoCount == undoAfterCreate + 1)
            await shot("height-raised")
            if let window = NSApp.keyWindow { window.makeFirstResponder(view) }
            UICheck.post(key: "z", code: 6, modifiers: .command, window: window)
            await wait("undo", timeout: 10) { editor.mapScene.polygonTriggers.last?.points.allSatisfy { Int($0.z) == height } ?? false }
            check("⌘Z put it back at \(height)", editor.mapScene.polygonTriggers.last?.points.allSatisfy { Int($0.z) == height } ?? false)

            // 6. Fill: a right click in the middle traces a second water area at the height.
            check("Fill is chosen", UICheck.clickSegment("Fill"))
            await wait("fill", timeout: 10) { editor.polygonTriggerEditor.waterMode == "fill" }
            check("the store's water mode is fill", editor.polygonTriggerEditor.waterMode == "fill")
            let countFill = editor.mapScene.polygonTriggers.count
            // The ground point first taken as the middle, where the view shows it now (the inspector, shown since the
            // area was selected, narrows the map's column; the placement bar may take another line and the view
            // gets shorter).
            let fillPoint = state.viewPoint(of: center, size: view.bounds.size) ?? middle
            PerfHarness.post(mouse: .rightMouseDown, at: windowPoint(fillPoint), window: window)
            PerfHarness.post(mouse: .rightMouseUp, at: windowPoint(fillPoint), window: window)
            await wait("the filled water area", timeout: 20) { editor.mapScene.polygonTriggers.count == countFill + 1 }
            guard let filled = editor.mapScene.polygonTriggers.last, editor.mapScene.polygonTriggers.count == countFill + 1 else {
                check("a right click made a water area (note: \(editor.mapEditor.note))", false)
                finish()
            }
            check("a right click traced \"\(filled.name)\", a water area of \(filled.points.count) points",
                  filled.water && filled.points.count >= 3 && filled.name == "Water Area \(filled.id)")
            check("every point at \(height)", filled.points.allSatisfy { Int($0.z) == height })
            check("selected", editor.polygonTriggerEditor.selected == filled.id)
            await settle(0.6)
            await shot("filled")

            // 7. A click on the ground picks a water area there.
            PerfHarness.post(mouse: .leftMouseDown, at: windowPoint(fillPoint), window: window)
            PerfHarness.post(mouse: .leftMouseUp, at: windowPoint(fillPoint), window: window)
            await settle(0.6)
            let picked = editor.polygonTriggerEditor.selected.flatMap { id in editor.mapScene.polygonTriggers.first { $0.id == id } }
            check("a click in the middle selected a water area (\(picked?.name ?? "none"))", picked?.water == true)

            // 8. Another tool: the water areas' outlines and the selection go; the water stays.
            check("the Object tool is chosen", UICheck.clickSegment("Object"))
            await wait("not drawn", timeout: 10) { editor.mapEditor.tool == "object" && !editor.polygonTriggerEditor.waterVisible }
            await settle(0.6)
            check("the store says not drawn, none selected", !editor.polygonTriggerEditor.waterVisible
                  && editor.polygonTriggerEditor.selected == nil)
            check("the map draws no outline (\(renderer.polygonLabels.count) labels)", renderer.polygonLabels.isEmpty)
            check("the water of both is still in the scene", editor.mapScene.water.count == meshesBefore + 2)
            await shot("tool-left")
            finish()
        }
    }
}
