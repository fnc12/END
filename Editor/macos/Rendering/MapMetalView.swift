import AppKit
import MetalKit
import SwiftUI

struct MapMetalView: NSViewRepresentable {
    let scene: MapScene
    let models: [MapModelData]
    let textures: [String: PreviewTexture]
    let editor: EditorModel
    @ObservedObject var state: MapViewState

    func makeCoordinator() -> MapRenderer? { MapRenderer(state: state) }

    func makeNSView(context: Context) -> NSView {
        guard let renderer = context.coordinator else {
            let label = NSTextField(labelWithString: "Metal is not available")
            label.alignment = .center
            return label
        }
        let view = MapMTKView(frame: .zero, device: renderer.device)
        view.state = state
        view.renderer = renderer
        view.editor = editor
        view.colorPixelFormat = .bgra8Unorm
        view.depthStencilPixelFormat = .depth32Float
        view.clearColor = MTLClearColor(red: 0.12, green: 0.13, blue: 0.15, alpha: 1)
        view.preferredFramesPerSecond = 60
        view.delegate = renderer
        // Read every frame, outside SwiftUI: a drag changes it with every mouse move.
        renderer.overlaySource = { [weak editor] in editor?.mapOverlay ?? MapOverlay() }
        update(renderer)
        return view
    }

    func updateNSView(_ view: NSView, context: Context) {
        if let renderer = context.coordinator { update(renderer) }
    }

    private func update(_ renderer: MapRenderer) {
        renderer.present(scene)
        renderer.present(models: models, textures: textures)
    }
}
