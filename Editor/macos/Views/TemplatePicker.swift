import SwiftUI

/// A searchable list of the object templates to place.
struct TemplatePicker: View {
    @Environment(EditorModel.self) private var editor
    @State private var search = ""
    let choose: (String) -> Void

    private var shown: [ObjectItem] {
        let all = editor.objects
        guard !search.isEmpty else { return all }
        return all.filter { $0.name.localizedCaseInsensitiveContains(search) || $0.side.localizedCaseInsensitiveContains(search) }
    }

    var body: some View {
        VStack(spacing: 6) {
            TextField("Name or side", text: $search).textFieldStyle(.roundedBorder)
                .accessibilityIdentifier("picker.search")
            List(shown) { item in
                Button { choose(item.name) } label: {
                    HStack {
                        Text(item.name)
                        Spacer()
                        Text(item.side).foregroundStyle(.secondary).font(.caption)
                    }
                    .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                .accessibilityIdentifier("picker.item." + item.name)
            }
            .frame(width: 340, height: 420)
        }
        .padding(8)
    }
}
