// `END Editor --ui-check-textures <zh> <base> <map> <out.txt>` walks the texture tools of the Maps mode with real
// input (terrain phase T3), like --ui-check-heights (HeightsCheck.swift, UICheck.swift's helpers): the map opened
// from the map list; the Textures tool chosen in the placement bar (Paint, the core's default texture); the "?" of
// the tool; the palette opened and a texture the map does not use yet clicked in it, its "?" and the Class's;
// a Paint stroke with the mouse lays that texture under the cursor in one undo step, blends its edges, makes the
// terrain texture again (atlas_revision) and the view uploads it; ⌘Z takes it all back; the Eyedropper picks the
// texture under a click; a Fill click changes a region in one step, ⌘Z; a Blend click blends the edges of a region
// laid without blends; the Object tool chosen again. Everything is compared with the store (map_terrain_data,
// map_terrain_classes, read with a connection of the check's own). At the named points it writes "SHOT <name>"
// and waits 3 s. The exit code is the number of failed checks.
import AppKit
import ApplicationServices
import simd

enum TexturesCheck {
    struct Request {
        let zh: String, base: String, map: String, out: String
    }
    static var request: Request?

    /// The open map's texture cells as the store has them (map_terrain_data, map_terrain_classes).
    struct TextureCells {
        var width = 0, height = 0, border = 0
        var tiles = Data(), blends = Data(), extraBlends = Data(), blendTiles = Data()
        var classes: [(name: String, firstTile: Int, tiles: Int, cells: Int)] = []

        init(_ reader: StoreReader) {
            reader.rows("SELECT width, height, border FROM map WHERE id = 1") { s in
                width = Int(sqlite3_column_int(s, 0))
                height = Int(sqlite3_column_int(s, 1))
                border = Int(sqlite3_column_int(s, 2))
            }
            reader.rows("""
                SELECT tile_indexes, blend_tile_indexes, extra_blend_indexes, blend_tile_tiles FROM map_terrain_data
                WHERE id = 1
                """) { s in
                tiles = StoreReader.blob(s, 0)
                blends = StoreReader.blob(s, 1)
                extraBlends = StoreReader.blob(s, 2)
                blendTiles = StoreReader.blob(s, 3)
            }
            reader.rows("SELECT name, first_tile, num_tiles, cells FROM map_terrain_classes WHERE edge = 0 ORDER BY position") { s in
                classes.append((StoreReader.text(s, 0), Int(sqlite3_column_int(s, 1)), Int(sqlite3_column_int(s, 2)),
                                Int(sqlite3_column_int(s, 3))))
            }
        }

        private func int16(_ data: Data, _ index: Int) -> Int {
            guard index >= 0, (index + 1) * 2 <= data.count else { return 0 }
            return Int(data.withUnsafeBytes { $0.loadUnaligned(fromByteOffset: index * 2, as: Int16.self) })
        }

        private func int32(_ data: Data, _ index: Int) -> Int {
            guard index >= 0, (index + 1) * 4 <= data.count else { return -1 }
            return Int(data.withUnsafeBytes { $0.loadUnaligned(fromByteOffset: index * 4, as: Int32.self) })
        }

        /// The texture class of a tile index (its tile is index >> 2).
        func textureClass(tileIndex: Int) -> String {
            let tile = tileIndex >> 2
            return classes.first { $0.firstTile >= 0 && tile >= $0.firstTile && tile < $0.firstTile + $0.tiles }?.name ?? ""
        }

        /// The cell under a ground point (cells lie between the samples).
        func cell(at point: SIMD2<Float>) -> (x: Int, y: Int) {
            (Int((point.x / 10).rounded(.down)) + border, Int((point.y / 10).rounded(.down)) + border)
        }

        /// The cell's base texture, and the textures blended over it (none: "").
        func textures(x: Int, y: Int) -> (base: String, blend: String, extra: String) {
            guard x >= 0, y >= 0, x < width - 1, y < height - 1 else { return ("", "", "") }
            let cell = y * width + x
            let blend = int16(blends, cell)
            let extra = int16(extraBlends, cell)
            return (textureClass(tileIndex: int16(tiles, cell)),
                    blend > 0 ? textureClass(tileIndex: int32(blendTiles, blend)) : "",
                    extra > 0 ? textureClass(tileIndex: int32(blendTiles, extra)) : "")
        }

        /// The cells within `margin` of a rectangle of cells (inclusive) whose blend or extra blend is `texture`,
        /// their base being another.
        func blendedCells(of texture: String, x0: Int, y0: Int, x1: Int, y1: Int, margin: Int) -> Int {
            var count = 0
            for y in (y0 - margin)...(y1 + margin) {
                for x in (x0 - margin)...(x1 + margin) {
                    let cell = textures(x: x, y: y)
                    if cell.base != texture && (cell.blend == texture || cell.extra == texture) { count += 1 }
                }
            }
            return count
        }
    }

    @MainActor static func parseArguments() {
        let arguments = CommandLine.arguments
        guard let at = arguments.firstIndex(of: "--ui-check-textures") else { return }
        let values = Array(arguments[(at + 1)...])
        guard values.count == 4 else {
            FileHandle.standardError.write("usage: --ui-check-textures <zh> <base> <map> <out.txt>\n".data(using: .utf8)!)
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
            // A click on the element at its middle with posted mouse events (the Accessibility press when it has no frame).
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
            guard let store = StoreReader(path: String(cString: end_editor_db_path())) else { log("no store"); exit(1) }
            let items = UICheck.views().compactMap { ($0.0 as? NSSplitView)?.delegate as? NSSplitViewController }
                .flatMap(\.splitViewItems).filter { $0.behavior == .sidebar }
            for item in items { item.isCollapsed = true }
            await settle(1.2)
            let opened = TextureCells(store)
            @MainActor func atlasSlots() -> Int {
                var slots = -1
                store.rows("SELECT atlas_slots FROM map_texture_usage WHERE id = 1") { s in slots = Int(sqlite3_column_int(s, 0)) }
                return slots
            }
            let openedSlots = atlasSlots()
            log("map \(editor.mapScene.name): \(editor.mapScene.width) x \(editor.mapScene.height) samples, texture classes "
                + opened.classes.map { "\($0.name) (\($0.cells) cells)" }.joined(separator: ", "))
            await wait("the swatches", timeout: 60) { !editor.textureSwatches.isEmpty }
            log("      \(editor.terrainTextures.count) Terrain.ini textures, \(editor.textureSwatches.count) swatches read")

            @MainActor func windowPoint(_ p: CGPoint) -> NSPoint { view.convert(NSPoint(x: p.x, y: view.bounds.height - p.y), to: nil) }
            @MainActor func ground(_ p: CGPoint) -> SIMD2<Float>? {
                state.groundPoint(at: p, size: view.bounds.size, scene: renderer.scene).map { SIMD2($0.x, $0.y) }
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
            @MainActor func undo(to count: Int) async {
                window.makeFirstResponder(view)
                UICheck.post(key: "z", code: 6, modifiers: .command, window: window)
                await wait("undo", timeout: 10) { editor.mapEdit.undoCount == count }
                await wait("the view", timeout: 10) {
                    renderer.scene.terrainRevision == editor.mapScene.terrainRevision
                        && renderer.scene.atlasRevision == editor.mapScene.atlasRevision
                }
            }
            // A popover's controls (the palette's folders and textures, every "?"): the Accessibility press, what
            // VoiceOver does (a posted click is sent to the window under the popover, the map).
            @MainActor func press(_ id: String) -> Bool { UICheck.press(id) }
            // A "?": pressed, its popover shows the core's text, pressed again to close it.
            @MainActor func helpShown(_ id: String, _ what: String, _ text: String) async {
                check("the \"?\" of \(what) is pressed", press(id))
                await wait("its popover", timeout: 5) { UICheck.exists(id + ".text") }
                check("its popover shows the core's help: \(text.prefix(60))…", !text.isEmpty
                      && UICheck.axFind(id + ".text").map { UICheck.axText($0).contains(text) } == true)
                _ = press(id)
                await wait("the popover to close", timeout: 5) { !UICheck.exists(id + ".text") }
            }
            @MainActor func paletteOpen() async -> Bool {
                if UICheck.exists("textures.help.class") { return true }
                guard clickElement("textures.palette") else { return false }
                await wait("the palette", timeout: 5) { UICheck.exists("textures.help.class") }
                return UICheck.exists("textures.help.class")
            }
            // Opens the folder of `texture`'s Class in the open palette.
            @MainActor func folderOpen(_ texture: TerrainTextureItem) async -> Bool {
                if !UICheck.exists("textures.item.\(texture.name)") {
                    _ = press("textures.class.\(texture.terrainClass)")
                    await wait("its folder", timeout: 5) { UICheck.exists("textures.item.\(texture.name)") }
                }
                return UICheck.exists("textures.item.\(texture.name)")
            }
            // Opens the palette, opens the folder of `texture`'s Class and presses the texture.
            @MainActor func choose(_ texture: TerrainTextureItem) async -> Bool {
                guard await paletteOpen(), await folderOpen(texture) else { return false }
                await settle(0.3)
                guard press("textures.item.\(texture.name)") else { return false }
                await wait("the texture", timeout: 10) { editor.mapEditor.texture == texture.name }
                return editor.mapEditor.texture == texture.name
            }

            // 1. The Textures tool: Paint with the core's default texture.
            check("the Textures tool is chosen in the placement bar", UICheck.clickSegment("Textures"))
            await wait("the tool", timeout: 10) { editor.mapEditor.tool == "paint" }
            let defaultTexture = editor.mapEditor.texture
            check("the store's tool is paint, its texture the core's default \(defaultTexture)",
                  editor.mapEditor.tool == "paint" && !defaultTexture.isEmpty)
            await wait("the tool's row", timeout: 10) { UICheck.exists("textures.palette") && UICheck.exists("textures.width") }
            await settle(0.5)
            let segments = ["Paint", "Fill", "Eyedropper", "Blend"].filter { label in
                UICheck.views().contains { view in
                    guard let control = view.0 as? NSSegmentedControl, !control.isHiddenOrHasHiddenAncestor else { return false }
                    return (0..<control.segmentCount).contains { control.label(forSegment: $0) == label }
                }
            }
            check("the bar shows the texture tools (\(segments.joined(separator: ", "))), the brush's width and the palette",
                  segments.count == 4 && UICheck.exists("textures.width") && UICheck.exists("textures.palette"))

            // 2. The "?" of Paint and of the texture limits: the core's help in a popover.
            await helpShown("textures.help.tool", "Paint", editor.editorTerms["terrain/paint"]?.help ?? "")
            await helpShown("textures.help.limits", "the texture limits", editor.editorTerms["terrain/texture_limits"]?.help ?? "")

            // 3. The palette: a texture the map does not use yet (of the fewest tiles, at least 2 x 2, so it fits).
            let used = Set(opened.classes.map(\.name))
            let candidates = editor.terrainTextures.filter {
                $0.paintable && $0.tiles > 0 && !used.contains($0.name) && $0.name != defaultTexture
            }
            guard let target = candidates.filter({ $0.tiles >= 4 }).min(by: { $0.tiles < $1.tiles })
                ?? candidates.min(by: { $0.tiles < $1.tiles }) else {
                check("the game has a texture the map does not use", false)
                finish()
            }
            log("      the texture to paint: \(target.name) (Class \(target.terrainClass), \(target.tiles) tiles)")
            let undoPalette = editor.mapEdit.undoCount
            check("the palette opens from the bar's texture button", await paletteOpen())
            await shot("palette")
            // The terrain texture's line: the store's share of its area (map_texture_usage), its "?" the core's words
            // (and the nearer limit's when another is nearer); a texture the map could not take now is marked.
            let openedUsage = store.textureUsage()
            let usageLine = "Terrain texture: \(openedUsage.atlasPercent)% used"
            await wait("the line", timeout: 5) { UICheck.axFind("textures.usage").map { UICheck.axText($0).contains(usageLine) } == true }
            check("the palette's line reads \"\(usageLine)\" (map_texture_usage, \(atlasSlots()) slots)",
                  openedUsage.revision >= 0 && editor.textureUsage == openedUsage
                  && UICheck.axFind("textures.usage").map { UICheck.axText($0).contains(usageLine) } == true)
            let usageHelp = editor.editorTerms["terrain/texture_usage"]?.help ?? ""
            await helpShown("textures.help.usage", "the terrain texture's line",
                            openedUsage.closestNote.isEmpty ? usageHelp : usageHelp + "\n\n" + openedUsage.closestNote)
            log("      \(openedUsage.refusals.count) textures would not fit the map now")
            if let refused = editor.terrainTextures.first(where: { $0.paintable && openedUsage.refusals[$0.name] != nil }),
               let note = openedUsage.refusals[refused.name] {
                _ = await folderOpen(refused)
                check("\(refused.name) is marked: its \"?\" says why it doesn't fit (\(note.prefix(50))…)",
                      UICheck.axFind("textures.help.\(refused.name)").map { UICheck.axText($0).contains(refused.help + "\n\n" + note) } == true)
            }
            // Its "?": the Class's, RestrictConstruction's, BlendEdges', the texture's own.
            await helpShown("textures.help.class", "Class", editor.editorTerms["terrain/texture_class"]?.help ?? "")
            await helpShown("textures.help.restrictConstruction", "RestrictConstruction",
                            editor.editorTerms["terrain/restrict_construction"]?.help ?? "")
            await helpShown("textures.help.blendEdges", "BlendEdges", editor.editorTerms["terrain/blend_edges"]?.help ?? "")
            check("the folder \(target.terrainClass) opens", await folderOpen(target))
            await helpShown("textures.help.\(target.name)", target.name, target.help)
            if let disabled = editor.terrainTextures.first(where: { !$0.paintable }) {
                _ = await folderOpen(disabled)
                let enabled = UICheck.axFind("textures.item.\(disabled.name)").flatMap { UICheck.axValue($0, kAXEnabledAttribute) as? Bool }
                check("\(disabled.name) (\(disabled.blendEdges ? "BlendEdges" : "no image")) is shown but disabled",
                      enabled == false)
            }
            check("\(target.name) is pressed in the palette", await choose(target))
            await wait("the palette to close", timeout: 5) { !UICheck.exists("textures.help.class") }
            check("the store's texture is \(target.name); the palette closed; nothing painted meanwhile",
                  editor.mapEditor.texture == target.name && !UICheck.exists("textures.help.class")
                  && editor.mapEdit.undoCount == undoPalette)

            // 4. The brush: 50 wide (5 cells), square.
            check("50 is typed into the brush's width", await UICheck.fill("", id: "textures.width", with: "50"))
            await wait("the width", timeout: 10) { editor.mapEditor.heights.brushWidth == 50 }
            check("Square is chosen", UICheck.clickSegment("Square"))
            await wait("the shape", timeout: 10) { editor.mapEditor.heights.brushShape == "square" }
            check("the store's brush is square, 50 wide", editor.mapEditor.heights.brushWidth == 50
                  && editor.mapEditor.heights.brushShape == "square")

            // 5. A Paint stroke: the texture under the press, one undo step, the edges blended, the terrain texture
            // made again and uploaded.
            state.frame(renderer.scene, top: true)
            await settle(0.8)
            let middle = CGPoint(x: view.bounds.midX, y: view.bounds.midY)
            let path = (0...8).map { CGPoint(x: middle.x + CGFloat($0) * 10, y: middle.y) }
            guard let start = ground(middle), let end = ground(path.last!) else {
                check("the stroke is on the ground", false)
                finish()
            }
            let startCell = opened.cell(at: start)
            let endCell = opened.cell(at: end)
            let before = opened.textures(x: startCell.x, y: startCell.y).base
            let undoBefore = editor.mapEdit.undoCount
            let atlasBefore = editor.mapScene.atlasRevision
            let uploadsBefore = renderer.atlasUploads
            await stroke(path)
            check("the brush's cells are drawn under the cursor (5 cells, square)", editor.mapOverlay.cells.map {
                abs(($0.maximum - $0.minimum).x - 50) < 0.01 && !$0.round } == true)
            await wait("the stroke's step", timeout: 10) { editor.mapEdit.undoCount == undoBefore + 1 }
            await wait("the view", timeout: 10) {
                renderer.scene.terrainRevision == editor.mapScene.terrainRevision
                    && renderer.scene.atlasRevision == editor.mapScene.atlasRevision
            }
            var cells = TextureCells(store)
            let after = cells.textures(x: startCell.x, y: startCell.y).base
            check("the texture under the press was \(before), is \(after)", after == target.name && before != target.name)
            check("one undo step for the whole stroke (\(editor.mapEdit.undoCount - undoBefore))",
                  editor.mapEdit.undoCount == undoBefore + 1)
            check("the note says what changed: \(editor.mapEditor.note)", editor.mapEditor.noteKind != "error"
                  && editor.mapEditor.note.hasPrefix("Paint"))
            let blended = cells.blendedCells(of: target.name, x0: min(startCell.x, endCell.x) - 2, y0: startCell.y - 2,
                                             x1: max(startCell.x, endCell.x) + 2, y1: startCell.y + 2, margin: 2)
            check("the edges are blended: \(blended) cells around show \(target.name) blended over another", blended > 0)
            check("the map's texture classes have \(target.name) (\(cells.classes.first { $0.name == target.name }?.cells ?? 0) cells)",
                  cells.classes.contains { $0.name == target.name })
            check("atlas_revision grew (\(atlasBefore) → \(editor.mapScene.atlasRevision)) and the view uploaded the terrain "
                  + "texture again (\(renderer.atlasUploads - uploadsBefore))",
                  editor.mapScene.atlasRevision > atlasBefore && renderer.atlasUploads > uploadsBefore
                  && renderer.scene.atlasRevision == editor.mapScene.atlasRevision)
            check("the gesture is over", editor.mapGesture.kind.isEmpty)
            await wait("the line", timeout: 5) { editor.textureUsage == store.textureUsage() }
            let paintedSlots = atlasSlots()
            check("the terrain texture's share grew with \(target.name): \(openedSlots) → \(paintedSlots) slots, "
                  + "\(editor.textureUsage.atlasPercent)% used",
                  paintedSlots == openedSlots + target.tiles && editor.textureUsage == store.textureUsage())
            await shot("painted")

            // 6. ⌘Z: the texture, the classes and the terrain texture back.
            let uploadsPainted = renderer.atlasUploads
            await undo(to: undoBefore)
            cells = TextureCells(store)
            check("⌘Z: the texture under the press is \(before) again", cells.textures(x: startCell.x, y: startCell.y).base == before)
            check("the undo count is back (\(editor.mapEdit.undoCount))", editor.mapEdit.undoCount == undoBefore)
            check("the map's texture classes are back (\(cells.classes.map(\.name).joined(separator: ", ")))",
                  cells.classes.map(\.name) == opened.classes.map(\.name))
            await wait("the line", timeout: 5) { editor.textureUsage.atlasPercent == openedUsage.atlasPercent }
            check("the terrain texture's share is back: \(atlasSlots()) slots, \(editor.textureUsage.atlasPercent)% used",
                  atlasSlots() == openedSlots && editor.textureUsage.atlasPercent == openedUsage.atlasPercent)
            check("the terrain texture was made again and uploaded (\(renderer.atlasUploads - uploadsPainted))",
                  renderer.atlasUploads > uploadsPainted && renderer.scene.atlasRevision == editor.mapScene.atlasRevision)
            await shot("undone")

            // 7. The Eyedropper: the texture under a click becomes the one to paint with.
            check("Eyedropper is chosen", UICheck.clickSegment("Eyedropper"))
            await wait("eyedropper", timeout: 10) { editor.mapEditor.tool == "eyedropper" }
            let pick = CGPoint(x: middle.x - 40, y: middle.y + 40)
            guard let pickGround = ground(pick) else { check("the click is on the ground", false); finish() }
            let pickCell = cells.cell(at: pickGround)
            let under = cells.textures(x: pickCell.x, y: pickCell.y).base
            let undoEyedropper = editor.mapEdit.undoCount
            await clickMap(pick)
            await wait("the texture", timeout: 10) { editor.mapEditor.texture == under }
            check("the Eyedropper took \(under) from under the click (\(editor.mapEditor.texture)); no undo step",
                  editor.mapEditor.texture == under && editor.mapEdit.undoCount == undoEyedropper)

            // 8. Fill: the texture chosen again in the palette, a click fills the region in one step; ⌘Z.
            check("Fill is chosen", UICheck.clickSegment("Fill"))
            await wait("fill", timeout: 10) { editor.mapEditor.tool == "fill" }
            check("\(target.name) is clicked in the palette again", await choose(target))
            await settle(0.5)
            let undoFill = editor.mapEdit.undoCount
            let atlasFill = editor.mapScene.atlasRevision
            await clickMap(middle)
            await wait("the fill's step", timeout: 10) { editor.mapEdit.undoCount == undoFill + 1 }
            await wait("the view", timeout: 10) { renderer.scene.atlasRevision == editor.mapScene.atlasRevision }
            cells = TextureCells(store)
            let filled = cells.classes.first { $0.name == target.name }?.cells ?? 0
            check("the Fill click: \(before) under it became \(cells.textures(x: startCell.x, y: startCell.y).base), "
                  + "\(filled) cells, one step: \(editor.mapEditor.note)",
                  cells.textures(x: startCell.x, y: startCell.y).base == target.name && filled > 1
                  && editor.mapEdit.undoCount == undoFill + 1 && editor.mapScene.atlasRevision > atlasFill)
            await shot("filled")
            await undo(to: undoFill)
            cells = TextureCells(store)
            check("⌘Z: the region is \(before) again, the classes back",
                  cells.textures(x: startCell.x, y: startCell.y).base == before
                  && cells.classes.map(\.name) == opened.classes.map(\.name))

            // 9. Blend: a square laid without blends (the agent's terrain.paint ... none, as setup), then a Blend
            // click in it blends its edges outward in one step.
            let x0 = (start.x / 10).rounded(.down) * 10 - 30
            let y0 = (start.y / 10).rounded(.down) * 10 - 30
            let undoBlend = editor.mapEdit.undoCount
            editor.send("terrain.paint\trect:\(Int(x0)),\(Int(y0)),\(Int(x0 + 70)),\(Int(y0 + 70))\t\(target.name)\tnone")
            await wait("the square's step", timeout: 10) { editor.mapEdit.undoCount == undoBlend + 1 }
            cells = TextureCells(store)
            let squareCell = cells.cell(at: SIMD2(x0 + 35, y0 + 35))
            let hardEdges = cells.blendedCells(of: target.name, x0: squareCell.x - 3, y0: squareCell.y - 3,
                                               x1: squareCell.x + 3, y1: squareCell.y + 3, margin: 2)
            log("      the square laid without blends: \(hardEdges) cells blended around it")
            check("Blend is chosen", UICheck.clickSegment("Blend"))
            await wait("blend", timeout: 10) { editor.mapEditor.tool == "blend" }
            // The row's second line (the tool's settings) is laid out again for Blend.
            await wait("the \"?\" of blend tiles", timeout: 5) { UICheck.exists("textures.help.blendTile") }
            check("the \"?\" of blend tiles is in the row", UICheck.exists("textures.help.blendTile"))
            await clickMap(middle)
            await wait("the blend's step", timeout: 10) { editor.mapEdit.undoCount == undoBlend + 2 }
            cells = TextureCells(store)
            let softEdges = cells.blendedCells(of: target.name, x0: squareCell.x - 3, y0: squareCell.y - 3,
                                               x1: squareCell.x + 3, y1: squareCell.y + 3, margin: 2)
            check("the Blend click blended the square's edges (\(hardEdges) → \(softEdges) cells), one step: "
                  + editor.mapEditor.note, softEdges > hardEdges && editor.mapEdit.undoCount == undoBlend + 2)
            await shot("blended")
            await undo(to: undoBlend + 1)
            await undo(to: undoBlend)
            cells = TextureCells(store)
            check("two ⌘Z: the textures and classes are as opened",
                  cells.textures(x: startCell.x, y: startCell.y).base == before
                  && cells.classes.map(\.name) == opened.classes.map(\.name))

            // 10. The Object tool again; the Textures tool comes back with the tool used last.
            check("the Object tool is chosen", UICheck.clickSegment("Object"))
            await wait("object", timeout: 10) { editor.mapEditor.tool == "object" }
            await settle(0.6)  // the bar loses the texture row's second line: the tools move down
            check("the Textures tool again picks Blend, used last", UICheck.clickSegment("Textures"))
            await wait("blend", timeout: 10) { editor.mapEditor.tool == "blend" }
            check("the store's tool is blend", editor.mapEditor.tool == "blend")
            await settle(0.6)  // the bar takes the texture row's second line again: the tools move up
            check("the Object tool is chosen", UICheck.clickSegment("Object"))
            await wait("object", timeout: 10) { editor.mapEditor.tool == "object" }
            finish()
        }
    }
}
