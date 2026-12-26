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

/// The Slots section of the Map Properties dialog: the map's slot rules (map_slot_rules), its victory rule
/// (map_rules), the template of armies on triggers and one human, and what is wrong with them
/// (map_slot_rules_check). The core decides everything (map.slots.*, map.rules.set; one undo step each); Save refuses
/// rules the game cannot play (the same as macos/Views/MapSlotRulesSection.swift).
public sealed class MapSlotRulesSection : StackPanel
{
    private readonly EditorModel editor;
    private readonly StackPanel header, slots;
    private readonly TextBlock problem;
    private readonly Button add, template, clear;

    public MapSlotRulesSection(EditorModel editor)
    {
        this.editor = editor;
        Margin = new Thickness(0, 10, 0, 0);
        header = Ui.Row();
        Children.Add(header);
        slots = new StackPanel();
        Children.Add(new ScrollViewer { Content = slots, MaxHeight = 260, VerticalScrollBarVisibility = ScrollBarVisibility.Auto });
        problem = Ui.Text("", 11, Ui.ErrorBrush).Id("properties.slots.problem");
        problem.TextWrapping = TextWrapping.Wrap;
        Children.Add(problem);
        add = Ui.Button("Add Slot", () => editor.Send("map.slots.add"), "properties.slots.add");
        template = Ui.Button("Armies on Triggers + One Human", () => editor.Send(CommandText.Of("map.slots.template", "trigger_armies")),
                             "properties.slots.template")
            .Tip("Slot 0 a human without a start position, slots 1 and 2 computer armies the map's triggers drive, one per " +
                 "team; victory by the triggers. Needs two start positions");
        clear = Ui.Button("Clear", () => editor.Send("map.slots.clear"), "properties.slots.clear");
        Children.Add(Ui.Row(add, template, clear));
    }

    private string HelpOf(string term) => editor.EditorTerms.TryGetValue(term, out var found) ? found.Help : "";

    /// The store's rules again (the dialog calls it when the properties changed).
    public void Fill()
    {
        var slotRules = editor.MapProperties.SlotRules;
        header.Children.Clear();
        header.Children.Add(Ui.Text($"Slots: {slotRules.Slots.Count}", 13, null, FontWeights.SemiBold).Id("properties.slotCount"));
        header.Children.Add(Ui.HelpMark(HelpOf("slot_rules"), "properties.help.slot_rules"));
        header.Children.Add(Ui.Text("     Victory ", 12, Ui.Secondary));
        header.Children.Add(Ui.Choice<string>([("By the engine", "engine"), ("By the triggers", "triggers")], slotRules.Victory,
                                      value => editor.Send(CommandText.Of("map.rules.set", "victory", value)),
                                      "properties.victory", 150));
        header.Children.Add(Ui.HelpMark(HelpOf("victory"), "properties.help.victory"));
        slots.Children.Clear();
        if (slotRules.Slots.Count == 0)
            slots.Children.Add(Ui.Text("No slot rules: the lobby offers its usual slots", 12, Ui.Secondary).Id("properties.slots.none"));
        foreach (var slot in slotRules.Slots) slots.Children.Add(new MapSlotRuleRow(editor, slot));
        problem.Text = slotRules.Problem;
        problem.Visibility = slotRules.Problem.Length > 0 ? Visibility.Visible : Visibility.Collapsed;
        add.IsEnabled = slotRules.Slots.Count < 8;
        template.IsEnabled = editor.MapProperties.Name.StartPositions >= 2;
        clear.IsEnabled = !slotRules.IsEmpty;
    }
}
