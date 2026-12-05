// `END Editor --ui-check-heights <zh> <base> <map> <out.txt>` walks the height tools of the Maps mode with
// real input (terrain phase T2), like --ui-check-water (WaterCheck.swift, UICheck.swift's helpers): the map
// opened from the map list; the Heights tool chosen in the placement bar (Raise, the store's settings in
// its fields); the "?" of the tool opened; the brush's width and the strength typed; a stroke with the
// mouse (a press in the middle of the view, drags across, the release) raises the ground under the cursor
// in one undo step, the view takes the chunks built again, the objects follow the ground; ⌘Z puts the
// ground back; Plateau and Smooth strokes; the Ramp tool's drag between two points makes a ramp, undone;
// the Object tool chosen again. Everything is compared with the store. At the named points it writes
// "SHOT <name>" and waits 3 s. The exit code is the number of failed checks.
import AppKit
import ApplicationServices
import simd

enum HeightsCheck {
    struct Request {
        let zh: String, base: String, map: String, out: String
    }
    static var request: Request?

    @MainActor static func parseArguments() {
        let arguments = CommandLine.arguments
        guard let at = arguments.firstIndex(of: "--ui-check-heights") else { return }
        let values = Array(arguments[(at + 1)...])
        guard values.count == 4 else {
            FileHandle.standardError.write("usage: --ui-check-heights <zh> <base> <map> <out.txt>\n".data(using: .utf8)!)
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
            @MainActor func clickElement(_ id: String) -> Bool {
                guard let element = UICheck.axFind(id) else {
                    UICheck.diagnostic = "  no element \(id)"
                    return false
                }
                UICheck.scrollToVisible(element)
                if let rect = UICheck.axFrame(element), UICheck.click(screen: rect) { return true }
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

            // The map, from the map list (the precondition; through the model when the row cannot be clicked).
            await wait("the map list", timeout: 60) { !editor.maps.isEmpty }
            let name = editor.maps.first { $0.path == request.map }?.name
                ?? URL(fileURLWithPath: request.map).deletingPathExtension().lastPathComponent
            var clicked = false
            if let index = editor.maps.firstIndex(where: { $0.path == request.map }),
               UICheck.clickRow(index, rows: editor.maps.count, in: window) {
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
                log("      the map list's row was not reachable: \(name) opened through the model")
                editor.openMap(request.map)
            }
            await wait("the map", timeout: 90) { editor.mapState == "ready" && editor.mapScene.key.hasPrefix(request.map + "#") }
            guard let view = PerfHarness.find(MapMTKView.self, in: content), let renderer = view.renderer,
                  let state = view.state else { log("no map view"); exit(1) }
            await wait("the map view's upload", timeout: 30) { renderer.shownSceneKey == editor.mapScene.key }
            let items = UICheck.views().compactMap { ($0.0 as? NSSplitView)?.delegate as? NSSplitViewController }
                .flatMap(\.splitViewItems).filter { $0.behavior == .sidebar }
            for item in items { item.isCollapsed = true }
            await settle(1.2)
            log("map \(editor.mapScene.name): \(editor.mapScene.width) x \(editor.mapScene.height) samples, "
                + "\(editor.mapScene.terrain.count) terrain chunks")

            @MainActor func windowPoint(_ p: CGPoint) -> NSPoint { view.convert(NSPoint(x: p.x, y: view.bounds.height - p.y), to: nil) }
            @MainActor func ground(_ p: CGPoint) -> SIMD3<Float>? { state.groundPoint(at: p, size: view.bounds.size, scene: renderer.scene) }
            // The store's height of the sample nearest a ground point (world units).
            @MainActor func sample(_ point: SIMD2<Float>) -> Float {
                let scene = editor.mapScene
                let x = min(max(Int((point.x / 10 + Float(scene.border)).rounded()), 0), scene.width - 1)
                let y = min(max(Int((point.y / 10 + Float(scene.border)).rounded()), 0), scene.height - 1)
                return Float(scene.heights[scene.heights.startIndex + y * scene.width + x]) * 0.625
            }
            // A stroke with the mouse: the press, `steps` drags 80 ms apart (raise and lower apply at most
            // every 60 ms) along `points`, the release.
            @MainActor func stroke(_ points: [CGPoint]) async {
                guard let first = points.first else { return }
                PerfHarness.post(mouse: .leftMouseDown, at: windowPoint(first), window: window)
                await settle(0.1)
                for point in points.dropFirst() {
                    PerfHarness.post(mouse: .leftMouseDragged, at: windowPoint(point), window: window)
                    await settle(0.08)
                }
                PerfHarness.post(mouse: .leftMouseUp, at: windowPoint(points.last ?? first), window: window)
            }

            // 1. The Heights tool: Raise with WorldBuilder's settings.
            check("the Heights tool is chosen in the placement bar", UICheck.clickSegment("Heights"))
            await wait("the tool", timeout: 10) { editor.mapEditor.tool == "raise" }
            let heights = editor.mapEditor.heights
            check("the store's tool is raise; the brush round, 30 wide, feather 30, strength 1.875 (WorldBuilder's 3, 3, 3)",
                  editor.mapEditor.tool == "raise" && heights.brushShape == "round" && heights.brushWidth == 30
                  && heights.brushFeather == 30 && heights.strength == 1.875)
            await wait("the tool's row", timeout: 10) { UICheck.exists("heights.width") }
            check("the bar shows the height tools (Raise to Ramp) and the brush's fields",
                  ["Raise", "Lower", "Plateau", "Smooth", "Ramp"].allSatisfy { label in
                      UICheck.views().contains { view in
                          guard let control = view.0 as? NSSegmentedControl, !control.isHiddenOrHasHiddenAncestor else { return false }
                          return (0..<control.segmentCount).contains { control.label(forSegment: $0) == label }
                      }
                  } && UICheck.exists("heights.feather") && UICheck.exists("heights.strength"))

            // 2. Its "?": the core's help.
            if let help = editor.editorTerms["raise"] {
                check("the \"?\" of Raise is clicked", clickElement("heights.help.tool"))
                await settle(0.6)
                check("its popover shows the core's help", UICheck.exists(value: help.help))
                UICheck.post(key: "\u{1b}", code: 53, window: window)
                await settle(0.4)
            } else {
                check("the store has the help of the term raise", false)
            }

            // 3. The brush: 60 wide, strength 5 (8 steps).
            check("60 is typed into the brush's width", await UICheck.fill("", id: "heights.width", with: "60"))
            await wait("the width", timeout: 10) { editor.mapEditor.heights.brushWidth == 60 }
            check("5 is typed into the strength", await UICheck.fill("", id: "heights.strength", with: "5"))
            await wait("the strength", timeout: 10) { editor.mapEditor.heights.strength == 5 }
            check("the store's brush is 60 wide, the strength 5", editor.mapEditor.heights.brushWidth == 60
                  && editor.mapEditor.heights.strength == 5)

            // 4. A stroke: the ground under the cursor rises; one undo step; the view's chunks and the objects follow.
            state.frame(renderer.scene, top: true)
            await settle(0.8)
            let middle = CGPoint(x: view.bounds.midX, y: view.bounds.midY)
            let path = (0...8).map { CGPoint(x: middle.x + CGFloat($0) * 12, y: middle.y) }
            guard let start = ground(middle), path.allSatisfy({ ground($0) != nil }) else {
                check("the stroke is on the ground", false)
                finish()
            }
            let startXY = SIMD2(start.x, start.y)
            let before = sample(startXY)
            let undoBefore = editor.mapEdit.undoCount
            let revisionBefore = editor.mapScene.terrainRevision
            let objectsBefore = Dictionary(uniqueKeysWithValues: editor.mapScene.objects.map { ($0.id, $0.position.z) })
            await stroke(path)
            await wait("the stroke's step", timeout: 10) { editor.mapEdit.undoCount == undoBefore + 1 }
            await wait("the view", timeout: 10) { renderer.scene.terrainRevision == editor.mapScene.terrainRevision }
            let after = sample(startXY)
            check(String(format: "the ground under the press rose from %.3f to %.3f", before, after), after > before)
            check("one undo step for the whole stroke (\(editor.mapEdit.undoCount - undoBefore))",
                  editor.mapEdit.undoCount == undoBefore + 1)
            check("the note says what changed: \(editor.mapEditor.note)", editor.mapEditor.note.hasPrefix("Raise: "))
            let rebuilt = editor.mapScene.terrainRevisions.filter { $0 > revisionBefore }.count
            check("the view took the chunks built again (\(rebuilt) of \(editor.mapScene.terrain.count))",
                  rebuilt > 0 && rebuilt < editor.mapScene.terrain.count && renderer.scene.terrainRevision > revisionBefore)
            let moved = editor.mapScene.objects.filter { object in objectsBefore[object.id].map { abs($0 - object.position.z) > 0.01 } ?? false }
            log("      \(moved.count) objects follow the ground")
            check("the gesture is over", editor.mapGesture.kind.isEmpty)
            await shot("raised")

            // 5. ⌘Z: the ground back.
            window.makeFirstResponder(view)
            UICheck.post(key: "z", code: 6, modifiers: .command, window: window)
            await wait("undo", timeout: 10) { editor.mapEdit.undoCount == undoBefore }
            await wait("the view", timeout: 10) { renderer.scene.terrainRevision == editor.mapScene.terrainRevision }
            check(String(format: "⌘Z put the ground back at %.3f", sample(startXY)), sample(startXY) == before)
            check("the objects are back on the ground", editor.mapScene.objects.allSatisfy { object in
                objectsBefore[object.id].map { abs($0 - object.position.z) < 0.01 } ?? true })
            await shot("undone")

            // 6. Plateau and Smooth: a stroke each, one step each.
            check("Plateau is chosen", UICheck.clickSegment("Plateau"))
            await wait("plateau", timeout: 10) { editor.mapEditor.tool == "plateau" }
            await wait("its field", timeout: 10) { UICheck.exists("heights.target") }
            // A height of whole steps of 0.625 (the core rounds what is typed to one).
            let target = (min(150, before + 15) / 0.625).rounded() * 0.625
            check("\(target) is typed into the plateau's height", await UICheck.fill("", id: "heights.target", with: "\(target)"))
            await wait("the target", timeout: 10) { editor.mapEditor.heights.target == Double(target) }
            await stroke(path)
            await wait("the plateau's step", timeout: 10) { editor.mapEdit.undoCount == undoBefore + 1 }
            check(String(format: "the plateau pulled the ground under the press to %.3f (%.3f)", target, sample(startXY)),
                  sample(startXY) == target)
            check("Smooth is chosen", UICheck.clickSegment("Smooth"))
            await wait("smooth", timeout: 10) { editor.mapEditor.tool == "smooth" }
            await stroke(path.map { CGPoint(x: $0.x, y: $0.y + 30) } + path.map { CGPoint(x: $0.x, y: $0.y + 30) }.reversed())
            await wait("the smooth step", timeout: 10) { editor.mapEdit.undoCount == undoBefore + 2 }
            check("the smoothing is a step of its own: \(editor.mapEditor.note)", editor.mapEdit.undoCount == undoBefore + 2
                  && editor.mapEditor.note.hasPrefix("Smooth"))
            await shot("plateau-smooth")

            // 7. The ramp: dragged from the press to the release.
            check("Ramp is chosen", UICheck.clickSegment("Ramp"))
            await wait("ramp", timeout: 10) { editor.mapEditor.tool == "ramp" }
            check("its width field shows 40 (WorldBuilder's 20 on each side)", UICheck.exists("heights.rampWidth")
                  && editor.mapEditor.heights.rampWidth == 40)
            let rampPath = (0...10).map { CGPoint(x: middle.x - 60 + CGFloat($0) * 14, y: middle.y + 60) }
            PerfHarness.post(mouse: .leftMouseDown, at: windowPoint(rampPath[0]), window: window)
            await settle(0.1)
            for point in rampPath.dropFirst() {
                PerfHarness.post(mouse: .leftMouseDragged, at: windowPoint(point), window: window)
                await settle(0.03)
            }
            await wait("the ramp's band", timeout: 5) { editor.mapEditor.heights.ramp != nil }
            check("while dragging the store has the ramp's ends", editor.mapEditor.heights.ramp != nil
                  && editor.mapGesture.kind == "ramp")
            PerfHarness.post(mouse: .leftMouseUp, at: windowPoint(rampPath.last!), window: window)
            await wait("the ramp's step", timeout: 10) { editor.mapEdit.undoCount == undoBefore + 3 }
            check("the release made the ramp, one step: \(editor.mapEditor.note)", editor.mapEdit.undoCount == undoBefore + 3
                  && editor.mapEditor.note.hasPrefix("Ramp: "))
            await shot("ramp")
            for _ in 0..<3 {
                UICheck.post(key: "z", code: 6, modifiers: .command, window: window)
                await settle(0.3)
            }
            await wait("all undone", timeout: 10) { editor.mapEdit.undoCount == undoBefore }
            check(String(format: "three ⌘Z: the ground at the press is %.3f again", sample(startXY)), sample(startXY) == before)

            // 8. The Object tool again.
            check("the Object tool is chosen", UICheck.clickSegment("Object"))
            await wait("object", timeout: 10) { editor.mapEditor.tool == "object" }
            check("the store's tool is object", editor.mapEditor.tool == "object")
            finish()
        }
    }
}
