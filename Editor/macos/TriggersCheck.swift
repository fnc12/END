// `END Editor --ui-check-triggers <zh> <base> <map path> <saved .endmap> <out.txt>` walks the
// Triggers pane with real input, like --ui-check (UICheck.swift, whose helpers it uses): the
// Triggers segment clicked; a category and a trigger made with their buttons and typed names; a
// variable added and a predefined variable given a start value in the Variables dialog (purple on),
// then set back to the game's value (purple off); an event and an action picked from the function
// list; an argument replaced by a function, then that function's own argument (nested) typed; an if
// added and a line dragged by its handle into the if's Then; the text view edited and applied, and a
// broken text applied (the error at its line and column); undo and redo through the Edit menu; the
// map saved as an END map and opened again, its triggers the same; a test play's play.log with END
// trigger runtime errors read (play.read_log, what Play does with the game's output): the failed
// trigger marked in the tree, the failing line red with the error, the error's entry clicked to
// select it, the text view listing it at its line and column, then a log without errors clearing
// them; the "?" help of the engine terms: the object events and the KindOf condition picked from the
// function list (their "?" in the list), the "?" of the line and of the KindOf argument opened, its
// text the core's (a screenshot of each with the popover). What the window shows is compared
// with the store after each step. Each "SHOT <name>" also writes <name>.png of the window next to the
// out file. The exit code is the number of failed checks. The map is opened and saved through the
// model (the map list and the save panels have their own checks in --ui-check).
import AppKit
import ApplicationServices

enum TriggersCheck {
    struct Request {
        let zh: String
        let base: String
        let map: String
        let saved: String
        let out: String
    }
    static var request: Request?
    /// The check runs once, for the first model (SwiftUI can make the app's model more than once).
    static var started = false

    @MainActor static func parseArguments() {
        let arguments = CommandLine.arguments
        guard let at = arguments.firstIndex(of: "--ui-check-triggers") else { return }
        let values = Array(arguments[(at + 1)...])
        guard values.count == 5 else {
            FileHandle.standardError.write("usage: --ui-check-triggers <zh> <base> <map path> <saved .endmap> <out.txt>\n"
                .data(using: .utf8)!)
            exit(2)
        }
        request = Request(zh: values[0], base: values[1], map: values[2], saved: values[3], out: values[4])
        UserDefaults.standard.set(EditorMode.maps.rawValue, forKey: "editorMode")
        UserDefaults.standard.set(MapPane.map.rawValue, forKey: "mapPane")
        UserDefaults.standard.set("", forKey: "selectedTrigger")
        UserDefaults.standard.set(values[1], forKey: "baseGameDir")
        UserDefaults.standard.set(values[0], forKey: "lastGameDir")
    }

    @MainActor static func run(_ editor: EditorModel) {
        guard let request, !started else { return }
        started = true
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
            @MainActor func wait(_ what: String, timeout: Double = 20, until done: () -> Bool) async -> Bool {
                let start = Date()
                while !done() {
                    if Date().timeIntervalSince(start) > timeout { check("timeout: \(what)", false); return false }
                    try? await Task.sleep(nanoseconds: 20_000_000)
                }
                return true
            }
            @MainActor func settle(_ seconds: Double = 0.5) async { try? await Task.sleep(nanoseconds: UInt64(seconds * 1e9)) }
            // The window with the open popover drawn over it where it is (a popover is a window of its
            // own; no screen recording needed), as <name>.png.
            @MainActor func shotWithPopover(_ name: String) async {
                log("SHOT \(name)")
                await settle(0.8)
                let visible = NSApp.windows.filter { $0.isVisible && $0.contentView != nil }
                @MainActor func isPopover(_ window: NSWindow) -> Bool { String(describing: type(of: window)).contains("Popover") }
                guard let base = visible.first(where: { $0.sheetParent == nil && !isPopover($0) && $0.frame.width > 400 }),
                      let baseView = base.contentView else { return }
                let scale = base.backingScaleFactor
                guard let canvas = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: Int(baseView.bounds.width * scale),
                                                    pixelsHigh: Int(baseView.bounds.height * scale), bitsPerSample: 8,
                                                    samplesPerPixel: 4, hasAlpha: true, isPlanar: false,
                                                    colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0),
                      let context = NSGraphicsContext(bitmapImageRep: canvas) else { return }
                let windows = [base] + visible.filter { $0 !== base && ($0.sheetParent === base || isPopover($0)) }
                NSGraphicsContext.saveGraphicsState()
                NSGraphicsContext.current = context
                for window in windows {
                    guard let view = window.contentView, let rep = view.bitmapImageRepForCachingDisplay(in: view.bounds)
                    else { continue }
                    view.cacheDisplay(in: view.bounds, to: rep)
                    // In the base view's pixels, its origin at the bottom left like the window's frame.
                    let rect = NSRect(x: (window.frame.minX - base.frame.minX) * scale,
                                      y: (window.frame.minY - base.frame.minY) * scale,
                                      width: view.bounds.width * scale, height: view.bounds.height * scale)
                    rep.draw(in: rect)
                }
                NSGraphicsContext.restoreGraphicsState()
                try? canvas.representation(using: .png, properties: [:])?.write(to: shots.appendingPathComponent(name + ".png"))
            }
            @MainActor func shot(_ name: String) async {
                log("SHOT \(name)")
                await settle(0.8)
                for window in NSApp.windows where window.isVisible {
                    guard let view = window.contentView, let rep = view.bitmapImageRepForCachingDisplay(in: view.bounds)
                    else { continue }
                    view.cacheDisplay(in: view.bounds, to: rep)
                    let suffix = window.attachedSheet == nil && window.sheetParent == nil ? "" : "-sheet"
                    if window.sheetParent != nil || window === NSApp.mainWindow || suffix.isEmpty {
                        try? rep.representation(using: .png, properties: [:])?
                            .write(to: shots.appendingPathComponent(name + (window.sheetParent != nil ? "-sheet" : "") + ".png"))
                    }
                }
            }
            @MainActor func trigger(_ name: String) -> TriggerItem? { editor.mapTriggers.triggers.first { $0.name == name } }
            @MainActor func line(_ name: String, _ path: String) -> TriggerLineItem? {
                guard let trigger = trigger(name) else { return nil }
                return editor.mapTriggers.lines.first { $0.triggerId == trigger.id && $0.path == path && !$0.isHeader }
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
            @MainActor func sheetUp(_ id: String) async -> Bool {
                await wait("the sheet with \(id)", timeout: 8) { UICheck.exists(id) }
            }

            if !(await wait("game", timeout: 180) { editor.status.state == "ready" }) { exit(failures) }
            _ = await wait("the window", timeout: 20) { NSApp.windows.contains { $0.isVisible && $0.contentView != nil } }
            guard let window = NSApp.windows.first(where: { $0.isVisible && $0.contentView != nil }) else {
                log("no window"); exit(1)
            }
            NSApp.activate(ignoringOtherApps: true)
            window.makeKeyAndOrderFront(nil)
            if let screen = window.screen ?? NSScreen.main { window.setFrame(screen.visibleFrame, display: true) }
            log("SQLite: the store is read with the pinned \(String(cString: end_editor_sqlite_version()))")
            editor.openMap(request.map)
            _ = await wait("the map", timeout: 120) { editor.mapState == "ready" }
            check("the map is open", editor.mapState == "ready")
            await settle()

            // 1. The Triggers segment.
            check("the Triggers segment is clicked", UICheck.clickSegment("Triggers"))
            _ = await wait("the Triggers pane", timeout: 15) { UICheck.exists("triggers.newTrigger") }
            check("the segments are Map, Triggers, Legacy scripts", UICheck.clickSegment("Legacy scripts")
                  && UICheck.clickSegment("Triggers"))
            await settle()
            check("the pane says the map has none yet", shown("triggers.counts") == "triggers: 0, variables: 0, errors: 0")
            let undoStart = editor.mapEdit.undoCount

            // 2. A category and a trigger.
            await press("triggers.newCategory", "New Category… is pressed")
            if await sheetUp("triggers.newCategoryName") {
                check("the category name is typed", await UICheck.fill("Category name", id: "triggers.newCategoryName", with: "Oil"))
            }
            _ = await wait("the category", timeout: 5) { editor.mapTriggers.categories.contains { $0.name == "Oil" } }
            check("the category Oil is in the store, not purple (the game has no triggers to differ from)",
                  editor.mapTriggers.categories.first?.purple == false)
            await press("triggers.newTrigger", "New Trigger… is pressed")
            if await sheetUp("triggers.newTriggerName") {
                check("the trigger name is typed",
                      await UICheck.fill("Trigger name", id: "triggers.newTriggerName", with: "Oil income"))
            }
            _ = await wait("the trigger", timeout: 5) { trigger("Oil income") != nil }
            check("the trigger is in the category Oil, not purple",
                  trigger("Oil income")?.category == "Oil" && trigger("Oil income")?.purple == false)
            _ = await wait("its details", timeout: 5) { UICheck.exists("trigger.name") }
            check("its details are shown", UICheck.exists("trigger.name"))
            await shot("triggers-1-new-trigger")

            // 3. Variables: one of the map's, and a predefined start value (purple on, then off).
            await press("triggers.variables", "Variables… is pressed")
            if await sheetUp("variables.name") {
                check("the variable name is typed", await UICheck.fill("New variable", id: "variables.name", with: "Tension", returnKey: false))
                await press("variables.add", "Add is pressed")
                _ = await wait("the variable", timeout: 5) { editor.mapTriggers.variables.contains { $0.name == "Tension" } }
                check("the variable Tension is integer 0, not purple",
                      editor.mapTriggers.variables.first { $0.name == "Tension" }.map { $0.type == "integer" && $0.initialValue == "0" && !$0.purple } == true)
                if let derrick = editor.mapTriggers.predefined.first(where: { $0.label == "TechOilDerrick" })
                    ?? editor.mapTriggers.predefined.first(where: { !$0.defaultValue.isEmpty }) {
                    check("a start value is typed for \(derrick.label)",
                          await UICheck.fill(derrick.defaultValue, id: "predefined.value.\(derrick.label)", with: "777"))
                    _ = await wait("purple", timeout: 5) { editor.mapTriggers.predefined.first { $0.reference == derrick.reference }?.purple == true }
                    check("\(derrick.label) starts at 777 on this map: purple",
                          editor.mapTriggers.predefined.first { $0.reference == derrick.reference }.map { $0.purple && $0.initialValue == "777" } == true)
                    await shot("triggers-2-variables-purple")
                    check("the game's value is typed back",
                          await UICheck.fill(derrick.defaultValue, id: "predefined.value.\(derrick.label)", with: derrick.defaultValue))
                    _ = await wait("not purple", timeout: 5) { editor.mapTriggers.predefined.first { $0.reference == derrick.reference }?.purple == false }
                    check("back to the game's value: not purple, nothing stored",
                          editor.mapTriggers.predefined.first { $0.reference == derrick.reference }.map { !$0.purple && $0.initialValue.isEmpty } == true)
                } else {
                    check("the game data has an object type with an oil income", false)
                }
                await press("variables.done", "Done is pressed")
            }

            // 4. An event and an action from the function list.
            await press("trigger.add.events/0", "the + of Events is pressed")
            if await sheetUp("newLine.function.time.every") {
                await press("newLine.function.time.every", "Periodic event is picked")
                await press("newLine.add", "Add is pressed")
            }
            _ = await wait("the event", timeout: 5) { line("Oil income", "events/0") != nil }
            check("the event reads \"Every 5 seconds of game time\"", line("Oil income", "events/0")?.phrase == "Every 5 seconds of game time")
            await press("trigger.add.actions/0", "the + of Actions is pressed")
            if await sheetUp("newLine.set") {
                await press("newLine.set", "Set Variable is pressed")
                await press("newLine.add", "Add is pressed")
            }
            _ = await wait("the action", timeout: 5) { line("Oil income", "actions/0") != nil }
            check("the action is set Tension = 0", line("Oil income", "actions/0")?.text == "set Tension = 0")

            // 5. A nested argument: the value becomes min(0, 0), then its second argument 1000.
            await press("trigger.arg.actions/0/value", "the value 0 is clicked")
            if await sheetUp("argument.kind") {
                check("Function is chosen", UICheck.pressSegment("Function", in: "argument.kind"))
                await settle()
                await press("argument.function.min", "Minimum is picked")
                await press("argument.ok", "OK is pressed")
            }
            _ = await wait("min", timeout: 5) { line("Oil income", "actions/0")?.text == "set Tension = min(0, 0)" }
            check("the action is set Tension = min(0, 0)", line("Oil income", "actions/0")?.text == "set Tension = min(0, 0)")
            await press("trigger.arg.actions/0/value/argument/1", "min's second argument is clicked")
            if await sheetUp("argument.kind") {
                check("Value is chosen", UICheck.pressSegment("Value", in: "argument.kind"))
                await settle()
                check("1000 is typed", await UICheck.fill("Value", id: "argument.value", with: "1000", returnKey: false))
                await settle()
                await press("argument.ok", "OK is pressed")
            }
            _ = await wait("1000", timeout: 5) { line("Oil income", "actions/0")?.text == "set Tension = min(0, 1000)" }
            check("the action is set Tension = min(0, 1000)", line("Oil income", "actions/0")?.text == "set Tension = min(0, 1000)")
            check("the phrase shows it", line("Oil income", "actions/0")?.phrase == "Set Tension to Min(0, 1000)")
            await shot("triggers-3-nested-argument")

            // 6. An if, and the set line dragged by its handle onto the if's Then.
            await press("trigger.add.actions/1", "the + of Actions is pressed")
            if await sheetUp("newLine.if") {
                await press("newLine.if", "If / Then / Else is pressed")
                await press("newLine.add", "Add is pressed")
            }
            _ = await wait("the if", timeout: 5) { line("Oil income", "actions/1")?.kind == "if" }
            check("the if is the second action", line("Oil income", "actions/1")?.text == "if true")
            await settle()
            if let (handle, handleWindow) = UICheck.find(id: "trigger.handle.actions/0"),
               let (then, _) = UICheck.find(id: "trigger.header.actions/1/then/0.then"),
               let start = UICheck.middle(of: handle, in: handleWindow), let end = UICheck.middle(of: then, in: handleWindow) {
                PerfHarness.post(mouse: .leftMouseDown, at: start, window: handleWindow)
                for step in 1...20 {
                    let t = CGFloat(step) / 20
                    PerfHarness.post(mouse: .leftMouseDragged,
                                     at: NSPoint(x: start.x + (end.x - start.x) * t, y: start.y + (end.y - start.y) * t),
                                     window: handleWindow)
                    try? await Task.sleep(nanoseconds: 20_000_000)
                }
                PerfHarness.post(mouse: .leftMouseUp, at: end, window: handleWindow)
                check("the line is dragged", true)
            } else {
                check("the handle and the Then row are found", false)
            }
            _ = await wait("the moved line", timeout: 5) { line("Oil income", "actions/0/then/0") != nil }
            check("the set line is in the if's Then", line("Oil income", "actions/0/then/0")?.text == "set Tension = min(0, 1000)")
            await shot("triggers-4-dragged")

            // 7. The text view: an edit applied, then a broken text (its error at line and column).
            check("Text is chosen", UICheck.clickSegment("Text"))
            _ = await wait("the text view", timeout: 5) { UICheck.exists("trigger.text") }
            let before = trigger("Oil income")?.text ?? ""
            let edited = before.replacingOccurrences(of: "time.every(5)", with: "time.every(10)")
            @MainActor func typeIntoText(_ text: String) async -> Bool {
                guard let textView = UICheck.views().compactMap({ $0.0 as? NSTextView })
                    .first(where: { $0.accessibilityIdentifier() == "trigger.text" }) else {
                    UICheck.diagnostic = "  no text view"
                    return false
                }
                let rect = UICheck.windowFrame(of: textView)
                UICheck.click(at: NSPoint(x: rect.midX, y: rect.maxY - 10), window: window)
                await settle(0.3)
                window.makeFirstResponder(textView)
                UICheck.post(key: "a", code: 0, modifiers: .command, window: window)
                await settle(0.2)
                // Typed as the keyboard would, a line at a time (Return between them).
                for (index, line) in text.components(separatedBy: "\n").enumerated() {
                    if index > 0 { textView.insertNewline(nil) }
                    textView.insertText(line, replacementRange: textView.selectedRange())
                }
                await settle(0.3)
                return textView.string == text
            }
            check("the edited text is typed", await typeIntoText(edited))
            await press("trigger.apply", "Apply is pressed")
            _ = await wait("applied", timeout: 5) { trigger("Oil income")?.text == edited }
            check("the trigger's text is applied (every 10 seconds)", trigger("Oil income")?.text == edited
                  && line("Oil income", "events/0")?.phrase == "Every 10 seconds of game time")
            let broken = edited.replacingOccurrences(of: "time.every(10)", with: "time.every(10")
            check("a broken text is typed", await typeIntoText(broken))
            await press("trigger.apply", "Apply is pressed")
            _ = await wait("refused", timeout: 5) { !editor.mapTriggers.apply.ok }
            check("the broken text is refused at line 3", !editor.mapTriggers.apply.ok && editor.mapTriggers.apply.line == 3
                  && trigger("Oil income")?.text == edited)
            check("the text view lists the error", shown("trigger.textErrors") == "errors: 1" && UICheck.exists("trigger.textError"))
            await shot("triggers-5-text-error")
            check("Lines is chosen", UICheck.clickSegment("Lines"))
            await settle()

            // 8. Undo and redo through the Edit menu: one step each.
            let steps = editor.mapEdit.undoCount - undoStart
            check("every edit was one undo step (12 steps: \(steps))", steps == 12)
            check("Edit > Undo", UICheck.menuBar("Edit", "Undo"))
            _ = await wait("undone", timeout: 5) { trigger("Oil income")?.text == before }
            check("Undo brings the text back (every 5 seconds)", trigger("Oil income")?.text == before)
            check("Edit > Redo", UICheck.menuBar("Edit", "Redo"))
            _ = await wait("redone", timeout: 5) { trigger("Oil income")?.text == edited }
            check("Redo applies it again", trigger("Oil income")?.text == edited)

            // 9. Saved as an END map, opened again: the same triggers.
            let saved = editor.mapTriggers
            try? FileManager.default.removeItem(atPath: request.saved)
            editor.saveMap(to: URL(fileURLWithPath: request.saved))
            _ = await wait("saved", timeout: 20) { FileManager.default.fileExists(atPath: request.saved) && !editor.mapEdit.edited }
            check("the END map is saved", FileManager.default.fileExists(atPath: request.saved))
            editor.openMap(request.saved)
            _ = await wait("reopened", timeout: 120) { editor.mapState == "ready" && editor.mapScene.name.lowercased().hasSuffix(URL(fileURLWithPath: request.saved).deletingPathExtension().lastPathComponent.lowercased()) }
            _ = await wait("its triggers", timeout: 10) { !editor.mapTriggers.triggers.isEmpty }
            check("opened again: the same triggers, lines and variables",
                  editor.mapTriggers.triggers.map(\.text) == saved.triggers.map(\.text)
                  && editor.mapTriggers.variables == saved.variables && editor.mapTriggers.categories == saved.categories)
            check("the pane shows them", UICheck.exists("triggers.tree.Oil income") || UICheck.exists("triggers.counts"))
            await shot("triggers-6-reopened")

            // 10. The last test play's runtime errors, from a play.log as the game writes it (other
            // output, a cut line, a start value's error): the trigger marked failed, its line red.
            let failedMessage = "Trigger \"Oil income\" failed: integer overflow in actions/0/then/0 (min(0, 1000): 0 * 0)"
            let playLog = shots.appendingPathComponent("triggers-play.log")
            let logLines = [
                "TEST_MAP start map='__editortest.endmap'",
                #"TRIGGER_ERROR frame=150 trigger="Oil income" path=actions/0/then/0 line=7 column=21 length=12 kind=overflow message="Trigger \"Oil income\" failed: integer overflow in actions/0/then/0 (min(0, 1000): 0 * 0)""#,
                #"TRIGGER_ERROR frame=151 trigger="Oil inc"#,
                #"TRIGGER_ERROR frame=0 trigger="" path=variables/0 line=1 column=26 length=1 kind=division_by_zero message="The start values failed: division by zero in variables/0 (0 / 0)""#,
            ]
            try? (logLines.joined(separator: "\n") + "\n").write(to: playLog, atomically: true, encoding: .utf8)
            editor.send(editorCommand("play.read_log", playLog.path))
            _ = await wait("the test play's errors", timeout: 10) { editor.mapTriggers.runErrors.count == 2 }
            check("the store has the log's two errors (the cut line skipped)", editor.mapTriggers.runErrors.count == 2
                  && editor.mapTriggers.runErrors.first?.linePath == "actions/0/then/0"
                  && editor.mapTriggers.runErrors.last?.subject == "Tension")
            check("Oil income is failed in the store", trigger("Oil income")?.failed == true
                  && line("Oil income", "actions/0/then/0")?.runError == failedMessage)
            _ = await wait("the failed mark", timeout: 5) { UICheck.exists("triggers.categoryFailed.Oil") }
            check("the tree marks the category Oil (closed) as holding a failed trigger", UICheck.exists("triggers.categoryFailed.Oil"))
            check("the pane lists the last test play's errors",
                  shown("triggers.runErrors") == "Last test play: 2 runtime errors" && UICheck.exists("triggers.runError.1"))
            await press("triggers.runError.0", "the error of Oil income is clicked")
            _ = await wait("the trigger's mark", timeout: 5) { UICheck.exists("triggers.failed.Oil income") }
            check("its category opens: the tree marks Oil income failed in test play", UICheck.exists("triggers.failed.Oil income"))
            _ = await wait("its line", timeout: 5) { UICheck.exists("trigger.runError.actions/0/then/0") }
            check("the failing line is red with the error",
                  shown("trigger.runError.actions/0/then/0").contains(failedMessage))
            check("only that line has it", editor.mapTriggers.lines.filter { !$0.runError.isEmpty }.count == 1)
            await shot("triggers-7-test-play-error")
            check("Text is chosen", UICheck.clickSegment("Text"))
            _ = await wait("the text view", timeout: 5) { UICheck.exists("trigger.textError") }
            check("the text view lists the test play's error at line 7, column 21",
                  shown("trigger.textErrors") == "errors: 1"
                  && UICheck.axFind("trigger.textError").map { UICheck.axText($0).joined(separator: " ") }?
                      .contains("line 7, column 21: test play: " + failedMessage) == true)
            await shot("triggers-8-test-play-error-text")
            check("Lines is chosen", UICheck.clickSegment("Lines"))
            // A test play without errors (the next Play does the same with its own play.log).
            try? "TEST_MAP ok frames=300\n".write(to: playLog, atomically: true, encoding: .utf8)
            editor.send(editorCommand("play.read_log", playLog.path))
            _ = await wait("no errors", timeout: 10) { editor.mapTriggers.runErrors.isEmpty }
            await settle()
            check("a log without errors clears them", editor.mapTriggers.runErrors.isEmpty && trigger("Oil income")?.failed == false
                  && !UICheck.exists("triggers.failed.Oil income") && !UICheck.exists("triggers.categoryFailed.Oil")
                  && !UICheck.exists("triggers.runErrors"))

            // 11. The "?" help of the engine terms: the object events and the KindOf condition.
            await press("triggers.newTrigger", "New Trigger… is pressed")
            if await sheetUp("triggers.newTriggerName") {
                check("the trigger name is typed", await UICheck.fill("Trigger name", id: "triggers.newTriggerName", with: "Deaths"))
            }
            _ = await wait("the trigger Deaths", timeout: 5) { trigger("Deaths") != nil && UICheck.exists("trigger.add.events/0") }
            await press("trigger.add.events/0", "the + of Events is pressed")
            if await sheetUp("newLine.function.object.did_die") {
                for event in ["object.did_die", "object.will_destroy", "object.did_destroy"] {
                    check("the function list has the \"?\" of \(event)", UICheck.exists("newLine.help.\(event)"))
                }
                check("time.every, no engine term, has none", !UICheck.exists("newLine.help.time.every"))
                await press("newLine.help.object.did_die", "the \"?\" of object.did_die in the list is clicked")
                _ = await wait("its popover", timeout: 5) { UICheck.exists("newLine.help.object.did_die.text") }
                check("the list's \"?\" opens the help", UICheck.exists("newLine.help.object.did_die.text"))
                await shotWithPopover("triggers-9-help-picker")
                UICheck.post(key: "\u{1b}", code: 53, modifiers: [], window: NSApp.keyWindow ?? window)
                await settle()
                await press("newLine.function.object.did_die", "An object did die is picked")
                await press("newLine.add", "Add is pressed")
            }
            _ = await wait("the event", timeout: 5) { line("Deaths", "events/0") != nil }
            let didDie = line("Deaths", "events/0")
            check("the event is object.did_die, with its help in the store", didDie?.text == "object.did_die()"
                  && didDie?.help.hasPrefix("object.did_die: An object has died") == true)
            _ = await wait("its \"?\"", timeout: 5) { UICheck.exists("trigger.help.events/0") }
            check("the line has a \"?\"", UICheck.exists("trigger.help.events/0"))
            await press("trigger.help.events/0", "the line's \"?\" is clicked")
            _ = await wait("the help", timeout: 5) { UICheck.exists("trigger.help.events/0.text") }
            let didDieHelp = shown("trigger.help.events/0.text")
            check("the popover shows the core's help: dead, the kill counted, still on the map, debris",
                  didDieHelp == didDie?.help && didDieHelp.contains("already counts the object as dead")
                  && didDieHelp.contains("kill is already counted") && didDieHelp.contains("still whole and on the map")
                  && didDieHelp.contains("debris") && didDieHelp.contains("kind_of(\"STRUCTURE\")"))
            await shotWithPopover("triggers-10-help-did-die")
            UICheck.post(key: "\u{1b}", code: 53, modifiers: [], window: NSApp.keyWindow ?? window)
            await settle()
            await press("trigger.add.conditions/0", "the + of Conditions is pressed")
            if await sheetUp("newLine.function.object.is_kind_of") {
                check("the KindOf condition has its \"?\"", UICheck.exists("newLine.help.object.is_kind_of"))
                await press("newLine.function.object.is_kind_of", "Object is of a KindOf is picked")
                await press("newLine.add", "Add is pressed")
            }
            _ = await wait("the condition", timeout: 5) { line("Deaths", "conditions/0") != nil }
            check("the condition is object.is_kind_of(event.object(), kind_of(\"STRUCTURE\"))",
                  line("Deaths", "conditions/0")?.text == "object.is_kind_of(event.object(), kind_of(\"STRUCTURE\"))"
                  && line("Deaths", "conditions/0")?.help.hasPrefix("object.is_kind_of: KindOf: ") == true)
            _ = await wait("the KindOf argument", timeout: 5) { UICheck.exists("trigger.arg.conditions/0/condition/argument/1") }
            await press("trigger.arg.conditions/0/condition/argument/1", "the KindOf argument is clicked")
            if await sheetUp("argument.kind") {
                check("the argument dialog has the \"?\" of KindOf", UICheck.exists("argument.help"))
                check("Preset is chosen", UICheck.pressSegment("Preset", in: "argument.kind"))
                await settle()
                check("the presets are the engine's KindOf names", UICheck.exists("argument.preset.STRUCTURE")
                      && UICheck.exists("argument.preset.INFANTRY"))
                await press("argument.help", "the \"?\" of KindOf is clicked")
                _ = await wait("the KindOf help", timeout: 5) { UICheck.exists("argument.help.text") }
                check("it says what KindOf is in the engine", shown("argument.help.text").hasPrefix("KindOf: ")
                      && shown("argument.help.text").contains("INI"))
                await shotWithPopover("triggers-11-help-kind-of")
                // Closed by its "?" again (Esc would also cancel the dialog).
                await press("argument.help", "the \"?\" is clicked again: closed")
                _ = await wait("the popover closed", timeout: 5) { !UICheck.exists("argument.help.text") }
                await press("argument.preset.INFANTRY", "INFANTRY is picked")
                await press("argument.ok", "OK is pressed")
            }
            _ = await wait("INFANTRY", timeout: 5) { line("Deaths", "conditions/0")?.text.contains("INFANTRY") == true }
            check("the condition is now KindOf INFANTRY",
                  line("Deaths", "conditions/0")?.text == "object.is_kind_of(event.object(), kind_of(\"INFANTRY\"))")

            // 12. The Hormuz set's engine terms (END-TRIGGERS-DESIGN.md 13): their "?" in the function lists,
            // and an action line with its help.
            await press("trigger.add.conditions/1", "the + of Conditions is pressed again")
            if await sheetUp("newLine.function.area.contains") {
                for function in ["area.contains", "object.is_structure"] {
                    check("the condition list has the \"?\" of \(function)", UICheck.exists("newLine.help.\(function)"))
                }
                UICheck.post(key: "\u{1b}", code: 53, modifiers: [], window: NSApp.keyWindow ?? window)
                await settle()
            }
            _ = await wait("the list closed", timeout: 5) { !UICheck.exists("newLine.function.area.contains") }
            await press("trigger.add.actions/0", "the + of Actions is pressed")
            if await sheetUp("newLine.function.message.all") {
                for function in ["oil.set_income", "oil.show_income", "oil.hide_income", "message.all"] {
                    check("the action list has the \"?\" of \(function)", UICheck.exists("newLine.help.\(function)"))
                }
                check("trigger.enable, no engine term, has none", !UICheck.exists("newLine.help.trigger.enable"))
                await press("newLine.help.oil.show_income", "the \"?\" of oil.show_income is clicked")
                _ = await wait("its popover", timeout: 5) { UICheck.exists("newLine.help.oil.show_income.text") }
                check("it names EA's script action", shown("newLine.help.oil.show_income.text").contains("OIL_DERRICK_INCOME_DISPLAY"))
                await shotWithPopover("triggers-12-help-income-display")
                UICheck.post(key: "\u{1b}", code: 53, modifiers: [], window: NSApp.keyWindow ?? window)
                await settle()
                // The radar event (END-TRIGGERS-DESIGN.md 13.2): in the list, with its "?".
                check("the action list has radar.create_event", UICheck.exists("newLine.function.radar.create_event"))
                await press("newLine.help.radar.create_event", "the \"?\" of radar.create_event is clicked")
                _ = await wait("its popover", timeout: 5) { UICheck.exists("newLine.help.radar.create_event.text") }
                check("it names EA's script action and the engine's Radar::createEvent",
                      shown("newLine.help.radar.create_event.text").contains("OBJECT_CREATE_RADAR_EVENT")
                      && shown("newLine.help.radar.create_event.text").contains("Radar::createEvent"))
                await shotWithPopover("triggers-12-help-radar-event")
                UICheck.post(key: "\u{1b}", code: 53, modifiers: [], window: NSApp.keyWindow ?? window)
                await settle()
                await press("newLine.function.message.all", "Message to all players is picked")
                check("the line is typed", await UICheck.fill("The line as text", id: "newLine.text",
                                                              with: "message.all(\"Crisis in the strait\")", returnKey: false))
                await press("newLine.add", "Add is pressed")
            }
            _ = await wait("the action", timeout: 5) { line("Deaths", "actions/0") != nil }
            let message = line("Deaths", "actions/0")
            check("the action is message.all, its help says where EA's DISPLAY_TEXT shows text",
                  message?.text == "message.all(\"Crisis in the strait\")"
                  && message?.help.hasPrefix("message.all: A message line on every player's screen") == true
                  && message?.help.contains("DISPLAY_TEXT") == true)
            _ = await wait("its \"?\"", timeout: 5) { UICheck.exists("trigger.help.actions/0") }
            check("the action line has a \"?\"", UICheck.exists("trigger.help.actions/0"))
            check("no errors", editor.mapTriggers.errorTotal == 0)

            // 13. The run order: one list for the map. A trigger of another category is made (it runs
            // last), moved earlier past the triggers of the first category with Earlier, then later again;
            // its number in the tree and the detail follow; the "?" says what the order is.
            @MainActor func order() -> [String] { editor.mapTriggers.triggers.sorted { $0.position < $1.position }.map(\.name) }
            await press("triggers.newCategory", "New Category… is pressed")
            if await sheetUp("triggers.newCategoryName") {
                check("the category name is typed", await UICheck.fill("Category name", id: "triggers.newCategoryName", with: "Tension"))
            }
            _ = await wait("the category", timeout: 5) { editor.mapTriggers.categories.contains { $0.name == "Tension" } }
            await press("triggers.newTrigger", "New Trigger… is pressed")
            if await sheetUp("triggers.newTriggerName") {
                check("the trigger name is typed", await UICheck.fill("Trigger name", id: "triggers.newTriggerName", with: "Calm"))
            }
            _ = await wait("Calm", timeout: 5) { trigger("Calm") != nil }
            _ = await wait("its details", timeout: 5) { shown("trigger.name") == "Calm" || UICheck.exists("trigger.runOrder") }
            check("its category is chosen in the pop-up", await UICheck.pick("Tension", from: "trigger.category"))
            _ = await wait("Calm in Tension", timeout: 5) { trigger("Calm")?.category == "Tension" }
            let total = editor.mapTriggers.triggers.count
            check("Calm (Tension) runs last, \(total) of \(total): \(order())", order().last == "Calm" && trigger("Calm")?.category == "Tension")
            _ = await wait("the detail's run order", timeout: 5) { shown("trigger.runOrder") == "Run order: \(total) of \(total)" }
            check("the detail says Run order: \(total) of \(total) (\(shown("trigger.runOrder")))",
                  shown("trigger.runOrder") == "Run order: \(total) of \(total)")
            for step in 1..<total {
                await press("trigger.runEarlier", "Earlier is pressed (\(step))")
                _ = await wait("earlier", timeout: 5) { trigger("Calm")?.position == total - 1 - step }
            }
            check("Calm runs first now, past the other category's triggers: \(order())",
                  order().first == "Calm" && trigger("Calm")?.category == "Tension")
            _ = await wait("the detail's run order", timeout: 5) { shown("trigger.runOrder") == "Run order: 1 of \(total)" }
            check("the detail says Run order: 1 of \(total), Earlier is off",
                  shown("trigger.runOrder") == "Run order: 1 of \(total)" && UICheck.axFind("trigger.runEarlier").map { (UICheck.axValue($0, kAXEnabledAttribute) as? Bool) == false } == true)
            check("the tree's row shows 1.", UICheck.axFind("triggers.tree.Calm").map { row in
                UICheck.axFirst(under: row, limit: 50) { UICheck.axText($0).contains("1.") } != nil } == true)
            await shot("triggers-13-run-order")
            await press("trigger.runLater", "Later is pressed")
            _ = await wait("later", timeout: 5) { trigger("Calm")?.position == 1 }
            check("Calm runs second: \(order())", order().dropFirst().first == "Calm")
            await press("trigger.help.run_order", "the \"?\" of the run order is clicked")
            _ = await wait("its popover", timeout: 5) { UICheck.exists("trigger.help.run_order.text") }
            check("it says the run order is one list for the map, categories do not change it",
                  shown("trigger.help.run_order.text").contains("one list for the whole map")
                  && shown("trigger.help.run_order.text").contains("Categories are only folders"))
            await shotWithPopover("triggers-14-help-run-order")
            await press("trigger.help.run_order", "the \"?\" is clicked again: closed")
            let runUndo = editor.mapEdit.undoCount
            check("Edit > Undo is chosen", UICheck.menuBar("Edit", "Undo"))
            _ = await wait("undone", timeout: 5) { trigger("Calm")?.position == 0 }
            check("undo put Calm first again (one step)", trigger("Calm")?.position == 0 && editor.mapEdit.undoCount == runUndo - 1)

            log("failed: \(failures)")
            exit(failures)
        }
    }
}
