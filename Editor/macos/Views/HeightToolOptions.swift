import SwiftUI

/// The height tools' row of the placement bar: which tool (Raise, Lower, Plateau, Smooth, Ramp, WorldBuilder's
/// mound, dig, brush, feather and ramp tools), the brush (round or square, width and feather in world units)
/// and the tool's own setting, each with the core's "?" (editor_terms, subject "terrain"). Every change is a
/// terrain.* command; the core keeps the settings (map_editor) and rounds them like WorldBuilder.
struct HeightToolOptions: View {
    @Environment(EditorModel.self) private var editor

    private func help(_ term: String) -> String { editor.editorTerms[term]?.help ?? "" }

    private static func number(_ value: Double) -> String {
        value == value.rounded() ? String(Int(value)) : String(format: "%g", value)
    }

    var body: some View {
        let state = editor.mapEditor
        let heights = state.heights
        Picker("Height tool", selection: Binding(get: { state.tool }, set: { editor.chooseTool($0) })) {
            Text("Raise").tag("raise")
            Text("Lower").tag("lower")
            Text("Plateau").tag("plateau")
            Text("Smooth").tag("smooth")
            Text("Ramp").tag("ramp")
        }
        .pickerStyle(.segmented)
        .labelsHidden()
        .fixedSize()
        .accessibilityIdentifier("heights.tool")
        HelpMark(text: help(state.tool), id: "heights.help.tool")
        if state.tool == "ramp" {
            Text("Width")
            CommitField(title: "Ramp width", value: Self.number(heights.rampWidth), identifier: "heights.rampWidth") {
                editor.send(editorCommand("terrain.ramp_width", $0))
            }
            .frame(width: 50)
            HelpMark(text: help("ramp_width"), id: "heights.help.rampWidth")
        } else {
            Picker("Brush", selection: Binding(get: { heights.brushShape }, set: {
                editor.send("terrain.brush\t\($0)\t\(Self.number(heights.brushWidth))\t\(Self.number(heights.brushFeather))")
            })) {
                Text("Round").tag("round")
                Text("Square").tag("square")
            }
            .pickerStyle(.segmented)
            .labelsHidden()
            .fixedSize()
            .accessibilityIdentifier("heights.brushShape")
            Text("Width")
            CommitField(title: "Brush width", value: Self.number(heights.brushWidth), identifier: "heights.width") {
                editor.send("terrain.brush\t\(heights.brushShape)\t\($0)\t\(Self.number(heights.brushFeather))")
            }
            .frame(width: 45)
            HelpMark(text: help("brush"), id: "heights.help.brush")
            Text("Feather")
            CommitField(title: "Feather", value: Self.number(heights.brushFeather), identifier: "heights.feather") {
                editor.send("terrain.brush\t\(heights.brushShape)\t\(Self.number(heights.brushWidth))\t\($0)")
            }
            .frame(width: 45)
            HelpMark(text: help("feather"), id: "heights.help.feather")
            switch state.tool {
            case "raise", "lower":
                Text("Strength")
                CommitField(title: "Strength", value: Self.number(heights.strength), identifier: "heights.strength") {
                    editor.send(editorCommand("terrain.strength", $0))
                }
                .frame(width: 55)
                HelpMark(text: help("strength"), id: "heights.help.strength")
            case "plateau":
                Text("Height")
                CommitField(title: "Plateau height", value: Self.number(heights.target), identifier: "heights.target") {
                    editor.send(editorCommand("terrain.target", $0))
                }
                .frame(width: 60)
                HelpMark(text: help("target"), id: "heights.help.target")
            default:
                Text("Rate")
                CommitField(title: "Rate", value: "\(heights.smoothRate)", identifier: "heights.rate") {
                    editor.send("terrain.smoothing\t\($0)\t\(heights.smoothRadius)")
                }
                .frame(width: 35)
                Text("Radius")
                CommitField(title: "Radius", value: "\(heights.smoothRadius)", identifier: "heights.radius") {
                    editor.send("terrain.smoothing\t\(heights.smoothRate)\t\($0)")
                }
                .frame(width: 35)
                HelpMark(text: help("smoothing"), id: "heights.help.smoothing")
            }
        }
        HelpMark(text: help("passability"), id: "heights.help.passability")
    }
}
