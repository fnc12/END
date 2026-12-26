using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Input;
using EndEditor.Core;

namespace EndEditor.Views;

/// Map > Map Properties…: the open map's name in the game's map list (WorldInfo's mapName, the label of a
/// string), the other WorldInfo values, its strings (map.str): add, change, delete, and its slot rules
/// (MapSlotRulesSection). The core decides
/// everything (map.world_info.*, map.str.*; one undo step each); this shows the store's map_properties,
/// map_world_info, map_strings and editor_terms (the same as MapPropertiesSheet in macos/MapProperties.swift).
/// Every engine term has a "?" with the core's help. Refreshed while it is open.
public sealed class MapPropertiesDialog : Window
{
    private readonly EditorModel editor;
    private readonly TextBox mapName, label, text;
    private readonly TextBlock listName, listSource, worldInfo, stringCount, note;
    private readonly Button setName, removeName, setString, addNameString;
    private readonly StackPanel strings, nameHelp, listHelp, worldInfoHelp, stringsHelp;
    private readonly MapSlotRulesSection slotRulesSection;
    private string shownMapName = "";

    public MapPropertiesDialog(EditorModel editor, Window owner)
    {
        this.editor = editor;
        Owner = owner;
        Title = "Map Properties";
        SizeToContent = SizeToContent.WidthAndHeight;
        ResizeMode = ResizeMode.NoResize;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        ShowInTaskbar = false;
        this.Id("properties.sheet");
        var panel = new StackPanel { Margin = new Thickness(16), Width = 720 };
        panel.Children.Add(Ui.Header("Map Properties"));

        nameHelp = Ui.Row();
        panel.Children.Add(nameHelp);
        mapName = new TextBox { Width = 320, Margin = new Thickness(2), VerticalContentAlignment = VerticalAlignment.Center }.Id("properties.mapName");
        AutomationProperties.SetName(mapName, "properties.mapName");
        mapName.KeyDown += (_, e) =>
        {
            if (e.Key != Key.Enter) return;
            SetName();
            e.Handled = true;
        };
        mapName.TextChanged += (_, _) => UpdateButtons();
        setName = Ui.Button("Set", SetName, "properties.setName");
        removeName = Ui.Button("Remove", () => editor.Send(CommandText.Of("map.world_info.unset", "mapName")), "properties.removeName");
        panel.Children.Add(Ui.Row(mapName, setName, removeName));

        listName = Ui.Text("", 12, null, FontWeights.SemiBold).Id("properties.listName");
        listSource = Ui.Text("", 12, Ui.Secondary).Id("properties.listNameSource");
        listHelp = Ui.Row();
        panel.Children.Add(Ui.Row(listHelp, listName, Ui.Text("  "), listSource));
        addNameString = Ui.Button("", () =>
        {
            label!.Text = editor.MapProperties.Name.MapName;
            text!.Text = "";
            text.Focus();
        }, "properties.addNameString");
        panel.Children.Add(addNameString);

        worldInfoHelp = Ui.Row();
        worldInfo = new TextBlock { FontFamily = new System.Windows.Media.FontFamily("Consolas"), FontSize = 11, Foreground = Ui.Secondary,
                                    TextWrapping = TextWrapping.Wrap }.Id("properties.worldInfo");
        panel.Children.Add(new Expander { Header = worldInfoHelp, Content = worldInfo, Margin = new Thickness(0, 6, 0, 6) });

        stringsHelp = Ui.Row();
        stringCount = Ui.Text("", 13, null, FontWeights.SemiBold).Id("properties.stringCount");
        panel.Children.Add(Ui.Row(stringCount, stringsHelp));
        strings = new StackPanel();
        panel.Children.Add(new ScrollViewer { Content = strings, MaxHeight = 220, MinHeight = 60, VerticalScrollBarVisibility = ScrollBarVisibility.Auto });
        label = new TextBox { Width = 190, Margin = new Thickness(2), VerticalContentAlignment = VerticalAlignment.Center }.Id("properties.stringLabel");
        AutomationProperties.SetName(label, "properties.stringLabel");
        label.TextChanged += (_, _) => UpdateButtons();
        text = new TextBox { Width = 300, Margin = new Thickness(2), AcceptsReturn = true, TextWrapping = TextWrapping.Wrap, MaxLines = 4 }
            .Id("properties.stringText");
        AutomationProperties.SetName(text, "properties.stringText");
        setString = Ui.Button("Add", () => editor.Send(CommandText.Of("map.str.set", label.Text, text.Text.Replace("\r\n", "\n"))),
                              "properties.stringSet");
        panel.Children.Add(Ui.Row(Ui.Text("Label "), label, text, setString));

        slotRulesSection = new MapSlotRulesSection(editor);
        panel.Children.Add(slotRulesSection);

        note = Ui.Text("", 11, Ui.Secondary).Id("properties.note");
        note.TextWrapping = TextWrapping.Wrap;
        // Esc closes it; Enter belongs to the fields (the name is set with Enter).
        var done = Ui.Button("Done", Close, "properties.done");
        done.IsCancel = true;
        var bottom = new DockPanel { Margin = new Thickness(0, 10, 0, 0) };
        DockPanel.SetDock(done, Dock.Right);
        bottom.Children.Add(done);
        bottom.Children.Add(note);
        panel.Children.Add(bottom);
        Content = panel;
        editor.Changed += OnChanged;
        Closed += (_, _) => editor.Changed -= OnChanged;
        Fill();
    }

    private string HelpOf(string term) => editor.EditorTerms.TryGetValue(term, out var found) ? found.Help : "";

    private string TitleOf(string term) => editor.EditorTerms.TryGetValue(term, out var found) ? found.Title : term;

    private void OnChanged(Changes changes)
    {
        if ((changes & (Changes.Properties | Changes.Editor | Changes.Map)) != 0) Fill();
    }

    private void SetName()
    {
        if (mapName.Text.Length == 0 || mapName.Text == editor.MapProperties.Name.MapName) return;
        editor.Send(CommandText.Of("map.world_info.set", "mapName", "string", mapName.Text));
    }

    private void UpdateButtons()
    {
        var name = editor.MapProperties.Name;
        setName.IsEnabled = mapName.Text.Length > 0 && mapName.Text != name.MapName;
        removeName.IsEnabled = name.MapName.Length > 0;
        setString.IsEnabled = label.Text.Length > 0;
        setString.Content = editor.MapProperties.Strings.Any(s => string.Equals(s.Label, label.Text, StringComparison.OrdinalIgnoreCase))
            ? "Change" : "Add";
    }

    private void Fill()
    {
        var properties = editor.MapProperties;
        var name = properties.Name;
        nameHelp.Children.Clear();
        nameHelp.Children.Add(Ui.Text(TitleOf("map_name")));
        nameHelp.Children.Add(Ui.HelpMark(HelpOf("map_name"), "properties.help.map_name"));
        // The field keeps what is typed until the store's name changes.
        if (name.MapName != shownMapName)
        {
            shownMapName = name.MapName;
            mapName.Text = name.MapName;
        }
        mapName.Foreground = name.Purple ? TriggersPanel.Purple : Ui.TextBrush;
        listHelp.Children.Clear();
        listHelp.Children.Add(Ui.Text(TitleOf("list_name") + ": ", 12, Ui.Secondary));
        listHelp.Children.Add(Ui.HelpMark(HelpOf("list_name"), "properties.help.list_name"));
        listName.Text = name.ListName;
        listSource.Text = name.ListNameSource switch
        {
            "map.str" => "(from this map's strings)",
            "game" => "(from the game's string table)",
            "missing" => "(the label has no string: the game shows MISSING)",
            _ => "(the file name: no mapName)",
        };
        listSource.Foreground = name.ListNameSource == "missing" ? Ui.ErrorBrush : Ui.Secondary;
        addNameString.Content = $"Add {name.MapName} to the map's strings…";
        addNameString.Visibility = name.ListNameSource == "missing" ? Visibility.Visible : Visibility.Collapsed;

        worldInfoHelp.Children.Clear();
        worldInfoHelp.Children.Add(Ui.Text($"{TitleOf("world_info")}: {properties.WorldInfo.Count} values"));
        worldInfoHelp.Children.Add(Ui.HelpMark(HelpOf("world_info"), "properties.help.world_info"));
        worldInfo.Text = string.Join("\n", properties.WorldInfo.Select(v => $"{v.Key} = {v.Value}  ({v.Type})"));

        stringCount.Text = $"{TitleOf("map_str")}: {properties.Strings.Count}";
        stringsHelp.Children.Clear();
        stringsHelp.Children.Add(Ui.HelpMark(HelpOf("map_str"), "properties.help.map_str"));
        strings.Children.Clear();
        foreach (var item in properties.Strings)
        {
            var body = new StackPanel();
            body.Children.Add(new TextBlock { Text = item.Label, Foreground = TriggersPanel.Purple, FontFamily = new System.Windows.Media.FontFamily("Consolas") });
            body.Children.Add(new TextBlock { Text = item.Text, TextWrapping = TextWrapping.Wrap, MaxWidth = 470 });
            if (item.UsedBy.Length > 0) body.Children.Add(Ui.Text("used by: " + item.UsedBy, 11, Ui.Secondary));
            if (item.GameLabel)
                body.Children.Add(Ui.Text("The game's string table has this label: the game shows its own text", 11, Ui.ErrorBrush));
            var choose = new Button
            {
                Content = body, Background = System.Windows.Media.Brushes.Transparent, BorderThickness = new Thickness(0),
                HorizontalContentAlignment = HorizontalAlignment.Left, Width = 500, Cursor = Cursors.Hand,
            }.Id("properties.string." + item.Label);
            AutomationProperties.SetName(choose, item.Label);
            choose.Click += (_, _) =>
            {
                label.Text = item.Label;
                text.Text = item.Text;
            };
            var delete = Ui.Button("Delete", () => editor.Send(CommandText.Of("map.str.delete", item.Label)), "properties.string.delete." + item.Label);
            strings.Children.Add(Ui.Row(choose, delete));
        }
        slotRulesSection.Fill();
        note.Text = editor.MapEditor.Note;
        note.Foreground = editor.MapEditor.NoteKind == "error" ? Ui.ErrorBrush : Ui.Secondary;
        UpdateButtons();
    }
}
