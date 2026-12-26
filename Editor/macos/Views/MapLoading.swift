import SwiftUI

/// The map being opened: its name, how far it is and what the core is writing. The UI stays usable
/// meanwhile (the core works on its own queue): another map can be chosen, the newest one wins.
struct MapLoading: View {
    @Environment(EditorModel.self) private var editor

    var body: some View {
        VStack(spacing: 6) {
            Text("Opening \(editor.mapLoadingName)…").font(.headline)
            ProgressView(value: min(max(editor.mapProgress, 0), 1))
                .frame(width: 260)
                .accessibilityIdentifier("map.progress")
            Text(editor.mapMessage).font(.caption).foregroundStyle(.secondary).lineLimit(1)
        }
        .padding(14)
        .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 8))
    }
}
