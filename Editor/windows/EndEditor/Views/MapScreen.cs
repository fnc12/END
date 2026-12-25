using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Media;
using EndEditor.Core;

namespace EndEditor.Views;

/// A map of the list, as the UI check and screen readers see it (its name).
public sealed record MapEntry(MapListItem Item)
{
    public override string ToString() => Item.Name;
}

/// An object template of the picker.
public sealed record TemplateEntry(ObjectItem Item)
{
    public override string ToString() => Item.Name;
}

/// The Maps mode: the map list with search on the left; the map with its placement bar, display
/// toggles and the selection's inspector on the right.
public sealed class MapScreen : Grid
{
    private readonly EditorModel editor;
    public readonly MapView View;
    public readonly TextBox Search;
    public readonly ListBox List;
    private readonly TextBlock overlay, loadingText, endMapsNote;
    private readonly ProgressBar loadingProgress;
    private readonly Border viewFrame;
    public readonly PlacementBar Bar;
    public readonly Inspector Inspector;
    /// The polygon triggers' list and the selected one, in the inspector's column while no object is
    /// selected and the layer is shown (or one is selected).
    public readonly PolygonTriggerPanel Polygons;
    private readonly ScrollViewer inspectorScroll;
    private readonly CheckBox showPolygons, showPassability;
    private readonly StackPanel polygonsHelp, passabilityHelp;
    /// The core's side filter (view.side): its pop-up, made again when the side shown or the sides offered change.
    private readonly StackPanel sideFilter = new() { Orientation = Orientation.Horizontal };
    private (string Shown, string Sides)? sideFilterShows;
    private bool showingPolygons, showingPassability;
    private int polygonTermCount = -1;
    private Dictionary<string, EditorTerm>? passabilityTerms;
    private readonly ColumnDefinition inspectorColumn;
    private readonly ProgressBar modelProgress;
    private readonly TextBlock modelText, mapMessage;
    /// The map itself or its scripts (read-only), like the macOS client's segments.
    public readonly StackPanel Pane;
    public readonly ScriptsPanel Scripts;
    public readonly TriggersPanel Triggers;
    private readonly TextBlock paneNote;
    private readonly UIElement hint, toggles;
    private string pane = "map";

    public MapScreen(EditorModel editor, MainWindow window)
    {
        this.editor = editor;
        ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(260), MinWidth = 180 });
        ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
        inspectorColumn = new ColumnDefinition { Width = new GridLength(0) };
        ColumnDefinitions.Add(inspectorColumn);

        // The map list.
        var left = new DockPanel { Margin = new Thickness(6) };
        Search = new TextBox { Margin = new Thickness(0, 0, 0, 6) }.Id("maps.search");
        AutomationProperties.SetName(Search, "Map name");
        Search.TextChanged += (_, _) => FillList();
        DockPanel.SetDock(Search, Dock.Top);
        left.Children.Add(Search);
        // Why END's official maps are missing (no END next to the editor, no EndMaps.big next to the game Play starts).
        endMapsNote = new TextBlock { TextWrapping = TextWrapping.Wrap, FontSize = 11, Foreground = Brushes.DarkOrange,
                                      Margin = new Thickness(0, 0, 0, 6), Visibility = Visibility.Collapsed }.Id("maps.endMapsNote");
        DockPanel.SetDock(endMapsNote, Dock.Top);
        left.Children.Add(endMapsNote);
        List = new ListBox().Id("maps.list");
        VirtualizingPanel.SetIsVirtualizing(List, true);
        List.ItemTemplate = (DataTemplate)System.Windows.Markup.XamlReader.Parse("""
            <DataTemplate xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation">
              <StackPanel Margin="0,2,0,2">
                <TextBlock Text="{Binding Item.Name}"/>
                <TextBlock Text="{Binding Item.Source}" FontSize="10" Foreground="#888" TextTrimming="CharacterEllipsis"/>
              </StackPanel>
            </DataTemplate>
            """);
        List.SelectionChanged += (_, _) =>
        {
            if (!filling && List.SelectedItem is MapEntry entry) editor.OpenMap(entry.Item.Path);
        };
        left.Children.Add(List);
        Children.Add(left);
        var splitter = new GridSplitter { Width = 4, HorizontalAlignment = HorizontalAlignment.Stretch, Background = Brushes.Transparent };
        SetColumn(splitter, 1);
        Children.Add(splitter);

        // The map.
        var center = new DockPanel();
        SetColumn(center, 2);
        var hintText = Ui.Text("Drag to pan, Alt-drag to turn, the wheel zooms at the cursor, click to select, Shift-click or Shift-drag to add. " +
                           "Right-click places, drag the selection to move it, [ ] turn it, Delete removes it, " +
                           "Ctrl+C Ctrl+V Ctrl+D copy, paste, duplicate, Ctrl+Z undoes. \"Start N\" marks start positions", 10, Ui.Tertiary);
        hintText.Margin = new Thickness(10, 0, 10, 4);
        hint = hintText;
        Pane = Ui.Segments([("Map", "map"), ("Triggers", "triggers"), ("Legacy scripts", "scripts")], "map", SetPane, "map.pane");
        paneNote = Ui.Text("", 11, Ui.Secondary);
        paneNote.Margin = new Thickness(8, 0, 0, 0);
        var paneRow = Ui.Row(Pane, paneNote);
        paneRow.Margin = new Thickness(10, 4, 10, 2);
        DockPanel.SetDock(paneRow, Dock.Top);
        center.Children.Add(paneRow);
        DockPanel.SetDock(hintText, Dock.Bottom);
        center.Children.Add(hintText);
        var togglePanel = new DockPanel { Margin = new Thickness(10, 4, 10, 4) };
        toggles = togglePanel;
        var showModels = Ui.Check("Models", true, on => { View!.Renderer.ShowModels = on; }, "map.showModels");
        var showMarkers = Ui.Check("Markers", true, on => { View!.Renderer.ShowMarkers = on; }, "map.showMarkers")
            .Tip("Waypoints and their links, roads, sounds and objects whose model is missing");
        var showWater = Ui.Check("Water", true, on => { View!.Renderer.ShowWater = on; }, "map.showWater");
        // The layer is the core's (polygon.show): the box shows what the store says.
        showPolygons = Ui.Check("Polygon triggers", false, on =>
        {
            if (!showingPolygons && on != editor.PolygonTriggerEditor.Shown) editor.Send("polygon.show\t" + (on ? "1" : "0"));
        }, "map.showPolygons");
        polygonsHelp = new StackPanel { Orientation = Orientation.Horizontal };
        // The passability overlay is the core's too (terrain.passability_overlay, WorldBuilder's View > Show Impassable
        // Areas): the box shows the store's passability_shown; the overlay is drawn while the Passability brush is
        // the tool whatever the box says.
        showPassability = Ui.Check("Passability", false, on =>
        {
            if (!showingPassability && on != editor.MapEditor.PassabilityShown)
                editor.Send("terrain.passability_overlay\t" + (on ? "1" : "0"));
        }, "map.showPassability").Tip("The impassable cells in red: what the game's pathfinder reads");
        passabilityHelp = new StackPanel { Orientation = Orientation.Horizontal };
        var checks = Ui.Row(showModels, showMarkers, showWater, showPassability, passabilityHelp, showPolygons, polygonsHelp,
                            sideFilter);
        DockPanel.SetDock(checks, Dock.Left);
        togglePanel.Children.Add(checks);
        modelProgress = new ProgressBar { Width = 100, Height = 10, Margin = new Thickness(8, 0, 4, 0), Visibility = Visibility.Collapsed };
        modelText = Ui.Text("", 11);
        mapMessage = Ui.Text("", 11, Ui.Secondary).Id("map.message");
        // The status takes what the checkboxes leave: on a small window the map's message is cut (its full text in
        // the tooltip) instead of running over the checkboxes and their "?".
        mapMessage.TextTrimming = TextTrimming.CharacterEllipsis;
        mapMessage.TextAlignment = TextAlignment.Right;
        mapMessage.Margin = new Thickness(8, 0, 0, 0);
        var status = new DockPanel { LastChildFill = true, ClipToBounds = true, VerticalAlignment = VerticalAlignment.Center };
        DockPanel.SetDock(modelProgress, Dock.Left);
        DockPanel.SetDock(modelText, Dock.Left);
        status.Children.Add(modelProgress);
        status.Children.Add(modelText);
        status.Children.Add(mapMessage);
        togglePanel.Children.Add(status);
        DockPanel.SetDock(togglePanel, Dock.Bottom);
        center.Children.Add(togglePanel);
        Bar = new PlacementBar(editor, window);
        DockPanel.SetDock(Bar, Dock.Bottom);
        center.Children.Add(Bar);
        var stack = new Grid();
        View = new MapView(editor);
        View.Host.MouseDownAt += (_, _, _) => Bar.Pressed(null);
        viewFrame = new Border { Child = View, Background = new SolidColorBrush(Color.FromRgb(31, 33, 38)) };
        stack.Children.Add(viewFrame);
        // What takes the view's place: "Choose a map", an error, or the map being opened with its
        // progress (the UI stays usable meanwhile: another map can be chosen, the newest one wins).
        overlay = Ui.Text("Choose a map", 13, Ui.Secondary);
        overlay.HorizontalAlignment = HorizontalAlignment.Center;
        overlay.Id("map.state");
        loadingProgress = new ProgressBar { Width = 260, Height = 8, Minimum = 0, Maximum = 1, Margin = new Thickness(0, 8, 0, 6),
                                            Visibility = Visibility.Collapsed }.Id("map.progress");
        loadingText = Ui.Text("", 11, Ui.Secondary);
        loadingText.HorizontalAlignment = HorizontalAlignment.Center;
        var overlayPanel = new StackPanel { HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center };
        overlayPanel.Children.Add(overlay);
        overlayPanel.Children.Add(loadingProgress);
        overlayPanel.Children.Add(loadingText);
        stack.Children.Add(overlayPanel);
        // The scripts take the view's place (the map view is a window of its own: nothing shows over it).
        Scripts = new ScriptsPanel(editor) { Visibility = Visibility.Collapsed };
        stack.Children.Add(Scripts);
        Triggers = new TriggersPanel(editor, window) { Visibility = Visibility.Collapsed };
        stack.Children.Add(Triggers);
        center.Children.Add(stack);
        Children.Add(center);

        Inspector = new Inspector(editor);
        Polygons = new PolygonTriggerPanel(editor, polygon => View.Renderer.Camera.Frame(polygon, editor.MapScene));
        inspectorScroll = new ScrollViewer { Content = Inspector, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Padding = new Thickness(10) };
        var inspectorBorder = new Border { Child = inspectorScroll, BorderBrush = Ui.BorderBrush, BorderThickness = new Thickness(1, 0, 0, 0) };
        SetColumn(inspectorBorder, 3);
        Children.Add(inspectorBorder);
    }

    private void FillList()
    {
        var search = Search.Text.Trim();
        var selected = (List.SelectedItem as MapEntry)?.Item.Path;
        endMapsNote.Text = editor.Status.EndMapsNote;
        endMapsNote.Visibility = editor.Status.EndMapsNote.Length > 0 ? Visibility.Visible : Visibility.Collapsed;
        var shown = editor.Maps.Where(m => search.Length == 0 || m.Name.Contains(search, StringComparison.OrdinalIgnoreCase))
            .Select(m => new MapEntry(m)).ToList();
        // The open map stays selected without opening it again.
        filling = true;
        List.ItemsSource = shown;
        List.SelectedItem = shown.FirstOrDefault(e => e.Item.Path == selected);
        filling = false;
    }

    private bool filling;

    private void SetPane(string value)
    {
        pane = value;
        Ui.Select(Pane, value);
        ShowPane();
    }

    private void ShowPane()
    {
        var ready = editor.MapState == "ready";
        var scripts = pane == "scripts";
        var triggers = pane == "triggers";
        viewFrame.Visibility = ready && pane == "map" ? Visibility.Visible : Visibility.Hidden;
        Scripts.Visibility = ready && scripts ? Visibility.Visible : Visibility.Collapsed;
        Triggers.Visibility = ready && triggers ? Visibility.Visible : Visibility.Collapsed;
        var mapOnly = pane == "map" ? Visibility.Visible : Visibility.Collapsed;
        Bar.Visibility = mapOnly;
        toggles.Visibility = mapOnly;
        hint.Visibility = mapOnly;
        paneNote.Text = scripts && ready ? $"scripts: {editor.MapScripts.Nodes.Count(n => !n.IsGroup)}, read-only" : "";
        var polygons = editor.MapSelection.Count == 0 &&
                       (editor.PolygonTriggerEditor.Visible || editor.PolygonTriggerEditor.WaterVisible ||
                        editor.PolygonTriggerEditor.Selected != null) && ready;
        object content = polygons ? Polygons : Inspector;
        if (!ReferenceEquals(inspectorScroll.Content, content)) inspectorScroll.Content = content;
        inspectorColumn.Width = pane == "map" && (editor.MapSelection.Count > 0 || polygons) ? new GridLength(340) : new GridLength(0);
    }

    /// The side filter's pop-up: All sides, then the sides offered; it shows the store's side_shown.
    private void RefreshSideFilter()
    {
        var shown = editor.MapEditor.SideShown ?? "";
        var sides = editor.SideChoices();
        if (shown.Length > 0 && !sides.Contains(shown)) sides.Add(shown);
        var key = (shown, string.Join("\t", sides));
        if (sideFilterShows == key) return;
        sideFilterShows = key;
        var items = new List<(string, string)> { ("All sides", "") };
        items.AddRange(sides.Select(side => (side, side)));
        sideFilter.Children.Clear();
        sideFilter.Children.Add(Ui.Text("Side", 12));
        sideFilter.Children.Add(Ui.Choice(items, shown, side => editor.Send(CommandText.Of("view.side", side)), "map.sideShown", 110)
            .Tip("Show only the objects for one side (their For side) and the objects for every side"));
        sideFilter.Margin = new Thickness(8, 0, 0, 0);
    }

    public void Refresh(Changes changes)
    {
        if (changes.HasFlag(Changes.Maps)) FillList();
        View.Refresh(changes);
        if ((changes & (Changes.Map | Changes.MapModels | Changes.MapEdit)) != 0)
        {
            var state = editor.MapState;
            // The map view is a window of its own: text over it would not show (airspace), so it
            // takes the view's place while there is nothing to draw.
            overlay.Text = state switch
            {
                "loading" => $"Opening {editor.MapLoadingName}…",
                "error" => editor.MapMessage,
                "idle" => "Choose a map",
                _ => "",
            };
            overlay.Visibility = state == "ready" ? Visibility.Collapsed : Visibility.Visible;
            var opening = state == "loading";
            loadingProgress.Visibility = opening ? Visibility.Visible : Visibility.Collapsed;
            loadingProgress.Value = Math.Clamp(editor.MapProgress, 0, 1);
            loadingText.Text = opening ? editor.MapMessage : "";
            loadingText.Visibility = loadingProgress.Visibility;
            ShowPane();
            var loading = editor.MapModelCount > 0 && editor.MapModelsLoaded < editor.MapModelCount;
            modelProgress.Visibility = loading ? Visibility.Visible : Visibility.Collapsed;
            modelProgress.Maximum = Math.Max(editor.MapModelCount, 1);
            modelProgress.Value = editor.MapModelsLoaded;
            modelText.Text = loading ? $"Models {editor.MapModelsLoaded}/{editor.MapModelCount}" : "";
            mapMessage.Text = editor.MapMessage;
            mapMessage.ToolTip = editor.MapWarnings.Count > 0 ? string.Join("\n", editor.MapWarnings)
                : editor.MapMessage.Length > 0 ? editor.MapMessage : null;
        }
        Bar.Refresh(changes);
        Scripts.Refresh(changes);
        if (changes.HasFlag(Changes.Triggers) || changes.HasFlag(Changes.Map)) Triggers.Refresh();
        if ((changes & (Changes.Selection | Changes.MapObjects | Changes.Map | Changes.MapModels | Changes.MapEdit)) != 0)
        {
            ShowPane();
            Inspector.Refresh(changes);
        }
        if ((changes & (Changes.Editor | Changes.Map | Changes.MapObjects)) != 0) RefreshSideFilter();
        if ((changes & (Changes.Editor | Changes.Map | Changes.Properties)) != 0)
        {
            showingPassability = true;
            showPassability.IsChecked = editor.MapEditor.PassabilityShown;
            showingPassability = false;
            if (!ReferenceEquals(passabilityTerms, editor.EditorTerms))
            {
                passabilityTerms = editor.EditorTerms;
                passabilityHelp.Children.Clear();
                if (editor.EditorTerms.TryGetValue("terrain/passability_overlay", out var term))
                    passabilityHelp.Children.Add(Ui.HelpMark(term.Help, "map.help.passabilityOverlay"));
            }
        }
        if ((changes & (Changes.Polygons | Changes.Map)) != 0)
        {
            showingPolygons = true;
            showPolygons.IsChecked = editor.PolygonTriggerEditor.Shown;
            showingPolygons = false;
            if (polygonTermCount != editor.PolygonTriggerTerms.Count)
            {
                polygonTermCount = editor.PolygonTriggerTerms.Count;
                polygonsHelp.Children.Clear();
                if (editor.PolygonTriggerTerms.TryGetValue("polygon_trigger", out var term))
                    polygonsHelp.Children.Add(Ui.HelpMark(term.Help, "polygon.help.layer"));
            }
            ShowPane();
            Polygons.Refresh(changes);
        }
    }
}

/// The placement tool (object, waypoint, road, bridge, polygon trigger, water, heights, textures) with what it places;
/// undo, redo, save and the core's note. Two rows like the macOS bar: the tools with the actions and
/// the note (PlacementToolRow: the actions wrap under the tools when both do not fit), then the tool's
/// options on a row of their own, so a tool's fields keep their width next to the inspector column on
/// a small window too.
public sealed class PlacementBar : StackPanel
{
    private readonly EditorModel editor;
    private readonly WrapPanel tools;
    /// The tool's options, laid out left to right in the order they are added: the controls first,
    /// then a hint (Hint) that takes what is left of the row and is cut with an ellipsis.
    private readonly DockPanel toolOptions;
    private readonly Button undo, redo;
    private readonly TextBlock edited, note;
    public readonly Popup Picker;
    private readonly TextBox pickerSearch;
    private readonly ListBox pickerList;
    private string shownTool = "";
    private Button? templateButton;
    /// The texture tools' palette and the button that opens it (Views/TexturePalette.cs).
    public readonly TexturePalette Palette;
    private Button? textureButton;

    public PlacementBar(EditorModel editor, MainWindow window)
    {
        this.editor = editor;
        Margin = new Thickness(10, 6, 10, 0);
        tools = Ui.WrappingSegments([("Object", "object"), ("Waypoint", "waypoint"), ("Road", "road"), ("Bridge", "bridge"),
                             ("Polygon Trigger", "polygon"), ("Water", "water"), ("Heights", "heights"), ("Textures", "textures")],
                            "object",
                            tool => editor.Send(tool switch
                            {
                                "water" => "terrain.tool\twater",
                                "heights" => "terrain.tool\t" + editor.LastHeightTool,
                                "textures" => "terrain.tool\t" + editor.LastTextureTool,
                                _ => "placement." + tool,
                            }), "placement.tool");
        tools.ToolTip = "What a right click on the map places";
        undo = Ui.Button("↶ Undo", () => editor.Send("map.undo"), "placement.undo").Tip("Undo (Ctrl+Z)");
        redo = Ui.Button("↷ Redo", () => editor.Send("map.redo"), "placement.redo").Tip("Redo (Ctrl+Y)");
        var saveAs = Ui.Button("Save As…", window.SaveMapAs, "placement.saveAs").Tip("Save the map with its edits and preview (Ctrl+Shift+S)");
        edited = Ui.Text("Edited", 11, Ui.Warning);
        var actions = Ui.Row(undo, redo, saveAs, edited);
        // The note takes what the tools and the actions leave on their line; its tooltip has all of it.
        note = Ui.Text("", 11, Ui.Secondary).Id("placement.note");
        note.Margin = new Thickness(10, 0, 6, 0);
        note.HorizontalAlignment = HorizontalAlignment.Right;
        Children.Add(new PlacementToolRow(tools, note, actions));
        toolOptions = new DockPanel { LastChildFill = false, Margin = new Thickness(0, 2, 0, 0) };
        Children.Add(toolOptions);

        // The object picker: a searchable list of the templates, opened when the store says so.
        pickerSearch = new TextBox { Margin = new Thickness(0, 0, 0, 6) }.Id("picker.search");
        AutomationProperties.SetName(pickerSearch, "Name or side");
        pickerSearch.TextChanged += (_, _) => FillPicker();
        pickerList = new ListBox { Width = 340, Height = 420 }.Id("picker.list");
        pickerList.ItemTemplate = (DataTemplate)System.Windows.Markup.XamlReader.Parse("""
            <DataTemplate xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation">
              <DockPanel Width="300">
                <TextBlock DockPanel.Dock="Right" Text="{Binding Item.Side}" Foreground="#888" FontSize="11"/>
                <TextBlock Text="{Binding Item.Name}"/>
              </DockPanel>
            </DataTemplate>
            """);
        pickerList.SelectionChanged += (_, _) =>
        {
            if (pickerList.SelectedItem is TemplateEntry entry)
            {
                editor.Send(CommandText.Of("placement.template", entry.Item.Name));
                pickerList.SelectedItem = null;
            }
        };
        var pickerPanel = new DockPanel { Margin = new Thickness(8) };
        DockPanel.SetDock(pickerSearch, Dock.Top);
        pickerPanel.Children.Add(pickerSearch);
        pickerPanel.Children.Add(pickerList);
        Picker = new Popup
        {
            Child = new Border { Child = pickerPanel, Background = Ui.WindowBrush, BorderBrush = Ui.BorderBrush, BorderThickness = new Thickness(1) },
            // Open while the store says so: a right click opens it while the mouse button is still
            // down, which would close a pop-up that closes itself on clicks outside it. A click
            // elsewhere (MainWindow, MapView) or Esc cancels it, like the macOS popover.
            StaysOpen = true, Placement = PlacementMode.Top, PlacementTarget = this, AllowsTransparency = false,
        };
        Picker.KeyDown += (_, e) =>
        {
            if (e.Key == Key.Escape) editor.Send("placement.cancel");
        };
        Palette = new TexturePalette(editor);
        Refresh(Changes.Editor | Changes.MapEdit);
    }

    private void FillPicker()
    {
        var search = pickerSearch.Text.Trim();
        pickerList.ItemsSource = editor.Objects
            .Where(o => search.Length == 0 || o.Name.Contains(search, StringComparison.OrdinalIgnoreCase) ||
                        o.Side.Contains(search, StringComparison.OrdinalIgnoreCase))
            .Select(o => new TemplateEntry(o)).ToList();
    }

    /// How many times the tool's options were built (a rebuild closes their open "?").
    public int OptionBuilds { get; private set; }

    private void BuildToolOptions(MapEditorState state)
    {
        ++OptionBuilds;
        toolOptions.Children.Clear();
        templateButton = null;
        textureButton = null;
        switch (state.Tool)
        {
            case "object":
                templateButton = Ui.Button(state.TemplateName.Length == 0 ? "Choose an object…" : state.TemplateName,
                                           () => editor.Send("placement.pick"), "placement.template");
                toolOptions.Children.Add(templateButton);
                toolOptions.Children.Add(Ui.Text("Owner", 12, Ui.Secondary));
                toolOptions.Children.Add(Ui.Choice(editor.MapPlayers.Select(p => (p.Label, p.Team)), state.Team,
                                                   team => editor.Send(CommandText.Of("placement.owner", team)), "placement.owner", 180)
                                             .Tip("Placed objects belong to this player's default team"));
                toolOptions.Children.Add(Ui.Button("−", () => editor.Send("placement.angle\t" + EditorModel.Number(state.Angle - 15)),
                                                   "placement.angle.down"));
                toolOptions.Children.Add(Ui.Text($"{state.Angle:0}°").Id("placement.angle"));
                toolOptions.Children.Add(Ui.Button("+", () => editor.Send("placement.angle\t" + EditorModel.Number(state.Angle + 15)),
                                                   "placement.angle.up"));
                break;
            case "road":
            case "bridge":
                var bridge = state.Tool == "bridge";
                toolOptions.Children.Add(Ui.Choice(editor.RoadTypes.Where(t => t.Bridge == bridge).Select(t => (t.Name, t.Name)), state.RoadType,
                                                   type => editor.Send(CommandText.Of(bridge ? "placement.bridge" : "placement.road", type)),
                                                   "placement.road", 240));
                toolOptions.Children.Add(Hint(state.RoadStart == null ? "Right-click the start, then the end" : "Right-click the end, Esc cancels"));
                break;
            case "polygon":
                var draft = editor.PolygonTriggerEditor.Draft.Count;
                if (editor.PolygonTriggerTerms.TryGetValue("polygon_trigger", out var term))
                    toolOptions.Children.Add(Ui.HelpMark(term.Help, "polygon.help.tool"));
                var close = Ui.Button("Close", () => editor.Send("polygon.close"), "placement.polygonClose");
                close.IsEnabled = draft >= 3;
                toolOptions.Children.Add(close);
                toolOptions.Children.Add(Hint(draft == 0 ? "Right-click the points of a new polygon trigger"
                                                  : $"{draft} points: right-click the next, or the first one (Enter) to close it; Esc cancels")
                                             .Id("placement.polygonDraft"));
                break;
            case "water":
                var water = editor.PolygonTriggerEditor;
                if (editor.PolygonTriggerTerms.TryGetValue("water_tool", out var waterTerm))
                    toolOptions.Children.Add(Ui.HelpMark(waterTerm.Help, "water.help.tool"));
                toolOptions.Children.Add(Ui.Segments([("Area", "area"), ("Fill", "fill")], water.WaterMode,
                                                     mode => editor.Send("water.mode\t" + mode), "water.mode"));
                if (water.WaterMode == "fill" && editor.PolygonTriggerTerms.TryGetValue("water_fill", out var fillTerm))
                    toolOptions.Children.Add(Ui.HelpMark(fillTerm.Help, "water.help.fill"));
                var heightLabel = Ui.Text("Height", 12, Ui.Secondary);
                heightLabel.Margin = new Thickness(8, 0, 2, 0);
                toolOptions.Children.Add(heightLabel);
                toolOptions.Children.Add(Ui.CommitField(water.WaterHeight.ToString(System.Globalization.CultureInfo.InvariantCulture),
                                                        text => editor.Send(CommandText.Of("water.tool_height", text)), "water.height", 70));
                if (editor.PolygonTriggerTerms.TryGetValue("water_height", out var heightTerm))
                    toolOptions.Children.Add(Ui.HelpMark(heightTerm.Help, "water.help.height"));
                if (water.WaterMode == "fill")
                {
                    toolOptions.Children.Add(Hint("Right-click ground under that height: the water area is traced where the water meets it"));
                }
                else
                {
                    var waterDraft = water.Draft.Count;
                    var closeWater = Ui.Button("Close", () => editor.Send("polygon.close"), "water.close");
                    closeWater.IsEnabled = waterDraft >= 3;
                    toolOptions.Children.Add(closeWater);
                    toolOptions.Children.Add(Hint(waterDraft == 0 ? "Right-click the points of a new water area"
                                                      : $"{waterDraft} points: right-click the next, or the first one (Enter) to close it; Esc cancels")
                                                 .Id("water.draft"));
                }
                break;
            case "raise" or "lower" or "plateau" or "smooth" or "ramp":
                BuildHeightToolOptions(state);
                break;
            case "paint" or "fill" or "eyedropper" or "blend" or "cliff_texture" or "passability":
                BuildTextureToolOptions(state);
                break;
            default:
                toolOptions.Children.Add(Hint("Right-click places a waypoint linked from the selected one; right-click a waypoint to link it"));
                break;
        }
        builtDraft = editor.PolygonTriggerEditor.Draft.Count;
        builtWater = (editor.PolygonTriggerEditor.WaterMode, editor.PolygonTriggerEditor.WaterHeight);
        if (textureButton != null) Palette.Popup.PlacementTarget = textureButton;
        else Palette.Close();
    }

    /// The height tools' options: which tool (Raise, Lower, Plateau, Smooth, Ramp: WorldBuilder's mound, dig, brush,
    /// feather and ramp tools), the brush (round or square, width and feather in world units) and the tool's own
    /// setting, each with the core's "?" (editor_terms, subject "terrain"). Every change is a terrain.* command;
    /// the core keeps the settings (map_editor) and rounds them like WorldBuilder.
    private void BuildHeightToolOptions(MapEditorState state)
    {
        var heights = state.HeightSettings;
        static string Number(double value) => value.ToString("0.###", System.Globalization.CultureInfo.InvariantCulture);
        void Help(string term, string id)
        {
            if (editor.EditorTerms.TryGetValue(term, out var editorTerm)) toolOptions.Children.Add(Ui.HelpMark(editorTerm.Help, id));
        }
        void Label(string text)
        {
            var label = Ui.Text(text, 12, Ui.Secondary);
            label.Margin = new Thickness(8, 0, 2, 0);
            toolOptions.Children.Add(label);
        }
        void Field(string value, Action<string> commit, string id, double width) =>
            toolOptions.Children.Add(Ui.CommitField(value, commit, id, width));
        toolOptions.Children.Add(Ui.Segments([("Raise", "raise"), ("Lower", "lower"), ("Plateau", "plateau"), ("Smooth", "smooth"),
                                              ("Ramp", "ramp")], state.Tool, tool => editor.Send("terrain.tool\t" + tool),
                                             "heights.tool"));
        Help(state.Tool, "heights.help.tool");
        if (state.Tool == "ramp")
        {
            Label("Width");
            Field(Number(heights.RampWidth), text => editor.Send(CommandText.Of("terrain.ramp_width", text)), "heights.rampWidth", 55);
            Help("ramp_width", "heights.help.rampWidth");
        }
        else
        {
            toolOptions.Children.Add(Ui.Segments([("Round", "round"), ("Square", "square")], heights.BrushShape,
                                                 shape => editor.Send($"terrain.brush\t{shape}\t{Number(heights.BrushWidth)}\t{Number(heights.BrushFeather)}"),
                                                 "heights.brushShape"));
            Label("Width");
            Field(Number(heights.BrushWidth),
                  text => editor.Send($"terrain.brush\t{heights.BrushShape}\t{text.Trim()}\t{Number(heights.BrushFeather)}"), "heights.width", 50);
            Help("brush", "heights.help.brush");
            Label("Feather");
            Field(Number(heights.BrushFeather),
                  text => editor.Send($"terrain.brush\t{heights.BrushShape}\t{Number(heights.BrushWidth)}\t{text.Trim()}"), "heights.feather", 50);
            Help("feather", "heights.help.feather");
            switch (state.Tool)
            {
                case "raise" or "lower":
                    Label("Strength");
                    Field(Number(heights.Strength), text => editor.Send(CommandText.Of("terrain.strength", text)), "heights.strength", 60);
                    Help("strength", "heights.help.strength");
                    break;
                case "plateau":
                    Label("Height");
                    Field(Number(heights.Target), text => editor.Send(CommandText.Of("terrain.target", text)), "heights.target", 65);
                    Help("target", "heights.help.target");
                    break;
                default:
                    Label("Rate");
                    Field(heights.SmoothRate.ToString(System.Globalization.CultureInfo.InvariantCulture),
                          text => editor.Send($"terrain.smoothing\t{text.Trim()}\t{heights.SmoothRadius}"), "heights.rate", 40);
                    Label("Radius");
                    Field(heights.SmoothRadius.ToString(System.Globalization.CultureInfo.InvariantCulture),
                          text => editor.Send($"terrain.smoothing\t{heights.SmoothRate}\t{text.Trim()}"), "heights.radius", 40);
                    Help("smoothing", "heights.help.smoothing");
                    break;
            }
        }
        Help("passability", "heights.help.passability");
        toolOptions.Children.Add(Hint(state.Tool == "ramp" ? "Press at one end of the ramp, release at the other"
                                          : "Press and drag on the ground; the whole stroke is one undo step"));
    }

    /// The texture tools' options: which tool (Paint, Fill, Eyedropper, Blend, Cliff texture, Passability: WorldBuilder's
    /// Tile and Big Tile, Flood Fill, Eyedropper and Auto Edge Out tools, Flood Fill's cliff mode, and Tile and Big Tile
    /// with "Painting pathing info"); for Paint and Passability the brush (round or square, its width in world units:
    /// the height tools' brush, whole cells); for Passability what it paints (Passable or Impassable); the texture Paint
    /// and Fill use, a button that opens the palette. Each with the core's "?" (editor_terms, subject "terrain"). Every
    /// change is a terrain.* command.
    private void BuildTextureToolOptions(MapEditorState state)
    {
        var brush = state.HeightSettings;
        static string Number(double value) => value.ToString("0.###", System.Globalization.CultureInfo.InvariantCulture);
        void Help(string term, string id)
        {
            if (editor.EditorTerms.TryGetValue(term, out var editorTerm)) toolOptions.Children.Add(Ui.HelpMark(editorTerm.Help, id));
        }
        toolOptions.Children.Add(Ui.Segments([("Paint", "paint"), ("Fill", "fill"), ("Eyedropper", "eyedropper"), ("Blend", "blend"),
                                              ("Cliff texture", "cliff_texture"), ("Passability", "passability")],
                                             state.Tool, tool => editor.Send("terrain.tool\t" + tool), "textures.tool"));
        // The Passability brush's "?" is its own term; "passability" explains the bit it paints.
        Help("terrain/" + (state.Tool == "passability" ? "passability_brush" : state.Tool), "textures.help.tool");
        if (state.Tool == "passability")
        {
            toolOptions.Children.Add(Ui.Segments([("Impassable", "impassable"), ("Passable", "passable")], state.PassabilityMode,
                                                 mode => editor.Send("terrain.passability_mode\t" + mode), "passability.mode"));
            Help("terrain/passability_mode", "passability.help.mode");
        }
        if (state.Tool is "paint" or "passability")
        {
            toolOptions.Children.Add(Ui.Segments([("Round", "round"), ("Square", "square")], brush.BrushShape,
                                                 shape => editor.Send($"terrain.brush\t{shape}\t{Number(brush.BrushWidth)}\t{Number(brush.BrushFeather)}"),
                                                 "textures.brushShape"));
            var widthLabel = Ui.Text("Width", 12, Ui.Secondary);
            widthLabel.Margin = new Thickness(8, 0, 2, 0);
            toolOptions.Children.Add(widthLabel);
            toolOptions.Children.Add(Ui.CommitField(Number(brush.BrushWidth),
                                                    text => editor.Send($"terrain.brush\t{brush.BrushShape}\t{text.Trim()}\t{Number(brush.BrushFeather)}"),
                                                    "textures.width", 50));
            var cells = Math.Max(1, (int)Math.Round(brush.BrushWidth / 10));
            toolOptions.Children.Add(Ui.Text(cells == 1 ? "1 cell" : $"{cells} cells", 11, Ui.Secondary).Id("textures.cells"));
            Help("brush", "textures.help.brush");
        }
        if (state.Tool is "cliff_texture" or "passability")
        {
            // Neither uses the texture to paint with: Cliff texture stretches the texture the clicked cliff shows; the
            // Passability brush paints the bit.
            if (state.Tool == "cliff_texture") Help("terrain/cliff_info", "textures.help.cliffInfo");
            else Help("terrain/passability", "textures.help.passability");
            toolOptions.Children.Add(Hint(state.Tool == "cliff_texture"
                ? "Click a cliff: its texture is stretched along the slope over the steep cells of that texture (one undo step)"
                : $"Press and drag on the ground: the cells under the brush become {state.PassabilityMode} (one undo step); red cells are impassable"));
            return;
        }
        var label = Ui.Text("Texture", 12, Ui.Secondary);
        label.Margin = new Thickness(8, 0, 2, 0);
        toolOptions.Children.Add(label);
        var chosen = editor.TerrainTextures.FirstOrDefault(t => t.Name == state.Texture);
        var face = new StackPanel { Orientation = Orientation.Horizontal };
        if (chosen != null) face.Children.Add(TexturePalette.Swatch(chosen, 18));
        face.Children.Add(new TextBlock
        {
            Text = (state.Texture.Length > 0 ? state.Texture : "Choose a texture") + "  ▾", Margin = new Thickness(6, 0, 0, 0),
            VerticalAlignment = VerticalAlignment.Center,
        });
        textureButton = new Button { Content = face, Padding = new Thickness(6, 2, 8, 2), Margin = new Thickness(2) }.Id("textures.texture")
            .Tip(chosen is { } shown ? $"{shown.Name}: {shown.Texture}, Class {shown.TerrainClass}" : "The Terrain.ini texture Paint and Fill use");
        AutomationProperties.SetName(textureButton, state.Texture);
        var button = textureButton;
        textureButton.Click += (_, _) => Palette.Toggle(button);
        toolOptions.Children.Add(textureButton);
        Help("terrain/texture", "textures.help.texture");
        toolOptions.Children.Add(Hint(state.Tool switch
        {
            "paint" => "Press and drag on the ground; the edges blend when you release (one undo step)",
            "fill" => "Click a region of one texture: it takes this texture",
            "eyedropper" => "Click the ground: its texture becomes the one to paint with",
            _ => "Click a region of one texture: its edges are blended outward",
        }));
    }

    /// A mouse press on the window (but on the texture button, which opens and closes it) or on the map: the palette
    /// closes. (A press in the palette or its "?" pop-ups does not come here: they are windows of their own.)
    public void Pressed(DependencyObject? source)
    {
        if (!Palette.Popup.IsOpen) return;
        if (source is Visual visual && textureButton != null && (ReferenceEquals(visual, textureButton) || textureButton.IsAncestorOf(visual)))
            return;
        Palette.Close();
    }

    /// The last of a tool's options: what the mouse does. It gets what the controls before it leave
    /// (cut with an ellipsis, all of it in its tooltip), so it never takes a field's width.
    private TextBlock Hint(string text)
    {
        var hint = Ui.Text(text, 11, Ui.Secondary);
        hint.Margin = new Thickness(6, 0, 0, 0);
        hint.ToolTip = text;
        return hint;
    }

    private int builtDraft = -1;

    private (string Mode, int Height) builtWater = ("", -1);

    private MapEditorState built = MapEditorState.Initial with { Tool = "" };

    public void Refresh(Changes changes)
    {
        IsEnabled = editor.CanEditMap;
        var state = editor.MapEditor;
        if ((changes & (Changes.Editor | Changes.Map | Changes.Objects)) != 0 &&
            (state.Tool != built.Tool || state.TemplateName != built.TemplateName || state.Team != built.Team ||
             state.Angle != built.Angle || state.RoadType != built.RoadType || (state.RoadStart == null) != (built.RoadStart == null) ||
             state.HeightSettings with { RampFrom = null, RampTo = null } != built.HeightSettings with { RampFrom = null, RampTo = null } ||
             state.Texture != built.Texture || state.PassabilityMode != built.PassabilityMode || changes.HasFlag(Changes.Map)) ||
            (changes.HasFlag(Changes.Textures) && state.TextureTool) ||
            (changes.HasFlag(Changes.Polygons) && state.Tool is "polygon" or "water" &&
             (builtDraft != editor.PolygonTriggerEditor.Draft.Count ||
              builtWater != (editor.PolygonTriggerEditor.WaterMode, editor.PolygonTriggerEditor.WaterHeight))))
        {
            built = state;
            BuildToolOptions(state);
        }
        var barTool = state.HeightTool ? "heights" : state.TextureTool ? "textures" : state.Tool;
        if (Palette.Popup.IsOpen) Palette.Refresh();
        if (shownTool != barTool)
        {
            shownTool = barTool;
            Ui.Select(tools, barTool);
        }
        undo.IsEnabled = editor.MapEdit.UndoCount > 0;
        redo.IsEnabled = editor.MapEdit.RedoCount > 0;
        edited.Visibility = editor.MapEdit.Edited ? Visibility.Visible : Visibility.Collapsed;
        note.Text = state.Note;
        note.ToolTip = state.Note.Length > 0 ? state.Note : null;
        note.Foreground = state.NoteKind == "error" ? Ui.ErrorBrush : state.NoteKind == "warning" ? Ui.Warning : Ui.Secondary;
        if (state.Picker != Picker.IsOpen)
        {
            if (state.Picker)
            {
                FillPicker();
                Picker.PlacementTarget = (UIElement?)templateButton ?? this;
                Picker.IsOpen = true;
                pickerSearch.Focus();
            }
            else
            {
                Picker.IsOpen = false;
            }
        }
    }
}

/// The placement bar's first row: the tools, the core's note and the actions (undo, redo, save). One
/// line when the tools and the actions fit side by side, the note between them getting what is left (it
/// is cut with an ellipsis); otherwise the actions go to a line of their own under the tools, the note
/// before them, and the tools wrap too when even they alone are wider than the row. Every button stays
/// whole at any width.
public sealed class PlacementToolRow : Panel
{
    private readonly UIElement tools, note, actions;

    public PlacementToolRow(UIElement tools, UIElement note, UIElement actions)
    {
        this.tools = tools;
        this.note = note;
        this.actions = actions;
        Children.Add(tools);
        Children.Add(note);
        Children.Add(actions);
    }

    private bool OneLine(double width) => tools.DesiredSize.Width + actions.DesiredSize.Width <= width;

    protected override Size MeasureOverride(Size available)
    {
        actions.Measure(new Size(double.PositiveInfinity, available.Height));
        tools.Measure(new Size(double.PositiveInfinity, available.Height));
        if (OneLine(available.Width))
        {
            note.Measure(new Size(available.Width - tools.DesiredSize.Width - actions.DesiredSize.Width, available.Height));
            return new Size(tools.DesiredSize.Width + note.DesiredSize.Width + actions.DesiredSize.Width,
                            Math.Max(tools.DesiredSize.Height, Math.Max(note.DesiredSize.Height, actions.DesiredSize.Height)));
        }
        tools.Measure(new Size(available.Width, double.PositiveInfinity));
        note.Measure(new Size(Math.Max(0, available.Width - actions.DesiredSize.Width), available.Height));
        return new Size(Math.Max(tools.DesiredSize.Width, note.DesiredSize.Width + actions.DesiredSize.Width),
                        tools.DesiredSize.Height + Math.Max(note.DesiredSize.Height, actions.DesiredSize.Height));
    }

    protected override Size ArrangeOverride(Size final)
    {
        var actionsWidth = actions.DesiredSize.Width;
        if (OneLine(final.Width))
        {
            var toolsWidth = tools.DesiredSize.Width;
            tools.Arrange(new Rect(0, 0, toolsWidth, final.Height));
            note.Arrange(new Rect(toolsWidth, 0, Math.Max(0, final.Width - toolsWidth - actionsWidth), final.Height));
            actions.Arrange(new Rect(final.Width - actionsWidth, 0, actionsWidth, final.Height));
            return final;
        }
        var toolsHeight = tools.DesiredSize.Height;
        var lineHeight = Math.Max(0, final.Height - toolsHeight);
        tools.Arrange(new Rect(0, 0, final.Width, toolsHeight));
        note.Arrange(new Rect(0, toolsHeight, Math.Max(0, final.Width - actionsWidth), lineHeight));
        actions.Arrange(new Rect(Math.Max(0, final.Width - actionsWidth), toolsHeight, actionsWidth, lineHeight));
        return final;
    }
}
