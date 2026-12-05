// `END Editor --ui-check-passability <zh> <base> <map> <out.txt>` walks the Passability brush, the passability overlay
// and the Cliff texture tool of the Maps mode with real input (terrain phase T5), like --ui-check-textures
// (TexturesCheck.swift, UICheck.swift's helpers): the map opened from the map list; the Textures tool chosen in the
// placement bar, then Passability in its row (Impassable, the overlay drawn); the "?" of every new term; a stroke
// with the mouse on flat ground makes the cells under it impassable in one undo step, the chunk's overlay triangles
// come with it and the view draws them red; ⌘Z puts the bits back byte for byte; Passable on a steep cell clears its
// bit, ⌘Z; the overlay's switch with the Object tool; a Cliff texture click on a steep cell gives it a cliff info,
// ⌘Z; the Object tool chosen again. Everything is compared with the store (map_terrain_data, map_terrain, read with
// a connection of the check's own) and, for the overlay, with the pixels of the view rendered again. At the named
// points it writes "SHOT <name>" and waits 3 s. The exit code is the number of failed checks.
import AppKit
import ApplicationServices
import simd

enum PassabilityCheck {
    struct Request {
        let zh: String, base: String, map: String, out: String
    }
    static var request: Request?

    /// The open map's passability bits, cliff infos and heights as the store has them (map, map_terrain_data).
    struct PassabilityCells {
        var width = 0, height = 0, border = 0
        var heights = Data(), bits = Data(), cliffInfoIndexes = Data()
        var storedCliffCells = 0

        init(_ reader: StoreReader) {
            reader.rows("SELECT width, height, border, heights FROM map WHERE id = 1") { s in
                width = Int(sqlite3_column_int(s, 0))
                height = Int(sqlite3_column_int(s, 1))
                border = Int(sqlite3_column_int(s, 2))
                heights = StoreReader.blob(s, 3)
            }
            reader.rows("SELECT cell_cliff_state, cliff_info_indexes, stored_cliff_cells FROM map_terrain_data WHERE id = 1") { s in
                bits = StoreReader.blob(s, 0)
                cliffInfoIndexes = StoreReader.blob(s, 1)
                storedCliffCells = Int(sqlite3_column_int(s, 2))
            }
        }

        /// The cell under a ground point (cells lie between the samples).
        func cell(at point: SIMD2<Float>) -> (x: Int, y: Int) {
            (Int((point.x / 10).rounded(.down)) + border, Int((point.y / 10).rounded(.down)) + border)
        }

        /// The middle of a cell on the ground (world units).
        func middle(x: Int, y: Int) -> SIMD2<Float> {
            SIMD2(Float(x - border) * 10 + 5, Float(y - border) * 10 + 5)
        }

        /// The cell's stored passability bit (set: impassable), rows of (width + 7) / 8 bytes.
        func impassable(x: Int, y: Int) -> Bool {
            let index = y * ((width + 7) / 8) + (x >> 3)
            guard x >= 0, y >= 0, x < width, y < height, index < bits.count else { return false }
            return bits[bits.startIndex + index] & UInt8(1 << (x & 7)) != 0
        }

        /// The engine's rule: the highest and the lowest of the cell's corners more than 9.8 world units apart.
        func steep(x: Int, y: Int) -> Bool {
            guard x >= 0, y >= 0, x < width - 1, y < height - 1, heights.count >= width * height else { return false }
            let corners = [(x, y), (x + 1, y), (x, y + 1), (x + 1, y + 1)].map {
                Float(heights[heights.startIndex + $0.1 * width + $0.0]) * 0.625
            }
            return (corners.max() ?? 0) - (corners.min() ?? 0) > 9.8
        }

        /// The cell's cliff info (0: none).
        func cliffInfo(x: Int, y: Int) -> Int {
            let index = y * width + x
            guard x >= 0, y >= 0, (index + 1) * 2 <= cliffInfoIndexes.count else { return 0 }
            return Int(cliffInfoIndexes.withUnsafeBytes { $0.loadUnaligned(fromByteOffset: index * 2, as: Int16.self) })
        }

        /// How many cells' bits differ from another reading's.
        func changedBits(from other: PassabilityCells) -> Int {
            guard bits.count == other.bits.count else { return -1 }
            return zip(bits, other.bits).reduce(0) { $0 + ($1.0 ^ $1.1).nonzeroBitCount }
        }
    }

    @MainActor static func parseArguments() {
        let arguments = CommandLine.arguments
        guard let at = arguments.firstIndex(of: "--ui-check-passability") else { return }
        let values = Array(arguments[(at + 1)...])
        guard values.count == 4 else {
            FileHandle.standardError.write("usage: --ui-check-passability <zh> <base> <map> <out.txt>\n".data(using: .utf8)!)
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
            guard let store = StoreReader(path: String(cString: end_editor_db_path())) else { log("no store"); exit(1) }
            let items = UICheck.views().compactMap { ($0.0 as? NSSplitView)?.delegate as? NSSplitViewController }
                .flatMap(\.splitViewItems).filter { $0.behavior == .sidebar }
            for item in items { item.isCollapsed = true }
            await settle(1.2)
            let opened = PassabilityCells(store)
            log("map \(editor.mapScene.name): \(opened.width) x \(opened.height) samples, \(opened.storedCliffCells) "
                + "impassable cells stored")

            @MainActor func windowPoint(_ p: CGPoint) -> NSPoint { view.convert(NSPoint(x: p.x, y: view.bounds.height - p.y), to: nil) }
            @MainActor func ground(_ p: CGPoint) -> SIMD2<Float>? {
                state.groundPoint(at: p, size: view.bounds.size, scene: renderer.scene).map { SIMD2($0.x, $0.y) }
            }
            // Where a cell's middle shows in the view.
            @MainActor func viewPoint(_ cells: PassabilityCells, x: Int, y: Int) -> CGPoint? {
                let middle = cells.middle(x: x, y: y)
                let world = SIMD3(middle.x, middle.y, editor.mapScene.groundHeight(x: middle.x, y: middle.y))
                return state.viewPoint(of: world, size: view.bounds.size)
            }
            // The camera straight above a cell, close enough that a cell is several points wide.
            @MainActor func look(at cells: PassabilityCells, x: Int, y: Int) async {
                let middle = cells.middle(x: x, y: y)
                state.target = SIMD3(middle.x, middle.y, editor.mapScene.groundHeight(x: middle.x, y: middle.y))
                state.yaw = -.pi / 2
                state.pitch = 1.5
                state.distance = 320
                await settle(0.8)
            }
            @MainActor func clickMap(_ p: CGPoint) async {
                PerfHarness.post(mouse: .leftMouseDown, at: windowPoint(p), window: window)
                await settle(0.1)
                PerfHarness.post(mouse: .leftMouseUp, at: windowPoint(p), window: window)
            }
            @MainActor func stroke(_ points: [CGPoint]) async {
                guard let first = points.first else { return }
                PerfHarness.post(mouse: .leftMouseDown, at: windowPoint(first), window: window)
                await settle(0.1)
                for point in points.dropFirst() {
                    PerfHarness.post(mouse: .leftMouseDragged, at: windowPoint(point), window: window)
                    await settle(0.06)
                }
                PerfHarness.post(mouse: .leftMouseUp, at: windowPoint(points.last ?? first), window: window)
            }
            @MainActor func viewCaughtUp() async {
                await wait("the view", timeout: 10) {
                    renderer.scene.terrainRevision == editor.mapScene.terrainRevision
                        && renderer.scene.atlasRevision == editor.mapScene.atlasRevision
                }
            }
            @MainActor func undo(to count: Int) async {
                window.makeFirstResponder(view)
                UICheck.post(key: "z", code: 6, modifiers: .command, window: window)
                await wait("undo", timeout: 10) { editor.mapEdit.undoCount == count }
                await viewCaughtUp()
            }
            // A "?": pressed, its popover shows the core's text, pressed again to close it.
            @MainActor func helpShown(_ id: String, _ what: String, _ text: String) async {
                check("the \"?\" of \(what) is pressed", UICheck.press(id))
                await wait("its popover", timeout: 5) { UICheck.exists(id + ".text") }
                check("its popover shows the core's help: \(text.prefix(60))…", !text.isEmpty
                      && UICheck.axFind(id + ".text").map { UICheck.axText($0).contains(text) } == true)
                _ = UICheck.press(id)
                await wait("the popover to close", timeout: 5) { !UICheck.exists(id + ".text") }
            }
            @MainActor func term(_ name: String) -> String { editor.editorTerms["terrain/" + name]?.help ?? "" }
            // How red the view is around a point (the view rendered again as it is now): red minus the mean of green
            // and blue over 5 x 5 pixels.
            @MainActor func redness(at point: CGPoint) -> Double {
                renderer.overlay = editor.mapOverlay
                let width = Int(view.bounds.width), height = Int(view.bounds.height)
                guard let image = renderer.renderImage(width: width, height: height),
                      let data = image.dataProvider?.data, let bytes = CFDataGetBytePtr(data) else { return 0 }
                var total = 0.0, count = 0.0
                for dy in -2...2 {
                    for dx in -2...2 {
                        let x = Int(point.x) + dx, y = Int(point.y) + dy
                        guard x >= 0, y >= 0, x < width, y < height else { continue }
                        let pixel = bytes + y * image.bytesPerRow + x * 4  // B G R X
                        total += Double(pixel[2]) - (Double(pixel[1]) + Double(pixel[0])) / 2
                        count += 1
                    }
                }
                return count > 0 ? total / count : 0
            }
            @MainActor func chunkTriangles(x: Int, y: Int) -> Int {
                var length = 0
                store.rows("SELECT length(impassable_indices) FROM map_terrain WHERE x = \(x / 32 * 32) AND y = \(y / 32 * 32)") { s in
                    length = Int(sqlite3_column_int(s, 0))
                }
                return length / 12
            }
            // No object near a ground point (a model would hide the overlay's pixels).
            @MainActor func clearOfObjects(_ point: SIMD2<Float>, radius: Float) -> Bool {
                !editor.mapScene.objects.contains { simd_distance(SIMD2($0.position.x, $0.position.y), point) < radius }
            }
            // The cells of the playable area nearest its middle first.
            let playable = editor.mapScene.playable
            let middleCell = opened.cell(at: SIMD2((playable.x + playable.z) / 2, (playable.y + playable.w) / 2))
            @MainActor func cellsByDistance(margin: Int) -> [(x: Int, y: Int)] {
                let low = opened.cell(at: SIMD2(playable.x, playable.y))
                let high = opened.cell(at: SIMD2(playable.z, playable.w))
                var cells: [(x: Int, y: Int)] = []
                for y in (low.y + margin)..<max(low.y + margin, high.y - margin) {
                    for x in (low.x + margin)..<max(low.x + margin, high.x - margin) { cells.append((x, y)) }
                }
                return cells.sorted {
                    abs($0.x - middleCell.x) + abs($0.y - middleCell.y) < abs($1.x - middleCell.x) + abs($1.y - middleCell.y)
                }
            }

            // 1. The Textures tool, then Passability in its row: the overlay is drawn, Impassable at first.
            check("the Textures tool is chosen in the placement bar", UICheck.clickSegment("Textures"))
            await wait("a texture tool", timeout: 10) { editor.mapEditor.textureTool }
            await wait("the tool's row", timeout: 10) { UICheck.exists("textures.tool") }
            await settle(0.5)
            check("Passability is clicked in the texture tools' row", UICheck.clickSegment("Passability"))
            await wait("the passability tool", timeout: 10) { editor.mapEditor.tool == "passability" }
            check("the store's tool is passability, the overlay drawn (passability_visible), the mode impassable",
                  editor.mapEditor.tool == "passability" && editor.mapEditor.passabilityVisible
                  && editor.mapEditor.passabilityMode == "impassable")
            await wait("the brush's row", timeout: 10) { UICheck.exists("passability.mode") && UICheck.exists("textures.width") }
            check("the row shows Passable / Impassable, the brush's shape and width, no texture palette",
                  UICheck.exists("passability.mode") && UICheck.exists("textures.width")
                  && UICheck.exists("textures.brushShape") && !UICheck.exists("textures.palette"))
            check("the note says what the brush does: \(editor.mapEditor.note)", editor.mapEditor.note.contains("impassable"))

            // 2. The "?" of the brush, the mode, the bit and the overlay's switch: the core's help in a popover.
            await helpShown("textures.help.passability_brush", "the Passability brush", term("passability_brush"))
            await helpShown("textures.help.passability_mode", "Passable / Impassable", term("passability_mode"))
            await helpShown("textures.help.passability", "the passability bit", term("passability"))
            await helpShown("map.help.passability_overlay", "the passability overlay", term("passability_overlay"))

            // 3. The brush: 30 wide (3 cells), square.
            check("30 is typed into the brush's width", await UICheck.fill("", id: "textures.width", with: "30"))
            await wait("the width", timeout: 10) { editor.mapEditor.heights.brushWidth == 30 }
            check("Square is chosen", UICheck.clickSegment("Square"))
            await wait("the shape", timeout: 10) { editor.mapEditor.heights.brushShape == "square" }
            check("the store's brush is square, 30 wide", editor.mapEditor.heights.brushWidth == 30
                  && editor.mapEditor.heights.brushShape == "square")

            // 4. A stroke on flat ground (11 x 5 cells with no bit and no slope, no object on them) makes the cells
            // under it impassable in one step; the chunk's overlay triangles come; the view draws them red.
            guard let flat = cellsByDistance(margin: 8).first(where: { cell in
                (-5...5).allSatisfy { dx in
                    (-2...2).allSatisfy { dy in
                        !opened.impassable(x: cell.x + dx, y: cell.y + dy) && !opened.steep(x: cell.x + dx, y: cell.y + dy)
                    }
                } && clearOfObjects(opened.middle(x: cell.x, y: cell.y), radius: 80)
            }) else {
                check("the map has flat ground without impassable cells", false)
                finish()
            }
            let startCell = (x: flat.x - 3, y: flat.y)
            let endCell = (x: flat.x + 3, y: flat.y)
            log("      the stroke: cells \(startCell.x),\(startCell.y) to \(endCell.x),\(endCell.y) (flat, all passable)")
            await look(at: opened, x: flat.x, y: flat.y)
            guard let from = viewPoint(opened, x: startCell.x, y: startCell.y),
                  let to = viewPoint(opened, x: endCell.x, y: endCell.y),
                  let fromGround = ground(from) else {
                check("the stroke is on the ground", false)
                finish()
            }
            check("the stroke's first point is over its cell", opened.cell(at: fromGround) == startCell)
            let path = (0...8).map { CGPoint(x: from.x + (to.x - from.x) * CGFloat($0) / 8, y: from.y + (to.y - from.y) * CGFloat($0) / 8) }
            let middlePoint = viewPoint(opened, x: flat.x, y: flat.y) ?? from
            let redBefore = redness(at: middlePoint)
            let undoBefore = editor.mapEdit.undoCount
            let trianglesBefore = chunkTriangles(x: flat.x, y: flat.y)
            await stroke(path)
            check("the brush's cells are drawn under the cursor (3 cells, square)", editor.mapOverlay.cells.map {
                abs(($0.maximum - $0.minimum).x - 30) < 0.01 && !$0.round } == true)
            await wait("the stroke's step", timeout: 10) { editor.mapEdit.undoCount == undoBefore + 1 }
            await viewCaughtUp()
            await settle(0.3)
            var cells = PassabilityCells(store)
            let row = (startCell.x...endCell.x).filter { cells.impassable(x: $0, y: flat.y) }.count
            check("the cells under the stroke are impassable (\(row) of \(endCell.x - startCell.x + 1) along it, "
                  + "and the rows beside it: \(cells.impassable(x: flat.x, y: flat.y - 1)), \(cells.impassable(x: flat.x, y: flat.y + 1)))",
                  row == endCell.x - startCell.x + 1 && cells.impassable(x: flat.x, y: flat.y - 1)
                  && cells.impassable(x: flat.x, y: flat.y + 1))
            let painted = cells.changedBits(from: opened)
            check("stored_cliff_cells grew by the cells painted (\(opened.storedCliffCells) → \(cells.storedCliffCells), "
                  + "\(painted) bits changed)", cells.storedCliffCells == opened.storedCliffCells + painted && painted >= 21)
            check("one undo step for the whole stroke (\(editor.mapEdit.undoCount - undoBefore))",
                  editor.mapEdit.undoCount == undoBefore + 1)
            check("the note says what changed: \(editor.mapEditor.note)", editor.mapEditor.noteKind != "error"
                  && editor.mapEditor.note.hasPrefix("Passability"))
            check("passability_visible is 1", editor.mapEditor.passabilityVisible)
            let trianglesAfter = chunkTriangles(x: flat.x, y: flat.y)
            check("the chunk's impassable_indices has the cells (\(trianglesBefore) → \(trianglesAfter) triangles)",
                  trianglesAfter > trianglesBefore)
            check("the view took the chunks built again", renderer.scene.terrainRevision == editor.mapScene.terrainRevision)
            let redAfter = redness(at: middlePoint)
            check("the view draws the painted cells red (red over green and blue \(Int(redBefore)) → \(Int(redAfter)))",
                  redAfter > redBefore + 25)
            check("the gesture is over", editor.mapGesture.kind.isEmpty)
            await shot("impassable")

            // 5. ⌘Z: every bit back, byte for byte.
            await undo(to: undoBefore)
            cells = PassabilityCells(store)
            check("⌘Z: cell_cliff_state is as before, byte for byte", cells.bits == opened.bits)
            check("the undo count and stored_cliff_cells are back (\(editor.mapEdit.undoCount), \(cells.storedCliffCells))",
                  editor.mapEdit.undoCount == undoBefore && cells.storedCliffCells == opened.storedCliffCells)
            check("the chunk's overlay triangles are back (\(chunkTriangles(x: flat.x, y: flat.y)))",
                  chunkTriangles(x: flat.x, y: flat.y) == trianglesBefore)
            let redUndone = redness(at: middlePoint)
            check("the view no longer draws them red (\(Int(redUndone)))", redUndone < redBefore + 10)

            // 6. Passable on a steep cell (its bit set by the heights, no object near): a click with a one cell brush
            // clears just its bit; ⌘Z.
            guard let steep = cellsByDistance(margin: 4).first(where: { cell in
                opened.impassable(x: cell.x, y: cell.y) && opened.steep(x: cell.x, y: cell.y)
                    && clearOfObjects(opened.middle(x: cell.x, y: cell.y), radius: 40)
            }) else {
                check("the map has a steep impassable cell", false)
                finish()
            }
            log("      the steep cell: \(steep.x),\(steep.y)")
            check("Passable is chosen", UICheck.clickSegment("Passable"))
            await wait("passable", timeout: 10) { editor.mapEditor.passabilityMode == "passable" }
            check("the store's mode is passable", editor.mapEditor.passabilityMode == "passable")
            check("10 is typed into the brush's width", await UICheck.fill("", id: "textures.width", with: "10"))
            await wait("the width", timeout: 10) { editor.mapEditor.heights.brushWidth == 10 }
            await look(at: opened, x: steep.x, y: steep.y)
            guard let steepPoint = viewPoint(opened, x: steep.x, y: steep.y), let steepGround = ground(steepPoint),
                  opened.cell(at: steepGround) == steep else {
                check("the steep cell is under its point in the view", false)
                finish()
            }
            let redSteep = redness(at: steepPoint)
            let undoPassable = editor.mapEdit.undoCount
            await clickMap(steepPoint)
            await wait("the click's step", timeout: 10) { editor.mapEdit.undoCount == undoPassable + 1 }
            await viewCaughtUp()
            cells = PassabilityCells(store)
            check("the steep cell is passable now, no other bit changed (\(cells.changedBits(from: opened)) changed), one "
                  + "step: \(editor.mapEditor.note)", !cells.impassable(x: steep.x, y: steep.y)
                  && cells.changedBits(from: opened) == 1 && editor.mapEdit.undoCount == undoPassable + 1
                  && cells.storedCliffCells == opened.storedCliffCells - 1)
            let redCleared = redness(at: steepPoint)
            check("the view no longer draws it red (\(Int(redSteep)) → \(Int(redCleared)))", redCleared < redSteep - 25)
            await shot("passable")
            await undo(to: undoPassable)
            cells = PassabilityCells(store)
            check("⌘Z: the steep cell is impassable again, cell_cliff_state as before",
                  cells.impassable(x: steep.x, y: steep.y) && cells.bits == opened.bits
                  && editor.mapEdit.undoCount == undoPassable)
            check("Impassable is chosen again", UICheck.clickSegment("Impassable"))
            await wait("impassable", timeout: 10) { editor.mapEditor.passabilityMode == "impassable" }

            // 7. The overlay's switch: with the Object tool it is not drawn until switched on.
            check("the Object tool is chosen", UICheck.clickSegment("Object"))
            await wait("object", timeout: 10) { editor.mapEditor.tool == "object" }
            await settle(0.6)  // the bar loses the texture row's second line: the controls move down
            check("with the Object tool the overlay is not drawn (passability_visible 0)",
                  !editor.mapEditor.passabilityVisible && !editor.mapEditor.passabilityShown)
            let redHidden = redness(at: steepPoint)
            check("the steep cell is not red (\(Int(redHidden)))", redHidden < redSteep - 25)
            check("the Passability switch is clicked", UICheck.press("map.showPassability"))
            await wait("the overlay", timeout: 10) { editor.mapEditor.passabilityShown }
            check("passability_shown and passability_visible are 1",
                  editor.mapEditor.passabilityShown && editor.mapEditor.passabilityVisible)
            let redShown = redness(at: steepPoint)
            check("the steep cell is red again (\(Int(redShown)))", redShown > redHidden + 25)
            await shot("overlay")
            check("the Passability switch is clicked again", UICheck.press("map.showPassability"))
            await wait("no overlay", timeout: 10) { !editor.mapEditor.passabilityShown }
            check("passability_shown and passability_visible are 0",
                  !editor.mapEditor.passabilityShown && !editor.mapEditor.passabilityVisible)

            // 8. Cliff texture: a click on a steep cell without a cliff info stretches its texture (a cliff info),
            // one step; ⌘Z.
            await settle(0.6)
            check("the Textures tool again picks Passability, used last", UICheck.clickSegment("Textures"))
            await wait("passability", timeout: 10) { editor.mapEditor.tool == "passability" }
            await settle(0.5)
            check("Cliff texture is clicked in the texture tools' row", UICheck.clickSegment("Cliff texture"))
            await wait("cliff texture", timeout: 10) { editor.mapEditor.tool == "cliff_texture" }
            check("the store's tool is cliff_texture, the overlay not drawn",
                  editor.mapEditor.tool == "cliff_texture" && !editor.mapEditor.passabilityVisible)
            await settle(0.5)
            await helpShown("textures.help.cliff_texture", "Cliff texture", term("cliff_texture"))
            await helpShown("textures.help.cliff_info", "cliff info", term("cliff_info"))
            guard let cliff = cellsByDistance(margin: 4).first(where: { cell in
                opened.steep(x: cell.x, y: cell.y) && opened.cliffInfo(x: cell.x, y: cell.y) == 0
                    && clearOfObjects(opened.middle(x: cell.x, y: cell.y), radius: 40)
            }) else {
                check("the map has a steep cell without a cliff info", false)
                finish()
            }
            log("      the cliff cell: \(cliff.x),\(cliff.y)")
            await look(at: opened, x: cliff.x, y: cliff.y)
            guard let cliffPoint = viewPoint(opened, x: cliff.x, y: cliff.y), let cliffGround = ground(cliffPoint),
                  opened.cell(at: cliffGround) == cliff else {
                check("the cliff cell is under its point in the view", false)
                finish()
            }
            let undoCliff = editor.mapEdit.undoCount
            await clickMap(cliffPoint)
            await wait("the cliff's step", timeout: 10) { editor.mapEdit.undoCount == undoCliff + 1 }
            await viewCaughtUp()
            cells = PassabilityCells(store)
            check("the clicked cell has a cliff info (\(cells.cliffInfo(x: cliff.x, y: cliff.y))), one step: "
                  + editor.mapEditor.note, cells.cliffInfo(x: cliff.x, y: cliff.y) > 0
                  && editor.mapEdit.undoCount == undoCliff + 1 && editor.mapEditor.noteKind != "error")
            await shot("cliff")
            await undo(to: undoCliff)
            cells = PassabilityCells(store)
            check("⌘Z: the cell has no cliff info, the cliff infos as opened",
                  cells.cliffInfo(x: cliff.x, y: cliff.y) == 0 && cells.cliffInfoIndexes == opened.cliffInfoIndexes
                  && editor.mapEdit.undoCount == undoCliff)

            // 9. The Object tool again.
            check("the Object tool is chosen", UICheck.clickSegment("Object"))
            await wait("object", timeout: 10) { editor.mapEditor.tool == "object" }
            finish()
        }
    }
}
