/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// The Slots section of the Map Properties sheet: the map's slot rules (map_slot_rules), its victory and general's
// powers rules (map_rules) and what is wrong with them (map_slot_rules_check). The core decides everything (map.slots.*, map.rules.set; one undo step each); Save refuses rules the game cannot play.
import SwiftUI

struct MapSlotRulesSection: View {
    @Environment(EditorModel.self) private var editor

    private var slotRules: MapSlotRulesData { editor.mapProperties.slotRules }
    // The slot rows' own height: the list is as tall as its rows (scrolled only past maximumListHeight), and the sheet
    // gives it that before the strings' list, so no row is hidden under the header.
    @State private var rowsHeight: CGFloat = 0
    private let maximumListHeight: CGFloat = 300

    private func help(_ term: String) -> String { editor.editorTerms[term]?.help ?? "" }

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            HStack {
                Text("Slots: \(slotRules.slots.count)").font(.subheadline.bold())
                    .accessibilityIdentifier("properties.slotCount")
                HelpMark(text: help("slot_rules"), id: "properties.help.slot_rules")
                Spacer()
                Picker("Victory", selection: Binding(get: { slotRules.victory },
                                                     set: { editor.send(editorCommand("map.rules.set", "victory", $0)) })) {
                    Text("By the engine").tag("engine")
                    Text("By the triggers").tag("triggers")
                }
                .frame(width: 240)
                .accessibilityIdentifier("properties.victory")
                HelpMark(text: help("victory"), id: "properties.help.victory")
                Picker("General's powers",
                       selection: Binding(get: { slotRules.generalPowers },
                                          set: { editor.send(editorCommand("map.rules.set", "general_powers", $0)) })) {
                    Text("On").tag("on")
                    Text("Off").tag("off")
                }
                .frame(width: 190)
                .accessibilityIdentifier("properties.generalPowers")
                HelpMark(text: help("general_powers"), id: "properties.help.general_powers")
                Picker("Radar",
                       selection: Binding(get: { slotRules.radar },
                                          set: { editor.send(editorCommand("map.rules.set", "radar", $0)) })) {
                    Text("Normal").tag("normal")
                    Text("On").tag("on")
                }
                .frame(width: 150)
                .accessibilityIdentifier("properties.radar")
                HelpMark(text: help("radar"), id: "properties.help.radar")
            }
            if slotRules.slots.isEmpty {
                Text("No slot rules: the lobby offers its usual slots").foregroundStyle(.secondary)
                    .accessibilityIdentifier("properties.slots.none")
            } else {
                ScrollView {
                    VStack(alignment: .leading, spacing: 6) {
                        ForEach(slotRules.slots) { slot in
                            MapSlotRuleRow(slot: slot)
                            Divider()
                        }
                    }
                    .onGeometryChange(for: CGFloat.self) { geometry in geometry.size.height } action: { rowsHeight = $0 }
                }
                .frame(height: min(max(rowsHeight, 80), maximumListHeight))
                .layoutPriority(1)
            }
            if !slotRules.problem.isEmpty {
                Text(slotRules.problem).font(.caption).foregroundStyle(.red)
                    .accessibilityIdentifier("properties.slots.problem")
            }
            HStack {
                Button("Add Slot") { editor.send("map.slots.add") }
                    .disabled(slotRules.slots.count >= 8)
                    .accessibilityIdentifier("properties.slots.add")
                Button("Clear", role: .destructive) { editor.send("map.slots.clear") }
                    .disabled(slotRules == MapSlotRulesData())
                    .accessibilityIdentifier("properties.slots.clear")
            }
        }
    }
}
