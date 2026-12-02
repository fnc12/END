// `END Editor --ui-check-mapobjects <zh> <base> <map name> <save name> <game app> <out.txt>` walks the
// map objects flow of the Objects mode with real input, like --ui-check (UICheck.swift, whose helpers it
// uses): the owner's scenario of README "Map objects". Open a map from the list; in the Objects mode
// select Colonel Burton, Copy to This Map… with a name typed, then type a name in game, a scale, a red
// color tint, a cost and the damage of both weapons into the copy's fields; give it Jarmen Kell's
// vehicle snipe from a slot's menu (Ability from Another Object…, the object and its button clicked in
// the sheet); select the US barracks, Edit for This Map, and put the copy into a slot with Build
// Unit…; Save Map As a name; check the map.ini and map.str written next to the map; Play. At the named
// points it writes "SHOT <name>" and waits 3 s (a screenshot can be taken from outside). The exit code
// is the number of failed checks.
import AppKit
import ApplicationServices

enum MapObjectsCheck {
    struct Request {
        let zh: String, base: String, map: String, save: String, app: String, out: String
    }
    static var request: Request?

    static let original = "AmericaInfantryColonelBurton"
    static let copy = "AmericaInfantryColonelBurtonRed"
    static let source = "GLAInfantryJarmenKell"
    static let ability = "Command_GLAInfantryJarmenKellSnipeVehicleAttack"
    static let building = "AmericaBarracks"

    @MainActor static func parseArguments() {
        let arguments = CommandLine.arguments
        guard let at = arguments.firstIndex(of: "--ui-check-mapobjects") else { return }
        let values = Array(arguments[(at + 1)...])
        guard values.count == 6 else {
            FileHandle.standardError.write("usage: --ui-check-mapobjects <zh> <base> <map name> <save name> <game app> <out.txt>\n"
                .data(using: .utf8)!)
            exit(2)
        }
        request = Request(zh: values[0], base: values[1], map: values[2], save: values[3], app: values[4], out: values[5])
        let maps = EditorModel.userMapsFolder(forGame: values[0])
        for name in [values[3], "__EditorTest"] {
            try? FileManager.default.removeItem(at: maps.appendingPathComponent(name, isDirectory: true))
        }
        UserDefaults.standard.set(EditorMode.maps.rawValue, forKey: "editorMode")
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
            @MainActor func object(_ name: String) -> ObjectItem? { editor.objects.first { $0.name == name } }
            // A click at the middle of a control, scrolled into view first (a button whose action shows a popover).
            @MainActor func clickControl(_ id: String) async -> Bool {
                guard let element = UICheck.axFind(id) else { UICheck.diagnostic = "  no control \(id)"; return false }
                UICheck.scrollToVisible(element)
                await settle(0.5)
                guard let frame = UICheck.axFrame(element) else { return false }
                return UICheck.click(screen: frame)
            }

            await wait("game", timeout: 180) { editor.status.state == "ready" }
            await wait("the window", timeout: 20) { NSApp.windows.contains { $0.isVisible && $0.contentView != nil } }
            guard let window = NSApp.windows.first(where: { $0.isVisible && $0.contentView != nil }),
                  let content = window.contentView else { log("no window"); exit(1) }
            NSApp.activate(ignoringOtherApps: true)
            window.makeKeyAndOrderFront(nil)
            // The whole screen: the screenshots show the table and the details side by side.
            if let screen = window.screen ?? NSScreen.main { window.setFrame(screen.visibleFrame, display: true) }
            await settle()
            // Shows a control (scrolls the details to it), for a screenshot.
            @MainActor func reveal(_ id: String) async {
                guard let element = UICheck.axFind(id), let ax = UICheck.axFrame(element),
                      let screenHeight = NSScreen.screens.first?.frame.height else { return }
                // The Accessibility frame (screen, origin top left) in the window, then in the form's
                // scrolled view, which is scrolled to show it.
                let screen = NSRect(x: ax.minX, y: screenHeight - ax.maxY, width: ax.width, height: ax.height)
                let inWindow = window.convertFromScreen(screen)
                for (view, owner) in UICheck.views() where owner === window {
                    guard let scroll = view as? NSScrollView, let document = scroll.documentView,
                          document.frame.height > scroll.contentView.bounds.height + 1 else { continue }
                    let local = document.convert(inWindow, from: nil)
                    if document.bounds.contains(NSPoint(x: local.midX, y: local.midY)) {
                        document.scrollToVisible(local.insetBy(dx: 0, dy: -80))
                    }
                }
                await settle(0.8)
            }
            // Scrolls the details (the rightmost scrolled form) to their end, for a screenshot: SwiftUI's
            // form makes its rows below the fold only when they are scrolled to.
            @MainActor func detailsToEnd(above: CGFloat = 0) async {
                let forms = UICheck.views().filter { $0.1 === window }.compactMap { $0.0 as? NSScrollView }
                    .filter { ($0.documentView?.frame.height ?? 0) > $0.contentView.bounds.height + 1 }
                guard let details = forms.max(by: { UICheck.windowFrame(of: $0).minX < UICheck.windowFrame(of: $1).minX }),
                      let document = details.documentView else { return }
                for _ in 0..<6 {
                    let end = document.isFlipped ? document.bounds.height - details.contentView.bounds.height : 0
                    details.contentView.scroll(to: NSPoint(x: 0, y: max(end - above, 0)))
                    details.reflectScrolledClipView(details.contentView)
                    await settle(0.4)
                }
            }

            // The map, from the Maps mode's list.
            if let search = PerfHarness.find(NSSearchField.self, in: content) {
                UICheck.click(at: search.convert(NSPoint(x: search.bounds.midX, y: search.bounds.midY), to: nil), window: window)
                await settle(0.2)
                UICheck.post(key: "a", code: 0, modifiers: .command, window: window)
                UICheck.typeText(request.map, window: window)
                await settle(0.8)
            }
            let shown = editor.maps.filter { $0.name.localizedCaseInsensitiveContains(request.map) }
            let index = shown.firstIndex { $0.name.localizedCaseInsensitiveCompare(request.map) == .orderedSame }
            check("the map \(request.map) is clicked in the map list", index.map { UICheck.clickRow($0, rows: shown.count, in: window) } ?? false)
            await wait("the map", timeout: 60) { editor.mapState == "ready" }
            check("the map is open", editor.mapState == "ready")

            check("the toolbar's Objects segment is clicked", UICheck.clickSegment("Objects"))
            await settle(1)
            @MainActor func selectRow(_ name: String) async -> Bool {
                guard let search = UICheck.views().compactMap({ $0.0 as? NSSearchField })
                    .first(where: { $0.placeholderString == "Name, model or KindOf" }) else { return false }
                let rect = UICheck.windowFrame(of: search)
                UICheck.click(at: NSPoint(x: rect.midX, y: rect.midY), window: window)
                await settle(0.2)
                UICheck.post(key: "a", code: 0, modifiers: .command, window: window)
                UICheck.typeText(name, window: window)
                await settle(1)
                return UICheck.clickRow(showing: name)
            }
            check("the row \(original) is clicked", await selectRow(original))
            await wait("its model", timeout: 30) { editor.modelState == "ready" || editor.modelState == "error" }
            check("the preview shows its model (\(editor.preview.parts.count) parts)", editor.modelState == "ready")
            check("it is a game object: Copy to This Map… and Edit for This Map are shown",
                  UICheck.exists("mapobj.copy") && UICheck.exists("mapobj.override"))

            // Copy to This Map…: the popover, a name typed, Copy.
            check("Copy to This Map… is clicked", UICheck.press("mapobj.copy"))
            await wait("the popover", timeout: 5) { UICheck.exists("mapobj.copy.name") }
            check("the copy's name is typed", await UICheck.fill("Name", id: "mapobj.copy.name", with: copy, returnKey: false))
            await settle(0.5)
            check("Copy is clicked", UICheck.press("mapobj.copy.confirm"))
            await wait("the sheet to close", timeout: 5) { window.attachedSheet == nil }
            await wait("the copy", timeout: 10) { object(copy)?.layer == "copy" }
            check("\(copy) is a copy of \(original) on this map", object(copy)?.layer == "copy" && object(copy)?.parent == original)
            await wait("its editor", timeout: 10) { UICheck.exists("mapobj.field.scale") && UICheck.exists("mapobj.field.displayName") }
            await settle(1)
            check("the copy is selected and its fields are shown", UICheck.exists("mapobj.field.scale"))
            check("its command set has + Add Button", UICheck.exists("mapobj.add"))
            check("the table marks it \"Map copy\"", UICheck.exists("objects.layer.copy"))

            @MainActor func type(_ id: String, _ text: String, _ what: String, until done: @escaping () -> Bool) async {
                let steps = editor.mapEdit.undoCount
                check(what + ": \"\(text)\" typed", await UICheck.fill("", id: id, with: text))
                await wait(what, timeout: 10, until: done)
                check(what + " is in the store", done())
                check(what + ": one undo step", editor.mapEdit.undoCount == steps + 1)
            }
            await type("mapobj.field.displayName", "Red Burton", "its name in game") { object(copy)?.displayText == "Red Burton" }
            await type("mapobj.field.scale", "2", "scale 2") { object(copy)?.scale == 2 }
            await type("mapobj.tint.g.field", "0.3", "tint green 0.3") { abs((object(copy)?.tint.y ?? 1) - 0.3) < 0.001 }
            await type("mapobj.tint.b.field", "0.3", "tint blue 0.3") { abs((object(copy)?.tint.z ?? 1) - 0.3) < 0.001 }
            await type("mapobj.field.buildCost", "3000", "cost 3000") { object(copy)?.buildCost == 3000 }
            await type("mapobj.damage.PRIMARY", "250", "primary damage 250") {
                editor.layerWeapons.contains { $0.object == copy && $0.slot == "PRIMARY" && $0.damage == 250 && $0.mapWeapon }
            }
            await type("mapobj.damage.SECONDARY", "500", "secondary damage 500") {
                editor.layerWeapons.contains { $0.object == copy && $0.slot == "SECONDARY" && $0.damage == 500 && $0.mapWeapon }
            }
            check("the preview draws it scaled and tinted (\(editor.preview.parts.count) parts)", UICheck.exists("preview.scaleTint"))

            // Jarmen Kell's vehicle snipe into slot 3.
            await detailsToEnd(above: 560)  // the command set in view, as a user scrolls to it
            check("slot 3 is clicked", await clickControl("mapobj.slot.3"))
            await wait("its actions", timeout: 5) { UICheck.exists("mapobj.slotAction.ability") }
            check("Ability from Another Object… is clicked", UICheck.press("mapobj.slotAction.ability"))
            await wait("the sheet", timeout: 5) { UICheck.exists("ability.object.search") }
            check("\(source) is typed into the sheet's search",
                  await UICheck.fill("Name", id: "ability.object.search", with: source, returnKey: false))
            await settle(0.6)
            check("its row is clicked", UICheck.press("ability.object.item." + source))
            await wait("its buttons", timeout: 5) { UICheck.exists("ability.button." + ability) }
            check("its button \(ability) is clicked", UICheck.press("ability.button." + ability))
            await wait("the sheet to close", timeout: 5) { window.attachedSheet == nil }
            let snipe = ability + "_TERTIARY"
            await wait("the ability", timeout: 10) {
                editor.commandSets[object(copy)?.commandSet ?? ""]?[3] == snipe
            }
            check("slot 3 of the copy's own command set is \(snipe)",
                  editor.commandSets[object(copy)?.commandSet ?? ""]?[3] == snipe && object(copy)?.commandSet != "")
            check("the copy got the sniper rifle as its TERTIARY weapon",
                  editor.layerWeapons.contains { $0.object == copy && $0.slot == "TERTIARY" && $0.weapon == "GLAJarmenKellVehiclePilotSniperRifle" })
            check("Burton's own command set is unchanged", editor.commandSets["AmericaInfantryColonelBurtonCommandSet"]?[3] == nil)
            check("no problems are listed for it", !editor.layerNotes.contains { $0.object == copy && $0.level == "error" })
            await detailsToEnd(above: 100000)  // the top: the preview
            await shot("copy")
            await detailsToEnd(above: 560)  // the command set, above the object's game data
            await shot("copyset")

            // The US barracks builds it.
            check("the row \(building) is clicked", await selectRow(building))
            await wait("its section", timeout: 10) { UICheck.exists("mapobj.override") }
            check("its game values are shown read-only, its command set too (before Edit for This Map)",
                  UICheck.exists("mapobj.slot.3") && !UICheck.exists("mapobj.add"))
            check("Edit for This Map is clicked", UICheck.press("mapobj.override"))
            await wait("the barracks' editor", timeout: 10) { object(building)?.layer == "override" && UICheck.exists("mapobj.slot.5") }
            await detailsToEnd(above: 560)
            check("slot 5 is clicked", await clickControl("mapobj.slot.5"))
            await wait("its actions", timeout: 5) { UICheck.exists("mapobj.slotAction.build") }
            check("Build Unit… is clicked", UICheck.press("mapobj.slotAction.build"))
            await wait("the sheet", timeout: 5) { UICheck.exists("build.object.search") }
            check("the copy is typed into the sheet's search", await UICheck.fill("Name", id: "build.object.search", with: copy, returnKey: false))
            await settle(0.6)
            check("its row is clicked", UICheck.press("build.object.item." + copy))
            await wait("the sheet to close", timeout: 5) { window.attachedSheet == nil }
            let build = "Command_Construct" + copy
            await wait("the build button", timeout: 10) { editor.commandSets["AmericaBarracksCommandSet"]?[5] == build }
            check("slot 5 of AmericaBarracksCommandSet builds the copy (\(build))",
                  editor.commandSets["AmericaBarracksCommandSet"]?[5] == build)
            check("slot 5 is the map's (purple), slot 3 the game's",
                  object(building)?.changedSlots == [5] && object(building)?.changed("command_set") == true)
            check("the copy's changed fields are purple: \(object(copy)?.mapChanged.sorted() ?? [])",
                  ["display_name", "scale", "tint", "build_cost", "command_set"].allSatisfy { object(copy)?.changed($0) == true })
            check("the barracks' Burton button stays", editor.commandSets["AmericaBarracksCommandSet"]?[3] == "Command_ConstructAmericaInfantryColonelBurton")
            check("the map's file problems: none", editor.layer.errors == 0)
            // Undo and redo, the map's one history: This map's buttons, the exact map.ini text back.
            let iniWithBuild = editor.layer.iniText
            let undoCount = editor.mapEdit.undoCount
            check("This map's Undo is clicked", UICheck.press("mapobj.undo"))
            await wait("the undo", timeout: 10) { editor.commandSets["AmericaBarracksCommandSet"]?[5] == nil }
            check("it undid the build button (\(editor.mapEditor.note))",
                  editor.commandSets["AmericaBarracksCommandSet"]?[5] == nil && editor.mapEdit.undoCount == undoCount - 1
                      && editor.mapEditor.note.hasPrefix("Undone: ") && !editor.layer.iniText.contains(build))
            check("This map's Undo is clicked again", UICheck.press("mapobj.undo"))
            await wait("the second undo", timeout: 10) { object(building)?.layer == "" }
            check("it undid Edit for This Map", object(building)?.layer == "" && editor.mapEdit.redoCount == 2)
            check("Edit > Redo is chosen", UICheck.menuBar("Edit", "Redo"))
            await wait("the redo", timeout: 10) { object(building)?.layer == "override" }
            check("This map's Redo is clicked", UICheck.press("mapobj.redo"))
            await wait("the second redo", timeout: 10) { editor.layer.iniText == iniWithBuild }
            check("redone: map.ini is the text it had, byte for byte", editor.layer.iniText == iniWithBuild
                      && editor.commandSets["AmericaBarracksCommandSet"]?[5] == build)
            await detailsToEnd(above: 560)
            await shot("barracks")
            check("the map.ini view is opened", UICheck.press("mapobj.mapIniGroup") || UICheck.exists("mapobj.mapIni"))
            await settle(0.5)
            await shot("mapini")

            // On the map: the copy selected again (what a right click places), the Maps mode, a right click.
            check("the copy's row is clicked again", await selectRow(copy))
            await wait("the placement template", timeout: 10) { editor.mapEditor.templateName == copy }
            check("the Maps segment is clicked", UICheck.clickSegment("Maps"))
            await settle(1.5)
            await wait("the map's models", timeout: 60) { editor.mapModelCount == 0 || editor.mapModelsLoaded >= editor.mapModelCount }
            if let view = PerfHarness.find(MapMTKView.self, in: content), let state = view.state {
                let center = CGPoint(x: view.bounds.midX, y: view.bounds.midY)
                let point = view.convert(NSPoint(x: center.x, y: view.bounds.height - center.y), to: nil)
                PerfHarness.post(mouse: .rightMouseDown, at: point, window: window)
                PerfHarness.post(mouse: .rightMouseUp, at: point, window: window)
                await wait("the placed copy", timeout: 10) { editor.mapScene.objects.contains { $0.templateName == copy } }
                let placed = editor.mapScene.objects.first { $0.templateName == copy }
                check("a right click placed the copy, drawn at scale \(placed?.scale ?? 0) with tint \(placed?.tint ?? .zero)",
                      placed?.scale == 2 && abs((placed?.tint.y ?? 1) - 0.3) < 0.001)
                if let placed {
                    // Framing for the screenshot only (not a check): close to the placed copy.
                    state.target = placed.position
                    state.distance = 160
                    view.needsDisplay = true
                }
                await settle(2)
                await shot("map")
                // Edit > Undo on the map view: the placement, then the copy's scale: one history, in order.
                let scaled = editor.layer.iniText
                check("Edit > Undo is chosen: the placement is undone", UICheck.menuBar("Edit", "Undo"))
                await wait("the undone placement", timeout: 10) { !editor.mapScene.objects.contains { $0.templateName == copy } }
                check("Edit > Redo is chosen: it is placed again, drawn at scale 2", UICheck.menuBar("Edit", "Redo"))
                await wait("the placement again", timeout: 10) { editor.mapScene.objects.contains { $0.templateName == copy && $0.scale == 2 } }
                check("map.ini unchanged by them", editor.layer.iniText == scaled)
            } else {
                check("the map view is shown", false)
            }

            // Save Map As: an END map with the map.ini and map.str inside.
            check("File > Save Map As… is chosen", UICheck.menuBar("File", "Save Map As…"))
            await wait("the sheet", timeout: 5) { window.attachedSheet?.isVisible == true }
            check("the name is typed", await UICheck.fill("Name of the map", with: request.save, returnKey: false))
            await settle()
            check("Save is clicked", UICheck.press("save.save"))
            let folder = EditorModel.userMapsFolder(forGame: request.zh).appendingPathComponent(request.save, isDirectory: true)
            await wait("save", timeout: 20) { editor.mapEdit.savedPath.hasSuffix(request.save + ".endmap") }
            // Read as the database the END map is (map_ini, map_strings).
            let saved = StoreReader(path: folder.appendingPathComponent(request.save + ".endmap").path)
            var ini = ""
            saved?.rows("SELECT text FROM map_ini WHERE name = 'map.ini'") { row in ini = StoreReader.text(row, 0) }
            var strings: [String] = []
            saved?.rows("SELECT text FROM map_strings") { row in strings.append(StoreReader.text(row, 0)) }
            check("saved: \(editor.mapEditor.note)", !editor.mapEdit.savedPath.isEmpty && !editor.layer.edited)
            for line in ["ObjectReskin \(copy) \(original)", "Object \(copy)", "  Scale = 2.0", "  ColorTint = R:1.0 G:0.3 B:0.3",
                         "  BuildCost = 3000", "Weapon = TERTIARY GLAJarmenKellVehiclePilotSniperRifle",
                         "CommandButton \(snipe)", "CommandButton \(build)", "CommandSet AmericaBarracksCommandSet", "5 = \(build)"] {
                check("map.ini has \"\(line)\"", ini.contains(line))
            }
            // Lines, not "\n" searches: a String's "\r\n" is one Character.
            let lines = ini.components(separatedBy: .newlines)
            let reskinLine = lines.firstIndex { $0.hasPrefix("ObjectReskin ") } ?? lines.count
            let objectLine = lines.firstIndex { $0.hasPrefix("Object ") } ?? -1
            check("map.ini: the reskin (line \(reskinLine + 1)) comes before the Object blocks (line \(objectLine + 1))",
                  reskinLine < objectLine)
            check("map.str has \"Red Burton\"", strings.contains("Red Burton"))

            // Play: the game starts on the test copy, an END map file with the map.ini inside.
            if !request.app.isEmpty && request.app != "-" {
                check("the copy placed on the map is saved with it", editor.mapScene.objects.contains { $0.templateName == copy })
                editor.send(editorCommand("play.app", request.app))
                await settle()
                check("Map > Play Map is chosen", UICheck.menuBar("Map", "Play Map"))
                await wait("the game", timeout: 20) { editor.play.state == "running" || editor.play.state == "error" }
                let testCopy = EditorModel.userMapsFolder(forGame: request.zh)
                    .appendingPathComponent("__EditorTest/__EditorTest.endmap")
                check("the game runs (\(editor.play.message))", editor.play.state == "running")
                // Read as the database it is: a map.ini larger than a page (Tournament Desert's own and the
                // copy's blocks, 4.4 KB) is split over overflow pages, so its bytes are not in the file in one piece.
                let testBytes = (try? Data(contentsOf: testCopy)) ?? Data()
                var testIni: String?
                StoreReader(path: testCopy.path)?.rows("SELECT text FROM map_ini WHERE name = 'map.ini'") { row in
                    testIni = StoreReader.text(row, 0)
                }
                check("the test copy is an END map file with the map.ini",
                      testBytes.starts(with: Data("SQLite format 3".utf8)) && !ini.isEmpty && testIni == ini)
                await settle(8)
                check("Map > Stop Game is chosen", UICheck.menuBar("Map", "Stop Game"))
                await wait("the game to end", timeout: 20) { editor.play.state != "running" }
            }
            log(failures == 0 ? "all checks passed" : "\(failures) checks failed")
            exit(failures)
        }
    }
}
