using System.Windows;
using System.Windows.Controls;
using EndEditor.Core;

namespace EndEditor.Views;

/// The "Side" pop-up under the map: the core's side filter (view.side, map_editor.side_shown). It shows the objects
/// for one side and those for every side; the core hides the others, and they are neither drawn nor picked.
public sealed class MapSideFilter : StackPanel
{
    private readonly EditorModel editor;
    /// The side shown and the sides offered the pop-up was made for; made again when they change.
    private (string Shown, string Sides)? shows;

    public MapSideFilter(EditorModel editor)
    {
        this.editor = editor;
        Orientation = Orientation.Horizontal;
        Margin = new Thickness(8, 0, 0, 0);
    }

    /// All sides, then the sides offered; it shows the store's side_shown.
    public void Refresh()
    {
        var shown = editor.MapEditor.SideShown ?? "";
        var sides = editor.SideChoices();
        if (shown.Length > 0 && !sides.Contains(shown)) sides.Add(shown);
        var key = (shown, string.Join("\t", sides));
        if (shows == key) return;
        shows = key;
        var items = new List<(string, string)> { ("All sides", "") };
        items.AddRange(sides.Select(side => (side, side)));
        Children.Clear();
        Children.Add(Ui.Text("Side", 12));
        Children.Add(Ui.Choice(items, shown, side => editor.Send(CommandText.Of("view.side", side)), "map.sideShown", 110)
            .Tip("Show only the objects for one side (their For side) and the objects for every side"));
    }
}
