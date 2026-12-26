import AppKit
import MetalKit
import simd

/// MTKView that turns mouse and key input into core commands (`map.press`, `map.drag`,
/// `map.release`, `map.click_right`, `edit.*`) with what needs the camera: the ground point under
/// the cursor, the objects under it and those inside a rubber band. What an input means (select,
/// move, place, pan) is the core's decision; the view moves its camera when the store's gesture
/// says "pan" or "orbit". Scroll and pinch zoom and the rotate gesture turn the camera directly.
final class MapMTKView: MTKView {
    var state: MapViewState?
    weak var renderer: MapRenderer?
    weak var editor: EditorModel?
    private var downPoint: NSPoint?
    private var lastPoint: NSPoint?
    private var dragged = false
    /// The core has run this press (its answer came): the store's gesture is this press's. Until
    /// then a drag keeps its camera movement and a release waits.
    private var pressRun = false
    private var pressSerial = 0
    private var heldMoves: [SIMD2<Float>] = []

    /// The gesture is the core's answer to the press: a pan or a turn waits for it, then takes the
    /// moves one by one, as they came (the camera clamps its tilt at each). "move": the renderer
    /// draws the selection where the store says.
    private func moveCamera() {
        guard let state else { return }
        for delta in heldMoves {
            switch editor?.mapGesture.kind {
            case "pan": state.pan(dx: delta.x, dy: delta.y, viewHeight: Float(bounds.height))
            case "orbit": state.rotate(dx: delta.x, dy: delta.y)
            default: break
            }
        }
        heldMoves.removeAll()
    }
    private var heldRelease: (() -> Void)?
    private let band = CAShapeLayer()
    private var tracking: NSTrackingArea?

    override var acceptsFirstResponder: Bool { true }

    override func viewDidMoveToWindow() {
        super.viewDidMoveToWindow()
        // Mouse moves reach the view as the first responder too, not only through its tracking
        // area (whose idea of where the pointer is can lag after a layout change).
        window?.acceptsMouseMovedEvents = true
    }

    /// A point of the view with the origin top left, as MapViewState takes it.
    private func viewPoint(_ point: NSPoint) -> CGPoint { CGPoint(x: point.x, y: bounds.height - point.y) }
    private func viewPoint(_ event: NSEvent) -> CGPoint { viewPoint(convert(event.locationInWindow, from: nil)) }

    private func ground(_ event: NSEvent) -> SIMD2<Float>? {
        guard let state, let renderer,
              let point = state.groundPoint(at: viewPoint(event), size: bounds.size, scene: renderer.scene) else { return nil }
        return SIMD2(point.x, point.y)
    }

    /// "x\ty" of the ground under the cursor, "\t" when it is off the map.
    private func groundArgument(_ event: NSEvent) -> String {
        guard let point = ground(event) else { return "\t" }
        return EditorModel.number(point.x) + "\t" + EditorModel.number(point.y)
    }

    /// "\t<radius>": how far 8 points of the view reach on the ground under the cursor (world units),
    /// what counts as on a polygon trigger's point or edge; "" off the map.
    private func pickRadiusArgument(_ event: NSEvent) -> String {
        guard let state, let renderer else { return "" }
        let point = viewPoint(event)
        guard let here = state.groundPoint(at: point, size: bounds.size, scene: renderer.scene),
              let there = state.groundPoint(at: CGPoint(x: point.x + 8, y: point.y), size: bounds.size, scene: renderer.scene)
        else { return "" }
        return "\t" + EditorModel.number(max(simd_distance(here, there), 1))
    }

    private func hitsArgument(_ event: NSEvent) -> String {
        (renderer?.hits(at: viewPoint(event), size: bounds.size) ?? []).map(String.init).joined(separator: ",")
    }

    private static func modifiers(_ event: NSEvent) -> String {
        var names: [String] = []
        if event.modifierFlags.contains(.shift) { names.append("shift") }
        if event.modifierFlags.contains(.option) { names.append("alt") }
        if event.modifierFlags.contains(.command) { names.append("cmd") }
        return names.joined(separator: ",")
    }

    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        if let tracking { removeTrackingArea(tracking) }
        let area = NSTrackingArea(rect: bounds, options: [.mouseMoved, .mouseEnteredAndExited, .activeInKeyWindow, .inVisibleRect],
                                  owner: self, userInfo: nil)
        addTrackingArea(area)
        tracking = area
    }

    override func mouseMoved(with event: NSEvent) {
        // Where ⌘V pastes; nil while the pointer is over another view.
        let inside = bounds.contains(convert(event.locationInWindow, from: nil))
        editor?.cursorGround = inside ? ground(event) : nil
    }

    override func mouseExited(with event: NSEvent) {
        editor?.cursorGround = nil
    }

    override func mouseDown(with event: NSEvent) {
        window?.makeFirstResponder(self)
        if event.modifierFlags.contains(.control) {
            rightMouseDown(with: event)
            return
        }
        downPoint = convert(event.locationInWindow, from: nil)
        lastPoint = downPoint
        dragged = false
        if let release = heldRelease {  // the press before is still not answered: it ends first
            heldRelease = nil
            release()
        }
        pressRun = false
        pressSerial += 1
        let serial = pressSerial
        heldMoves.removeAll()
        editor?.send("map.press\t" + groundArgument(event) + "\t" + Self.modifiers(event) + "\t" + hitsArgument(event)
                     + pickRadiusArgument(event)) {
            [weak self] _ in
            guard let self, serial == self.pressSerial else { return }
            self.pressRun = true
            self.moveCamera()
            if let release = self.heldRelease {
                self.heldRelease = nil
                release()
            }
        }
    }

    override func mouseDragged(with event: NSEvent) {
        guard let state, let editor, let downPoint else { return }
        // Deltas from the locations, not event.deltaX/Y (not every event source fills those).
        let point = convert(event.locationInWindow, from: nil)
        let dx = Float(point.x - (lastPoint ?? point).x)
        let dy = Float((lastPoint ?? point).y - point.y)  // down is positive, like NSEvent.deltaY
        lastPoint = point
        if !dragged {
            dragged = hypot(point.x - downPoint.x, point.y - downPoint.y) > 3
            guard dragged else { return }
        }
        editor.cursorGround = ground(event)  // the brush under the cursor follows the drag
        editor.send("map.drag\t" + groundArgument(event))
        heldMoves.append(SIMD2(dx, dy))
        guard pressRun else { return }
        moveCamera()
        if editor.mapGesture.kind == "band" { showBand(from: downPoint, to: point) }
    }

    override func mouseUp(with event: NSEvent) {
        defer { downPoint = nil; lastPoint = nil; band.removeFromSuperlayer() }
        guard let editor, let downPoint else { return }
        let point = convert(event.locationInWindow, from: nil)
        // A rubber band needs the press's gesture: before the core ran the press, the release waits.
        let release = { [weak self, weak editor] in
            guard let self, let editor else { return }
            var inside = ""
            if editor.mapGesture.kind == "band", let renderer = self.renderer {
                let a = self.viewPoint(downPoint), b = self.viewPoint(point)
                let rect = CGRect(x: min(a.x, b.x), y: min(a.y, b.y), width: abs(a.x - b.x), height: abs(a.y - b.y))
                inside = renderer.objects(in: rect, size: self.bounds.size).map(String.init).joined(separator: ",")
            }
            editor.send("map.release\t" + inside)
        }
        if pressRun { release() } else { heldRelease = release }
    }

    private func showBand(from a: NSPoint, to b: NSPoint) {
        if band.superlayer == nil, let layer {
            band.fillColor = NSColor.controlAccentColor.withAlphaComponent(0.15).cgColor
            band.strokeColor = NSColor.controlAccentColor.cgColor
            band.lineWidth = 1
            layer.addSublayer(band)
        }
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        band.frame = bounds
        band.path = CGPath(rect: CGRect(x: min(a.x, b.x), y: min(a.y, b.y), width: abs(a.x - b.x), height: abs(a.y - b.y)),
                           transform: nil)
        CATransaction.commit()
    }

    override func rightMouseDown(with event: NSEvent) {
        window?.makeFirstResponder(self)
        editor?.send("map.click_right\t" + groundArgument(event) + "\t" + hitsArgument(event) + pickRadiusArgument(event))
    }

    override func keyDown(with event: NSEvent) {
        guard let editor else { return super.keyDown(with: event) }
        switch event.keyCode {
        case 51, 117: editor.send("edit.delete")  // Delete, Forward Delete
        case 53: editor.send("edit.cancel")       // Esc
        case 36, 76 where editor.mapEditor.tool == "polygon" || editor.mapEditor.tool == "water":
            editor.send("polygon.close")  // Return, Enter
        default:
            switch event.charactersIgnoringModifiers {  // with ⇧ these are { and } on most layouts
            case "[": editor.send("edit.rotate\t-15")
            case "]": editor.send("edit.rotate\t15")
            case "{": editor.send("edit.rotate\t-1")
            case "}": editor.send("edit.rotate\t1")
            default: super.keyDown(with: event)
            }
        }
    }

    // Like every Mac app with a canvas: a two-finger trackpad swipe moves the map (the deltas
    // already follow the user's natural-scrolling setting), a pinch zooms (magnify below).
    // A mouse wheel, which only has lines, zooms; so does ⌘ with either.
    override func scrollWheel(with event: NSEvent) {
        guard let state else { return }
        if event.hasPreciseScrollingDeltas && !event.modifierFlags.contains(.command) {
            state.pan(dx: Float(event.scrollingDeltaX), dy: Float(event.scrollingDeltaY),
                      viewHeight: Float(bounds.height))
        } else {
            let lines = event.hasPreciseScrollingDeltas ? event.scrollingDeltaY * 0.1 : event.scrollingDeltaY
            zoom(by: 1 + Float(lines) * -0.1, at: event)
        }
    }

    override func magnify(with event: NSEvent) {
        zoom(by: 1 - Float(event.magnification), at: event)
    }

    private func zoom(by factor: Float, at event: NSEvent) {
        guard let state else { return }
        guard let renderer else { return state.zoom(by: factor) }
        state.zoom(by: factor, at: viewPoint(event), size: bounds.size, scene: renderer.scene)
    }

    override func rotate(with event: NSEvent) {
        state?.rotate(dx: Float(event.rotation) * 2, dy: 0)
    }
}
