import SwiftUI

/// A text field that sends its value when Return is pressed and shows the store's value otherwise.
/// Its title is only its accessibility label: the row it sits in (a LabeledContent) shows the label,
/// and a Form would draw the title again, squeezed next to the value ("Heigh t").
struct CommitField: View {
    let title: String
    let value: String
    let identifier: String
    let commit: (String) -> Void
    @State private var text = ""

    var body: some View {
        TextField(title, text: $text)
            .labelsHidden()
            .accessibilityLabel(title)
            .multilineTextAlignment(.trailing)
            .onAppear { text = value }
            .onChange(of: value) { _, fresh in text = fresh }
            .onSubmit { commit(text) }
            .accessibilityIdentifier(identifier)
    }
}
