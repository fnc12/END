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

// One slot of the map's slot rules in the Map Properties sheet: each column a control that sends map.slots.set.
import SwiftUI

struct MapSlotRuleRow: View {
    @Environment(EditorModel.self) private var editor
    let slot: MapSlotRule

    private var prefix: String { "properties.slot.\(slot.position)" }

    private func set(_ column: String, _ value: String) {
        editor.send(editorCommand("map.slots.set", String(slot.position), column, value))
    }

    private func flag(_ value: Bool) -> String { value ? "1" : "0" }

    var body: some View {
        VStack(alignment: .leading, spacing: 4) {
            HStack(spacing: 8) {
                Text(slot.position == 0 ? "Slot 0 (host)" : "Slot \(slot.position)").bold()
                    .frame(width: 96, alignment: .leading)
                Picker("Controller", selection: Binding(get: { slot.controller }, set: { set("controller", $0) })) {
                    Text("Any").tag("any")
                    Text("Human").tag("human")
                    Text("Computer").tag("computer")
                    Text("Map (triggers)").tag("map")
                }
                .frame(width: 210)
                .accessibilityIdentifier("\(prefix).controller")
                Toggle("Locked", isOn: Binding(get: { slot.controllerLocked },
                                               set: { set("controller_locked", flag($0)) }))
                    .help("The lobby shows the controller and does not let it change")
                    .accessibilityIdentifier("\(prefix).controllerLocked")
                Spacer()
                Button("Delete", role: .destructive) {
                    editor.send(editorCommand("map.slots.delete", String(slot.position)))
                }
                .accessibilityIdentifier("\(prefix).delete")
            }
            HStack(spacing: 8) {
                Spacer().frame(width: 96)
                Picker("Difficulty", selection: Binding(get: { slot.difficulty }, set: { set("difficulty", $0) })) {
                    Text("Lobby's").tag("")
                    Text("Easy").tag("easy")
                    Text("Medium").tag("medium")
                    Text("Hard").tag("hard")
                }
                .frame(width: 210)
                .accessibilityIdentifier("\(prefix).difficulty")
                Toggle("Locked", isOn: Binding(get: { slot.difficultyLocked },
                                               set: { set("difficulty_locked", flag($0)) }))
                    .help("The lobby shows the difficulty and does not let it change")
                    .accessibilityIdentifier("\(prefix).difficultyLocked")
                Picker("Starting objects", selection: Binding(get: { slot.startingObjects },
                                                              set: { set("starting_objects", $0) })) {
                    Text("Faction's").tag("faction")
                    Text("None").tag("none")
                }
                .frame(width: 200)
                .help("Faction's: the faction's Command Center and units at its start; None: the map places them")
                .accessibilityIdentifier("\(prefix).startingObjects")
            }
            HStack(spacing: 8) {
                Spacer().frame(width: 96)
                CommitField(title: "Factions (lobby's)", value: slot.factions, identifier: "\(prefix).factions") {
                    set("factions", $0)
                }
                .multilineTextAlignment(.leading)
                .help("PlayerTemplate names separated by ';' (FactionAmerica;FactionChina), empty: the lobby's list")
                Toggle("Hidden", isOn: Binding(get: { slot.factionHidden }, set: { set("faction_hidden", flag($0)) }))
                    .help("The map gives the faction; the lobby does not show it")
                    .accessibilityIdentifier("\(prefix).factionHidden")
                CommitField(title: "Starts (any)", value: slot.startPositions, identifier: "\(prefix).startPositions") {
                    set("start_positions", $0)
                }
                .frame(width: 90)
                .help("The start positions it may take: 1;2, empty any, none: no start position")
                CommitField(title: "Teams (any)", value: slot.teams, identifier: "\(prefix).teams") {
                    set("teams", $0)
                }
                .frame(width: 90)
                .help("The teams it may join: 1;2, empty any")
                Text("Money")
                CommitField(title: "Lobby's", value: slot.startingMoney, identifier: "\(prefix).startingMoney") {
                    set("starting_money", $0)
                }
                .frame(width: 80)
                .help("The money the slot's player starts with, a number from 0; empty: the lobby's Starting Cash")
            }
        }
        .padding(.vertical, 2)
    }
}
