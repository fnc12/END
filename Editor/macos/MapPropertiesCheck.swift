// `END Editor --ui-check-map-properties <zh> <base> <map path> <saved .endmap> <out.txt>` walks Map >
// Map Properties… with real input, like --ui-check (UICheck.swift, whose helpers it uses): the sheet
// from the Map menu; the "?" of its engine terms (WorldInfo, mapName, the map list's name, map.str),
// their text the core's; a label typed as the map's mapName (the list shows MISSING), the sheet's "Add
// <label> to the map's strings…" and its text typed (the list shows the text); a second string added,
// clicked, changed and deleted with its Delete button; the sheet closed and Edit > Undo and Redo of
// the delete; the map
// saved as an END map and opened again with its name and strings; the name removed (the list shows
// the file name); two slots in its Slots section with a starting money typed in each, the general's powers
// off, the radar on. What the sheet shows is compared with the store after each step; "SHOT <name>"
// writes <name>.png of the window and the sheet next to the out file. The exit code is the number of
// failed checks. The map is opened and saved through the model (the map list and the save panels
// have their own checks in --ui-check).
import AppKit
import ApplicationServices

enum MapPropertiesCheck {
    struct Request { let zh: String, base: String, map: String, saved: String, out: String }
    static var request: Request?

    @MainActor static func parseArguments() {
        let arguments = CommandLine.arguments
        guard let at = arguments.firstIndex(of: "--ui-check-map-properties") else { return }
        let values = Array(arguments[(at + 1)...])
        guard values.count == 5 else {
            FileHandle.standardError.write("usage: --ui-check-map-properties <zh> <base> <map path> <saved .endmap> <out.txt>\n"
                .data(using: .utf8)!)
            exit(2)
        }
        request = Request(zh: values[0], base: values[1], map: values[2], saved: values[3], out: values[4])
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
            let shots = URL(fileURLWithPath: request.out).deletingLastPathComponent()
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
            @MainActor func wait(_ what: String, timeout: Double = 20, until done: () -> Bool) async {
                let start = Date()
                while !done() {
                    if Date().timeIntervalSince(start) > timeout { check("timeout: \(what)", false); return }
                    try? await Task.sleep(nanoseconds: 20_000_000)
                }
            }
            @MainActor func settle(_ seconds: Double = 0.5) async { try? await Task.sleep(nanoseconds: UInt64(seconds * 1e9)) }
            @MainActor func shot(_ name: String) async {
                log("SHOT \(name)")
                await settle(0.8)
                for window in NSApp.windows where window.isVisible {
                    guard let view = window.contentView, let rep = view.bitmapImageRepForCachingDisplay(in: view.bounds)
                    else { continue }
                    view.cacheDisplay(in: view.bounds, to: rep)
                    try? rep.representation(using: .png, properties: [:])?
                        .write(to: shots.appendingPathComponent(name + (window.sheetParent != nil ? "-sheet" : "") + ".png"))
                }
            }
            @MainActor func shown(_ id: String) -> String {
                guard let element = UICheck.axFind(id) else { return "" }
                return UICheck.axText(element).first { !$0.isEmpty } ?? ""
            }
            @MainActor func press(_ id: String, _ what: String) async {
                await settle(0.3)
                check(what, UICheck.press(id))
                await settle()
            }
            @MainActor func strings() -> [String] { editor.mapProperties.strings.map { "\($0.label)=\($0.text)" } }
            var name: MapNameInfo { editor.mapProperties.name }

            await wait("game", timeout: 180) { editor.status.state == "ready" }
            await wait("the window", timeout: 20) { NSApp.windows.contains { $0.isVisible && $0.contentView != nil } }
            guard let window = NSApp.windows.first(where: { $0.isVisible && $0.contentView != nil }) else {
                log("no window"); exit(1)
            }
            NSApp.activate(ignoringOtherApps: true)
            window.makeKeyAndOrderFront(nil)
            if let screen = window.screen ?? NSScreen.main { window.setFrame(screen.visibleFrame, display: true) }
            log("SQLite: the store is read with the pinned \(String(cString: end_editor_sqlite_version()))")
            editor.openMap(request.map)
            await wait("the map", timeout: 120) { editor.mapState == "ready" && editor.mapProperties.revision >= 0 }
            check("the map is open, its properties in the store", editor.mapState == "ready" && !editor.mapProperties.worldInfo.isEmpty)
            let original = name
            log("      as read: mapName \(original.mapName), the list shows \(original.listName) (\(original.listNameSource))")
            await settle()

            // 1. The sheet from the Map menu, with what the store says and the "?" of its terms.
            check("Map > Map Properties… is chosen", UICheck.menuBar("Map", "Map Properties…"))
            await wait("the sheet", timeout: 8) { UICheck.exists("properties.mapName") }
            check("the sheet shows the map's name in the list: \(shown("properties.listName"))",
                  shown("properties.listName") == original.listName)
            for term in ["map_name", "list_name", "world_info", "map_str"] {
                check("the \"?\" of \(term) is there", UICheck.exists("properties.help.\(term)"))
            }
            await press("properties.help.map_name", "the \"?\" of mapName is clicked")
            await wait("its popover", timeout: 5) { UICheck.exists("properties.help.map_name.text") }
            check("it says mapName is a label the map list looks up", shown("properties.help.map_name.text").contains("MapCache::addMap")
                  && shown("properties.help.map_name.text").contains("label"))
            await shot("properties-1-help-map-name")
            await press("properties.help.map_name", "the \"?\" is clicked again: closed")

            // 2. A label of its own: the list shows MISSING until the label has a string.
            let undoStart = editor.mapEdit.undoCount
            check("MAP:UICheckName is typed as the map name", await UICheck.fill("MAP:MyMapName", id: "properties.mapName", with: "MAP:UICheckName"))
            await wait("the name", timeout: 5) { name.mapName == "MAP:UICheckName" }
            check("WorldInfo's mapName is MAP:UICheckName, purple, one undo step",
                  name.mapName == "MAP:UICheckName" && name.purple && editor.mapEdit.undoCount == undoStart + 1
                  && editor.mapProperties.worldInfo.contains { $0.key == "mapName" && $0.value == "MAP:UICheckName" })
            await wait("the sheet's list name", timeout: 5) { shown("properties.listName").hasPrefix("MISSING: 'MAP:UICheckName'") }
            check("the list shows \(shown("properties.listName")): no string has the label",
                  name.listNameSource == "missing" && shown("properties.listName") == name.listName)
            await press("properties.addNameString", "Add MAP:UICheckName to the map's strings… is pressed")
            await wait("the label", timeout: 5) { UICheck.field(id: "properties.stringLabel")?.0.stringValue == "MAP:UICheckName" }
            check("its label is in the label field", UICheck.field(id: "properties.stringLabel")?.0.stringValue == "MAP:UICheckName")
            check("its text is typed", await UICheck.fill("Text", id: "properties.stringText", with: "UI check map", returnKey: false))
            await press("properties.stringSet", "Add is pressed")
            await wait("the string", timeout: 5) { strings().contains("MAP:UICheckName=UI check map") }
            check("map.str has MAP:UICheckName = UI check map, used by the map name",
                  editor.mapProperties.strings.first { $0.label == "MAP:UICheckName" }.map { $0.text == "UI check map" && $0.usedBy == "map name" } == true)
            await wait("the sheet's list name", timeout: 5) { shown("properties.listName").hasPrefix("UI check map") }
            check("the list shows \(shown("properties.listName")), from this map's strings",
                  name.listNameSource == "map.str" && name.listName.hasPrefix("UI check map") && shown("properties.listName") == name.listName)
            await shot("properties-2-name")

            // 3. Another string: added, clicked, changed, deleted; the delete undone and redone.
            check("MAP:UICheckOther is typed as a label", await UICheck.fill("Label (MAP:...)", id: "properties.stringLabel",
                                                                             with: "MAP:UICheckOther", returnKey: false))
            check("its text is typed", await UICheck.fill("Text", id: "properties.stringText", with: "Other", returnKey: false))
            await press("properties.stringSet", "Add is pressed")
            await wait("the second string", timeout: 5) { strings().contains("MAP:UICheckOther=Other") }
            check("map.str has two entries: \(strings())", strings() == ["MAP:UICheckName=UI check map", "MAP:UICheckOther=Other"])
            await press("properties.string.MAP:UICheckOther", "its row is clicked")
            check("the row's label and text are in the fields",
                  UICheck.field(id: "properties.stringLabel")?.0.stringValue == "MAP:UICheckOther"
                  && UICheck.field(id: "properties.stringText")?.0.stringValue == "Other")
            check("the button says Change", shown("properties.stringSet") == "Change")
            check("Other text is typed", await UICheck.fill("Text", id: "properties.stringText", with: "Other text", returnKey: false))
            await press("properties.stringSet", "Change is pressed")
            await wait("the changed string", timeout: 5) { strings().contains("MAP:UICheckOther=Other text") }
            check("MAP:UICheckOther = Other text", strings().contains("MAP:UICheckOther=Other text"))
            let beforeDelete = editor.mapEdit.undoCount
            await press("properties.string.delete.MAP:UICheckOther", "its Delete is pressed")
            await wait("deleted", timeout: 5) { strings().count == 1 }
            check("map.str has one entry again", strings() == ["MAP:UICheckName=UI check map"])
            // A text field being edited keeps ⌘Z for its own text (MapCommands): the sheet is closed
            // first, as a user leaves the field to undo a map edit.
            await press("properties.done", "Done is pressed")
            await wait("the sheet closed", timeout: 5) { !UICheck.exists("properties.mapName") }
            window.makeKeyAndOrderFront(nil)
            window.makeFirstResponder(nil)
            check("Edit > Undo is chosen", UICheck.menuBar("Edit", "Undo"))
            await wait("undone", timeout: 5) { strings().count == 2 }
            check("the delete is undone (one step)", strings().contains("MAP:UICheckOther=Other text")
                  && editor.mapEdit.undoCount == beforeDelete)
            check("Edit > Redo is chosen", UICheck.menuBar("Edit", "Redo"))
            await wait("redone", timeout: 5) { strings().count == 1 }
            check("redone", strings() == ["MAP:UICheckName=UI check map"])

            // 4. Saved as an END map and opened again: the name and the strings are in it.
            try? FileManager.default.removeItem(atPath: request.saved)
            editor.saveMap(to: URL(fileURLWithPath: request.saved))
            await wait("saved", timeout: 30) { editor.mapEdit.savedPath == request.saved && !editor.mapEdit.edited }
            editor.openMap(request.saved)
            await wait("the saved map", timeout: 120) { editor.mapState == "ready" && editor.mapScene.key.hasPrefix(request.saved)
                && editor.mapProperties.name.mapName == "MAP:UICheckName" }
            check("opened again: mapName MAP:UICheckName, the list shows \(name.listName)",
                  name.mapName == "MAP:UICheckName" && name.listName.hasPrefix("UI check map") && strings() == ["MAP:UICheckName=UI check map"])

            // 5. The name removed: the list shows the file name.
            check("Map > Map Properties… is chosen", UICheck.menuBar("Map", "Map Properties…"))
            await wait("the sheet", timeout: 8) { UICheck.exists("properties.removeName") }
            await press("properties.removeName", "Remove is pressed")
            await wait("no name", timeout: 5) { name.mapName.isEmpty }
            let fileName = URL(fileURLWithPath: request.saved).lastPathComponent
            check("no mapName: the list shows the file name \(name.listName)", name.listNameSource == "file"
                  && name.listName.hasPrefix(fileName) && !name.purple)
            await wait("the sheet's list name", timeout: 5) { shown("properties.listName") == name.listName }
            check("the sheet shows it", shown("properties.listName") == name.listName)
            await shot("properties-3-file-name")

            // 6. The Slots section: two slots, a starting money typed in each, the general's powers off.
            var slots: [MapSlotRule] { editor.mapProperties.slotRules.slots }
            editor.send("map.slots.add")
            editor.send("map.slots.add")
            await wait("two slots", timeout: 5) { slots.count == 2 && UICheck.exists("properties.slot.1.startingMoney") }
            check("slot 0's money is typed: 0", await UICheck.fill("Lobby's", id: "properties.slot.0.startingMoney", with: "0"))
            await wait("slot 0's money", timeout: 5) { slots.first?.startingMoney == "0" }
            check("slot 1's money is typed: 7000",
                  await UICheck.fill("Lobby's", id: "properties.slot.1.startingMoney", with: "7000"))
            await wait("slot 1's money", timeout: 5) { slots.last?.startingMoney == "7000" }
            check("map_slot_rules has the money 0 and 7000: \(slots.map(\.startingMoney))",
                  slots.map(\.startingMoney) == ["0", "7000"])
            check("the \"?\" of the general's powers is there", UICheck.exists("properties.help.general_powers"))
            editor.send(editorCommand("map.rules.set", "general_powers", "off"))
            await wait("the general's powers off", timeout: 5) { editor.mapProperties.slotRules.generalPowers == "off" }
            check("map_rules has general_powers off, the General's powers picker is there",
                  editor.mapProperties.slotRules.generalPowers == "off" && UICheck.exists("properties.generalPowers"))
            check("the \"?\" of the radar is there", UICheck.exists("properties.help.radar"))
            editor.send(editorCommand("map.rules.set", "radar", "on"))
            await wait("the radar on", timeout: 5) { editor.mapProperties.slotRules.radar == "on" }
            check("map_rules has radar on, the Radar picker is there",
                  editor.mapProperties.slotRules.radar == "on" && UICheck.exists("properties.radar"))
            await shot("properties-4-slots")
            await press("properties.done", "Done is pressed")

            log("failed: \(failures)")
            exit(failures)
        }
    }
}
