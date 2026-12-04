using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Media;
using EndEditor.Core;

namespace EndEditor.Views;

/// A polygon trigger of the list, as the UI check and screen readers see it (its name).
public sealed record PolygonTriggerEntry(MapPolygonTrigger Item)
{
    public override string ToString() => Item.Name.Length == 0 ? "(no name)" : Item.Name;
}

/// The open map's polygon triggers (the engine's PolygonTrigger: what scripts call a trigger area and END
/// triggers area("Name"), and the water areas and rivers), in the inspector column while the layer is
/// shown: a search field and the list (name, kind, points; purple when added or changed in this
/// session), and the selected one's name (Enter renames it), kind, the water and river flags (shown, not
/// changed), layer, id and points, Frame and Delete. Every engine term has a "?" with the core's help. The
/// core decides (polygon.* commands); the same as macos/PolygonTriggers.swift.
public sealed class PolygonTriggerPanel : StackPanel
{
    private static readonly Brush Purple = new SolidColorBrush(Color.FromRgb(0x9E, 0x52, 0xF2));
    private readonly EditorModel editor;
    private readonly Action<MapPolygonTrigger> frame;
    public readonly TextBox Search;
    public readonly ListBox List;
    private readonly TextBlock count, header;
    private readonly StackPanel help, detail;
    private bool filling;
    private long shownRevision = -2;
    private long? shownSelected = -2;
    private int shownPoint = -2;
    private int termCount = -1;
    private bool shownWaterOnly;

    public PolygonTriggerPanel(EditorModel editor, Action<MapPolygonTrigger> frame)
    {
        this.editor = editor;
        this.frame = frame;
        count = Ui.Text("", 12, Ui.Secondary).Id("polygons.count");
        help = new StackPanel { Orientation = Orientation.Horizontal };
        var title = new DockPanel();
        DockPanel.SetDock(count, Dock.Right);
        title.Children.Add(count);
        header = Ui.Header("Polygon triggers");
        title.Children.Add(Ui.Row(header, help));
        Children.Add(title);
        Search = new TextBox { Margin = new Thickness(0, 0, 0, 6) }.Id("polygons.search");
        AutomationProperties.SetName(Search, "Search polygon triggers");
        Search.TextChanged += (_, _) => FillList();
        Children.Add(Search);
        List = new ListBox { Height = 220 }.Id("polygons.list");
        List.ItemTemplate = (DataTemplate)System.Windows.Markup.XamlReader.Parse("""
            <DataTemplate xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation">
              <DockPanel Width="270">
                <TextBlock DockPanel.Dock="Right" Text="{Binding Item.Points.Count}" Foreground="#888" FontSize="11" Margin="6,0,0,0"/>
                <TextBlock DockPanel.Dock="Right" Text="{Binding Item.KindTitle}" Foreground="#888" FontSize="11"/>
                <TextBlock Text="{Binding}"/>
              </DockPanel>
            </DataTemplate>
            """);
        List.SelectionChanged += (_, _) =>
        {
            if (filling) return;
            var id = (List.SelectedItem as PolygonTriggerEntry)?.Item.Id;
            if (id != editor.PolygonTriggerEditor.Selected) editor.Send("polygon.select" + (id is { } chosen ? "\t" + chosen : ""));
        };
        List.MouseDoubleClick += (_, _) =>
        {
            if (List.SelectedItem is PolygonTriggerEntry entry) frame(entry.Item);
        };
        Children.Add(List);
        detail = new StackPanel { Margin = new Thickness(0, 6, 0, 0) };
        Children.Add(detail);
    }

    private Button HelpMark(string term) =>
        editor.PolygonTriggerTerms.TryGetValue(term, out var found) ? Ui.HelpMark(found.Help, "polygon.help." + term) : new Button { Visibility = Visibility.Collapsed };

    /// With only the water areas drawn (the water tool): those, else every polygon trigger.
    private bool WaterOnly => !editor.PolygonTriggerEditor.Visible && editor.PolygonTriggerEditor.WaterVisible;

    private List<MapPolygonTrigger> Listed => WaterOnly ? editor.MapScene.PolygonTriggers.Where(p => p.Water).ToList()
                                                        : editor.MapScene.PolygonTriggers;

    private void FillList()
    {
        var search = Search.Text.Trim();
        var listed = Listed;
        header.Text = WaterOnly ? "Water areas" : "Polygon triggers";
        var shown = listed
            .Where(p => search.Length == 0 || p.Name.Contains(search, StringComparison.OrdinalIgnoreCase))
            .Select(p => new PolygonTriggerEntry(p)).ToList();
        filling = true;
        List.ItemsSource = shown;
        List.SelectedItem = shown.FirstOrDefault(e => e.Item.Id == editor.PolygonTriggerEditor.Selected);
        filling = false;
        // Purple rows: the ListBox's item containers once they are made.
        List.UpdateLayout();
        foreach (var entry in shown)
        {
            if (List.ItemContainerGenerator.ContainerFromItem(entry) is ListBoxItem item)
            {
                item.Foreground = entry.Item.Changed ? Purple : SystemColors.ControlTextBrush;
                item.Id("polygons.row." + entry.Item.Id);
            }
        }
        count.Text = listed.Count.ToString(System.Globalization.CultureInfo.InvariantCulture);
    }

    public void Refresh(Changes changes)
    {
        if ((changes & (Changes.Polygons | Changes.Map)) == 0) return;
        if (termCount != editor.PolygonTriggerTerms.Count)
        {
            termCount = editor.PolygonTriggerTerms.Count;
            help.Children.Clear();
            help.Children.Add(HelpMark("polygon_trigger"));
        }
        var state = editor.PolygonTriggerEditor;
        var listChanged = shownRevision != editor.MapScene.PolygonRevision || changes.HasFlag(Changes.Map) || shownWaterOnly != WaterOnly;
        if (listChanged)
        {
            shownRevision = editor.MapScene.PolygonRevision;
            shownWaterOnly = WaterOnly;
            FillList();
        }
        else if (shownSelected != state.Selected)
        {
            filling = true;
            List.SelectedItem = (List.ItemsSource as List<PolygonTriggerEntry>)?.FirstOrDefault(e => e.Item.Id == state.Selected);
            filling = false;
        }
        if (listChanged || shownSelected != state.Selected || shownPoint != state.Point)
        {
            shownSelected = state.Selected;
            shownPoint = state.Point;
            BuildDetail();
        }
    }

    private void BuildDetail()
    {
        detail.Children.Clear();
        var state = editor.PolygonTriggerEditor;
        if (editor.MapScene.PolygonTriggers.FirstOrDefault(p => p.Id == state.Selected) is not { } polygon)
        {
            var text = Ui.Text("Select one in the list or click it on the map. The Polygon Trigger tool of the bar draws a new one: " +
                               "right-click its points, then its first point.", 11, Ui.Secondary);
            text.TextWrapping = TextWrapping.Wrap;
            detail.Children.Add(text);
            return;
        }
        var purple = polygon.Changed ? Purple : SystemColors.ControlTextBrush;
        var nameLabel = Ui.Text("Name", 12, purple);
        nameLabel.Width = 60;
        var name = Ui.CommitField(polygon.Name, text => editor.Send(CommandText.Of("polygon.rename", $"{polygon.Id}", text)), "polygons.name", 200);
        detail.Children.Add(Ui.Row(nameLabel, name));
        detail.Children.Add(Ui.Row(Ui.Text("Kind", 12), new Border { Width = 6 }, Ui.Text(polygon.KindTitle, 12, Ui.Secondary).Id("polygons.kind"),
                                   HelpMark(polygon.Kind)));
        var water = new CheckBox { Content = "Water", IsChecked = polygon.Water, IsEnabled = false, Margin = new Thickness(0, 2, 2, 2) }
            .Id("polygons.water");
        var river = new CheckBox { Content = "River", IsChecked = polygon.River, IsEnabled = false, Margin = new Thickness(10, 2, 2, 2) }
            .Id("polygons.river");
        detail.Children.Add(Ui.Row(water, HelpMark("water"), river, HelpMark("river")));
        if (polygon.River)
        {
            detail.Children.Add(Ui.Row(Ui.Text($"River start: point {polygon.RiverStart}", 12, Ui.Secondary), HelpMark("river_start")));
        }
        else if (polygon.Water)
        {
            // The water's height on every point (water.height); Enter sets it.
            var heightLabel = Ui.Text("Height", 12, purple);
            heightLabel.Width = 60;
            var height = Ui.CommitField((polygon.Points.Count > 0 ? polygon.Points[0].Z : 0).ToString("0", System.Globalization.CultureInfo.InvariantCulture),
                                        text => editor.Send(CommandText.Of("water.height", polygon.Name, text)), "polygons.waterHeight", 70);
            detail.Children.Add(Ui.Row(heightLabel, height, HelpMark("water_height")));
        }
        detail.Children.Add(Ui.Row(Ui.Text("Layer: " + (polygon.Layer.Length == 0 ? "none" : polygon.Layer), 12, Ui.Secondary), HelpMark("layer"),
                                   new Border { Width = 14 }, Ui.Text($"Id {polygon.Id}", 12, Ui.Secondary).Id("polygons.id"), HelpMark("id")));
        detail.Children.Add(Ui.Text(polygon.Added ? "Added in this session" : polygon.Changed ? "Changed in this session" : "As the map has it",
                                    11, polygon.Changed ? Purple : Ui.Secondary));
        detail.Children.Add(Ui.Text("Points (x, y, height)", 11, purple));
        var points = new ListBox { MaxHeight = 160 }.Id("polygons.points");
        for (int i = 0; i < polygon.Points.Count; ++i)
        {
            var p = polygon.Points[i];
            points.Items.Add(new ListBoxItem
            {
                Content = $"{i}:  {p.X:0}, {p.Y:0}, {p.Z:0}", FontSize = 11, Tag = i,
                Foreground = i == state.Point ? SystemColors.HighlightBrush : SystemColors.ControlTextBrush,
            });
        }
        points.SelectedIndex = state.Point;
        points.SelectionChanged += (_, _) =>
        {
            if (points.SelectedItem is ListBoxItem { Tag: int index } && index != editor.PolygonTriggerEditor.Point)
                editor.Send($"polygon.select\t{polygon.Id}\t{index}");
        };
        detail.Children.Add(points);
        var hint = Ui.Text("On the map: drag a point to move it, drag an edge to add a point there, drag inside to move it all; " +
                           "Delete removes the point clicked last, else the polygon trigger.", 10, Ui.Tertiary);
        hint.TextWrapping = TextWrapping.Wrap;
        detail.Children.Add(hint);
        var buttons = new DockPanel { Margin = new Thickness(0, 6, 0, 0) };
        var delete = Ui.Button("Delete", () => editor.Send($"polygon.delete\t{polygon.Id}"), "polygons.delete");
        DockPanel.SetDock(delete, Dock.Right);
        buttons.Children.Add(delete);
        buttons.Children.Add(Ui.Row(Ui.Button("Frame", () => frame(polygon), "polygons.frame")));
        detail.Children.Add(buttons);
    }
}
