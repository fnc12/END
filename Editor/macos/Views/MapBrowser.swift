import SwiftUI

/// Map list on the left, the map on the right.
struct MapBrowser: View {
    @Environment(EditorModel.self) private var editor
    @State private var search = ""
    @State private var selection: MapListItem.ID?

    private var shown: [MapListItem] {
        editor.maps.filter { search.isEmpty || $0.name.localizedCaseInsensitiveContains(search) }
    }

    var body: some View {
        NavigationSplitView {
            List(shown, selection: $selection) { item in
                VStack(alignment: .leading) {
                    Text(item.name)
                    Text(item.source).font(.caption2).foregroundStyle(.secondary).lineLimit(1).truncationMode(.middle)
                }
                .tag(item.id)
                .accessibilityIdentifier("maps.item." + item.name)
            }
            .safeAreaInset(edge: .top) {
                // Why END's official maps are missing (no END.app beside the editor or in /Applications).
                if !editor.status.endMapsNote.isEmpty {
                    Text(editor.status.endMapsNote).font(.caption).foregroundStyle(.orange)
                        .frame(maxWidth: .infinity, alignment: .leading).padding(.horizontal, 8)
                        .accessibilityIdentifier("maps.endMapsNote")
                }
            }
            .searchable(text: $search, placement: .sidebar, prompt: "Map name")
            .navigationSplitViewColumnWidth(min: 200, ideal: 260)
            .onChange(of: selection) { _, id in
                if let item = editor.maps.first(where: { $0.id == id }) { editor.openMap(item.path) }
            }
        } detail: {
            MapScreen()
        }
    }
}
