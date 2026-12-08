// `END Editor --ui-check-trigger-colors <zh> <base> <map path> <out.txt>` checks the colours of a map that already has
// END triggers (Straight to Hormuz, say), like --ui-check (UICheck.swift, whose helpers it uses): purple means "differs
// from the game's original", and the game has no END triggers, so nothing of the Triggers pane is purple (the tree's
// categories and triggers, the selected trigger's name, the map's variables); an object the map changes compared with
// the game's is still purple (the Objects table and its changed fields). The Triggers pane, with the first trigger
// selected, and the changed object are shot in the light and in the dark appearance (<name>-light.png,
// <name>-dark.png next to the out file), the window drawn by itself (no screen recording needed; the sidebar's and
// the toolbar's translucent backgrounds come out blank there). "SHOT <name> window <number>" is logged 3 s before the
// next step, for a real screenshot from outside (`screencapture -l <number>`). The exit code is the number of failed
// checks.
import AppKit
import ApplicationServices

enum TriggerColorsCheck {
    struct Request {
        let zh: String
        let base: String
        let map: String
        let out: String
    }

    static var request: Request?
    /// The check runs once, for the first model (SwiftUI can make the app's model more than once).
    static var started = false

    @MainActor static func parseArguments() {
        let arguments = CommandLine.arguments
        guard let at = arguments.firstIndex(of: "--ui-check-trigger-colors") else { return }
        let values = Array(arguments[(at + 1)...])
        guard values.count == 4 else {
            FileHandle.standardError.write("usage: --ui-check-trigger-colors <zh> <base> <map path> <out.txt>\n".data(using: .utf8)!)
            exit(2)
        }
        request = Request(zh: values[0], base: values[1], map: values[2], out: values[3])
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
                if !ok {
                    failures += 1
                }
            }
            @MainActor func wait(_ what: String, timeout: Double = 20, until done: () -> Bool) async -> Bool {
                let start = Date()
                while !done() {
                    if Date().timeIntervalSince(start) > timeout {
                        check("timeout: \(what)", false)
                        return false
                    }
                    try? await Task.sleep(nanoseconds: 20_000_000)
                }
                return true
            }
            @MainActor func settle(_ seconds: Double = 0.5) async { try? await Task.sleep(nanoseconds: UInt64(seconds * 1e9)) }
            // The main window as <name>-light.png and <name>-dark.png: the app's appearance set to each in turn.
            @MainActor func shotInBothAppearances(_ name: String, window: NSWindow) async {
                for (suffix, appearance) in [("light", NSAppearance.Name.aqua), ("dark", NSAppearance.Name.darkAqua)] {
                    NSApp.appearance = NSAppearance(named: appearance)
                    await settle(1.2)
                    log("SHOT \(name)-\(suffix) window \(window.windowNumber)")
                    guard let view = window.contentView, let rep = view.bitmapImageRepForCachingDisplay(in: view.bounds) else {
                        continue
                    }
                    view.cacheDisplay(in: view.bounds, to: rep)
                    try? rep.representation(using: .png, properties: [:])?.write(to: shots.appendingPathComponent("\(name)-\(suffix).png"))
                    await settle(3)
                }
                NSApp.appearance = nil
            }

            if !(await wait("game", timeout: 180) { editor.status.state == "ready" }) {
                exit(failures)
            }
            _ = await wait("the window", timeout: 20) { NSApp.windows.contains { $0.isVisible && $0.contentView != nil } }
            guard let window = NSApp.windows.first(where: { $0.isVisible && $0.contentView != nil }) else {
                log("no window")
                exit(1)
            }
            NSApp.activate(ignoringOtherApps: true)
            window.makeKeyAndOrderFront(nil)
            if let screen = window.screen ?? NSScreen.main {
                window.setFrame(screen.visibleFrame, display: true)
            }
            editor.openMap(request.map)
            _ = await wait("the map", timeout: 120) { editor.mapState == "ready" }
            check("the map is open", editor.mapState == "ready")
            await settle()

            // 1. The Triggers pane: the map's triggers, none of them purple.
            check("the Triggers segment is clicked", UICheck.clickSegment("Triggers"))
            _ = await wait("the Triggers pane", timeout: 15) { UICheck.exists("triggers.newTrigger") }
            _ = await wait("the map's triggers", timeout: 15) { !editor.mapTriggers.triggers.isEmpty }
            let triggers = editor.mapTriggers
            check("the map has triggers (\(triggers.triggers.count)), categories (\(triggers.categories.count)), "
                  + "variables (\(triggers.variables.count))", !triggers.triggers.isEmpty)
            check("no category is purple", !triggers.categories.contains { $0.purple })
            check("no trigger is purple", !triggers.triggers.contains { $0.purple })
            check("no variable of the map is purple", !triggers.variables.contains { $0.purple })
            if let first = triggers.triggers.first {
                UserDefaults.standard.set(first.name, forKey: "selectedTrigger")
                _ = await wait("the trigger's details", timeout: 10) { UICheck.exists("trigger.name") }
                check("\(first.name) is selected, its details shown", UICheck.exists("trigger.name"))
                check("its name in the tree is drawn plain", (UICheck.axFind("triggers.tree.name.\(first.name)")
                    .flatMap { UICheck.axValue($0, kAXValueAttribute) as? String }) == "plain")
            }
            await shotInBothAppearances("trigger-colors-triggers", window: window)

            // 2. The Objects mode: an object the map changes compared with the game's is purple.
            check("the toolbar's Objects segment is clicked", UICheck.clickSegment("Objects"))
            await settle(1)
            guard let changed = editor.objects.first(where: { !$0.layer.isEmpty && !$0.mapChanged.isEmpty })
                ?? editor.objects.first(where: { !$0.layer.isEmpty }) else {
                check("the map changes an object of the game", false)
                exit(failures)
            }
            check("\(changed.name) is the map's (\(changed.layer)), changed: \(changed.mapChanged.sorted())", true)
            // The sidebar's "This map" (the map's objects only), then the object's row.
            check("the sidebar's This map is clicked", UICheck.clickRow(showing: "This map: \(editor.mapScene.name) "
                + "(\(editor.objects.filter { !$0.layer.isEmpty }.count))"))
            await settle(1)
            check("its row is clicked", UICheck.clickRow(showing: changed.name))
            _ = await wait("its fields", timeout: 10) { UICheck.exists("mapobj.field.scale") }
            check("the table marks it as the map's (purple)", UICheck.exists("objects.layer." + changed.layer))
            await settle(1.5)
            await shotInBothAppearances("trigger-colors-object", window: window)
            log("failures: \(failures)")
            exit(failures)
        }
    }
}
