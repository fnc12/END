import SwiftUI

/// The placement bar's first row (PlacementToolRow in the Windows client), its subviews the tools, the
/// core's note and the actions. One line when the tools and the actions fit side by side, the note
/// between them getting what is left (cut in the middle); otherwise the actions go to a line of their
/// own under the tools, the note before them. It asks for no more width than it is offered, so the bar
/// never pushes the map's column wider than the window.
struct PlacementToolRowLayout: Layout {
    private let spacing: CGFloat = 10
    private let lineSpacing: CGFloat = 4

    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        let tools = subviews[0].sizeThatFits(.unspecified)
        let actions = subviews[2].sizeThatFits(.unspecified)
        let oneLine = tools.width + spacing + actions.width
        let width = proposal.width ?? oneLine
        if oneLine <= width {
            let note = subviews[1].sizeThatFits(ProposedViewSize(width: max(0, width - oneLine - spacing), height: nil))
            return CGSize(width: width, height: max(tools.height, actions.height, note.height))
        }
        let wrapped = subviews[0].sizeThatFits(ProposedViewSize(width: width, height: nil))
        let note = subviews[1].sizeThatFits(ProposedViewSize(width: max(0, width - actions.width - spacing), height: nil))
        return CGSize(width: width, height: wrapped.height + lineSpacing + max(actions.height, note.height))
    }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        let tools = subviews[0].sizeThatFits(.unspecified)
        let actions = subviews[2].sizeThatFits(.unspecified)
        let oneLine = tools.width + spacing + actions.width
        if oneLine <= bounds.width {
            subviews[0].place(at: CGPoint(x: bounds.minX, y: bounds.midY), anchor: .leading, proposal: ProposedViewSize(tools))
            subviews[2].place(at: CGPoint(x: bounds.maxX, y: bounds.midY), anchor: .trailing, proposal: ProposedViewSize(actions))
            subviews[1].place(at: CGPoint(x: bounds.maxX - actions.width - spacing, y: bounds.midY), anchor: .trailing,
                              proposal: ProposedViewSize(width: max(0, bounds.width - oneLine - spacing), height: nil))
            return
        }
        let wrapped = subviews[0].sizeThatFits(ProposedViewSize(width: bounds.width, height: nil))
        subviews[0].place(at: CGPoint(x: bounds.minX, y: bounds.minY), anchor: .topLeading,
                          proposal: ProposedViewSize(width: bounds.width, height: nil))
        let line = (bounds.minY + wrapped.height + lineSpacing + bounds.maxY) / 2
        subviews[2].place(at: CGPoint(x: bounds.maxX, y: line), anchor: .trailing, proposal: ProposedViewSize(actions))
        subviews[1].place(at: CGPoint(x: bounds.maxX - actions.width - spacing, y: line), anchor: .trailing,
                          proposal: ProposedViewSize(width: max(0, bounds.width - actions.width - spacing), height: nil))
    }
}
