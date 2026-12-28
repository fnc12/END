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

using System.Windows;
using System.Windows.Controls;
using EndEditor.Core;

namespace EndEditor.Views;

/// One slot of the map's slot rules in the Map Properties dialog: each column a control that sends map.slots.set
/// (the same as macos/Views/MapSlotRuleRow.swift).
public sealed class MapSlotRuleRow : StackPanel
{
    public MapSlotRuleRow(EditorModel editor, MapSlotRule slot)
    {
        Margin = new Thickness(0, 2, 0, 6);
        var position = slot.Position.ToString(System.Globalization.CultureInfo.InvariantCulture);
        var prefix = "properties.slot." + position;
        void Set(string column, string value) => editor.Send(CommandText.Of("map.slots.set", position, column, value));
        static string Flag(bool value) => value ? "1" : "0";
        var title = Ui.Text(slot.Position == 0 ? "Slot 0 (host)" : "Slot " + position, 12, null, FontWeights.SemiBold);
        title.Width = 96;
        var indent = new Border { Width = 96 };

        var controller = Ui.Choice<string>([("Any", "any"), ("Human", "human"), ("Computer", "computer"), ("Map (triggers)", "map")],
                                   slot.Controller, value => Set("controller", value), prefix + ".controller", 150);
        var controllerLocked = Ui.Check("Locked", slot.ControllerLocked, value => Set("controller_locked", Flag(value)),
                                        prefix + ".controllerLocked")
            .Tip("The lobby shows the controller and does not let it change");
        var delete = Ui.Button("Delete", () => editor.Send(CommandText.Of("map.slots.delete", position)), prefix + ".delete");
        Children.Add(Ui.Row(title, controller, controllerLocked, delete));

        var difficulty = Ui.Choice<string>([("Lobby's", ""), ("Easy", "easy"), ("Medium", "medium"), ("Hard", "hard")],
                                   slot.Difficulty, value => Set("difficulty", value), prefix + ".difficulty", 150);
        var difficultyLocked = Ui.Check("Locked", slot.DifficultyLocked, value => Set("difficulty_locked", Flag(value)),
                                        prefix + ".difficultyLocked")
            .Tip("The lobby shows the difficulty and does not let it change");
        var startingObjects = Ui.Choice<string>([("Faction's starting objects", "faction"), ("No starting objects", "none")],
                                        slot.StartingObjects, value => Set("starting_objects", value),
                                        prefix + ".startingObjects", 190)
            .Tip("Faction's: the faction's Command Center and units at its start; None: the map places them");
        Children.Add(Ui.Row(indent, difficulty, difficultyLocked, startingObjects));

        var factions = Ui.CommitField(slot.Factions, value => Set("factions", value), prefix + ".factions", 230)
            .Tip("Factions: PlayerTemplate names separated by ';' (FactionAmerica;FactionChina), empty: the lobby's list");
        var factionHidden = Ui.Check("Hidden", slot.FactionHidden, value => Set("faction_hidden", Flag(value)),
                                     prefix + ".factionHidden")
            .Tip("The map gives the faction; the lobby does not show it");
        var startPositions = Ui.CommitField(slot.StartPositions, value => Set("start_positions", value),
                                            prefix + ".startPositions", 60)
            .Tip("Start positions it may take: 1;2, empty any, none: no start position");
        var teams = Ui.CommitField(slot.Teams, value => Set("teams", value), prefix + ".teams", 60)
            .Tip("Teams it may join: 1;2, empty any");
        var startingMoney = Ui.CommitField(slot.StartingMoney, value => Set("starting_money", value),
                                           prefix + ".startingMoney", 70)
            .Tip("The money the slot's player starts with, a number from 0; empty: the lobby's Starting Cash");
        Children.Add(Ui.Row(new Border { Width = 96 }, factions, factionHidden, Ui.Text("Starts "), startPositions,
                            Ui.Text("  Teams "), teams, Ui.Text("  Money "), startingMoney));
    }
}
