using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using EndEditor.Core;

namespace EndEditor.Views;

/// The "Side" pop-up under the map: the core's side filter (view.side, map_editor.side_shown). It shows the objects
/// for one side and those for every side; the core hides the others, and they are neither drawn nor picked.
public sealed class MapSideFilter : StackPanel
{
    /// One entry of the pop-up: what it reads and the side it sends ("" all sides).
    private sealed record SideItem(string Label, string Value)
    {
        public override string ToString() => Label;
    }

    private readonly EditorModel editor;
    private readonly ComboBox sideChoice;
    /// The sides the pop-up offers after "All sides".
    private List<string> sides = [];
    /// Set while Refresh changes the pop-up, so that its change is not sent back as the user's choice.
    private bool showing;

    /// What the pop-up shows changes with: the side shown (map_editor), another map, the objects' sides (an object's
    /// objectForSide is written to its map_objects row).
    private const Changes ShownBy = Changes.Editor | Changes.Map | Changes.MapObjects;

    public MapSideFilter(EditorModel editor)
    {
        this.editor = editor;
        Orientation = Orientation.Horizontal;
        Margin = new Thickness(8, 0, 0, 0);
        sideChoice = new ComboBox
        {
            Width = 110, Margin = new Thickness(2), VerticalAlignment = VerticalAlignment.Center,
            DisplayMemberPath = nameof(SideItem.Label), SelectedValuePath = nameof(SideItem.Value),
            ItemsSource = Items(sides), SelectedValue = "",
        };
        sideChoice.Id("map.sideShown").Tip("Show only the objects for one side (their For side) and the objects for every side");
        AutomationProperties.SetName(sideChoice, "map.sideShown");
        sideChoice.SelectionChanged += (_, _) =>
        {
            if (!showing && sideChoice.SelectedValue is string side && side != (editor.MapEditor.SideShown ?? ""))
                editor.Send(CommandText.Of("view.side", side));
        };
        Children.Add(Ui.Text("Side", 12));
        Children.Add(sideChoice);
    }

    /// Shows the store's side_shown, and offers the sides of the factions and of the map's objects (and the side
    /// shown, when none of them is it).
    public void Refresh(Changes changes)
    {
        if ((changes & ShownBy) == 0) return;
        var shown = editor.MapEditor.SideShown ?? "";
        var offered = editor.SideChoices();
        if (shown.Length > 0 && !offered.Contains(shown)) offered.Add(shown);
        showing = true;
        if (!offered.SequenceEqual(sides))
        {
            sides = offered;
            sideChoice.ItemsSource = Items(sides);
        }
        if (sideChoice.SelectedValue as string != shown) sideChoice.SelectedValue = shown;
        showing = false;
    }

    private static List<SideItem> Items(List<string> sides) =>
        [new SideItem("All sides", ""), .. sides.Select(side => new SideItem(side, side))];
}
