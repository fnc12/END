using System.IO;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using EndEditor.Core;

namespace EndEditor.Views;

/// File > New Map… (Ctrl+N; END-TERRAIN-EDITOR-DESIGN.md, phase T1), the same as NewMapSheet in macos/NewMap.swift:
/// name, size, border, base height, texture and start positions; Create sends map.new and nothing else. The core
/// builds the map from the game's data, saves it as <Maps>\<name>\<name>.endmap and opens it; the defaults, the
/// size presets and the textures are the core's (new_map, terrain_textures), the "?" help its editor_terms.
public sealed class NewMapDialog : Window
{
    private readonly EditorModel editor;
    public readonly TextBox NameBox, WidthBox, HeightBox, BorderBox, BaseHeightBox;
    private readonly ComboBox textureBox, startsBox;
    private readonly TextBlock targetText, conflictText, errorText;
    private readonly Button createButton;
    private bool sent;
    /// The map was made (the window switches to the Maps mode to show it).
    public bool Created { get; private set; }

    public NewMapDialog(EditorModel editor, Window owner)
    {
        this.editor = editor;
        Owner = owner;
        Title = "New Map";
        SizeToContent = SizeToContent.WidthAndHeight;
        ResizeMode = ResizeMode.NoResize;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        ShowInTaskbar = false;
        this.Id("newMap.sheet");
        var defaults = editor.NewMapDefaults;
        var panel = new StackPanel { Margin = new Thickness(16), Width = 520 };
        panel.Children.Add(Ui.Header("New Map"));
        NameBox = Box("New Map", "newMap.name", "Name of the map", double.NaN);
        panel.Children.Add(NameBox);

        WidthBox = Box(defaults.Width.ToString(), "newMap.width", "Width", 64);
        HeightBox = Box(defaults.Height.ToString(), "newMap.height", "Height", 64);
        // The presets that fit the border typed (Sizes), refilled when it changes.
        var sizes = Ui.Choice(Array.Empty<(string, int)>(), 0, _ => { }, "newMap.sizes", 170);
        sizes.SelectionChanged += (_, _) =>
        {
            if (sizes.SelectedItem is ComboBoxItem { Tag: int side })
            {
                WidthBox.Text = side.ToString();
                HeightBox.Text = side.ToString();
            }
        };
        panel.Children.Add(Ui.Field("Size (cells)", Ui.Row(WidthBox, Ui.Text(" × "), HeightBox, sizes, Help("size", "newMap.help.size"))));
        BorderBox = Box(defaults.Border.ToString(), "newMap.border", "Border", 64);
        panel.Children.Add(Ui.Field("Border (cells)", Ui.Row(BorderBox, Help("border", "newMap.help.border"))));
        void FillSizes()
        {
            var offered = defaults.Sizes(int.TryParse(BorderBox.Text.Trim(), out var border) ? border : defaults.Border);
            sizes.Items.Clear();
            foreach (var side in offered)
                sizes.Items.Add(new ComboBoxItem { Content = side == offered[^1] ? $"{side} × {side} (the largest)" : $"{side} × {side}", Tag = side });
        }
        FillSizes();
        BorderBox.TextChanged += (_, _) => FillSizes();
        BaseHeightBox = Box(Ui.Invariant(defaults.BaseHeight, "0.###"), "newMap.baseHeight", "Base height", 64);
        panel.Children.Add(Ui.Field("Base height", Ui.Row(BaseHeightBox, Ui.Text(" world units (0 to 159.375)", 11, Ui.Secondary),
                                                         Help("base_height", "newMap.help.baseHeight"))));
        textureBox = Ui.Choice(editor.TerrainTextures.Where(t => t.Available).Select(t => (t.Label, t.Name)), defaults.Texture, _ => { },
                               "newMap.texture", 320);
        panel.Children.Add(Ui.Field("Texture", Ui.Row(textureBox, Help("texture", "newMap.help.texture"))));
        startsBox = Ui.Choice(Enumerable.Range(2, 7).Select(n => (n.ToString(), n)), defaults.StartPositions, _ => { },
                              "newMap.startPositions", 64);
        panel.Children.Add(Ui.Field("Start positions", Ui.Row(startsBox, Help("start_positions", "newMap.help.startPositions"))));

        panel.Children.Add(Ui.Row(Ui.Text($"Default Water at {defaults.WaterHeight} world units over the whole map", 11, Ui.Secondary),
                                  Help("default_water", "newMap.help.defaultWater")));
        panel.Children.Add(Ui.Row(Ui.Text($"{defaults.Sides} sides: neutral, PlyrCivilian and a Skirmish side per playable faction", 11,
                                          Ui.Secondary),
                                  Help("sides", "newMap.help.sides")));
        panel.Children.Add(Ui.Row(Ui.Text("Lighting and time of day from the game's GameData.ini", 11, Ui.Secondary),
                                  Help("lighting", "newMap.help.lighting")));
        targetText = Ui.Text("", 11, Ui.Secondary);
        targetText.TextWrapping = TextWrapping.Wrap;
        panel.Children.Add(targetText);
        conflictText = Ui.Text("", 11, Ui.Warning).Id("newMap.conflict");
        panel.Children.Add(conflictText);
        errorText = Ui.Text("", 11, Ui.ErrorBrush).Id("newMap.error");
        errorText.TextWrapping = TextWrapping.Wrap;
        panel.Children.Add(errorText);
        var buttons = Ui.Row();
        buttons.HorizontalAlignment = HorizontalAlignment.Right;
        buttons.Margin = new Thickness(0, 12, 0, 0);
        var cancel = Ui.Button("Cancel", Close, "newMap.cancel");
        cancel.IsCancel = true;
        createButton = Ui.Button("Create", Create, "newMap.create");
        createButton.IsDefault = true;
        buttons.Children.Add(cancel);
        buttons.Children.Add(createButton);
        panel.Children.Add(buttons);
        Content = panel;
        NameBox.TextChanged += (_, _) => Update();
        editor.Changed += OnChanged;
        Closed += (_, _) => editor.Changed -= OnChanged;
        Loaded += (_, _) =>
        {
            NameBox.Focus();
            NameBox.SelectAll();
        };
        Update();
    }

    private static TextBox Box(string text, string id, string name, double width)
    {
        var box = new TextBox { Text = text, Width = width, Margin = new Thickness(2), VerticalAlignment = VerticalAlignment.Center }.Id(id);
        AutomationProperties.SetName(box, name);
        return box;
    }

    /// The "?" of a New Map term (subject new_map: the texture tools have a "texture" of their own).
    private Button Help(string term, string id) =>
        Ui.HelpMark(editor.EditorTerms.TryGetValue("new_map/" + term, out var help) || editor.EditorTerms.TryGetValue(term, out help)
                        ? help.Help : "", id);

    private string MapName => NameBox.Text.Trim();
    public string Target => Path.Combine(editor.UserMapsFolder, MapName, MapName + ".endmap");
    private bool Exists => MapName.Length > 0 && File.Exists(Target);

    private void Update()
    {
        targetText.Text = "Saved in the game's Maps folder: " + Target;
        conflictText.Text = Exists ? $"{MapName} already exists in the Maps folder. Replace it?" : "";
        conflictText.Visibility = Exists ? Visibility.Visible : Visibility.Collapsed;
        createButton.Content = Exists ? "Replace" : "Create";
        createButton.IsEnabled = MapName.Length > 0;
        var error = sent && editor.MapEditor.NoteKind == "error" ? editor.MapEditor.Note : "";
        errorText.Text = error;
        errorText.Visibility = error.Length > 0 ? Visibility.Visible : Visibility.Collapsed;
    }

    private void OnChanged(Changes changes)
    {
        if ((changes & (Changes.Editor | Changes.MapEdit | Changes.Map)) == 0) return;
        Update();
        // Made and opened: the map's saved path is the target.
        if (sent && string.Equals(editor.MapEdit.SavedPath, Target, StringComparison.OrdinalIgnoreCase) && editor.MapState == "ready")
        {
            Created = true;
            Close();
        }
    }

    private void Create()
    {
        if (MapName.Length == 0 || textureBox.SelectedItem is not ComboBoxItem { Tag: string texture } ||
            startsBox.SelectedItem is not ComboBoxItem { Tag: int starts })
        {
            return;
        }
        sent = true;
        // The numbers as typed (a comma read as the decimal point): the core checks them and says why not.
        editor.CreateMap(MapName, WidthBox.Text.Trim(), HeightBox.Text.Trim(), BorderBox.Text.Trim(),
                         BaseHeightBox.Text.Trim().Replace(',', '.'), texture, starts, Exists);
    }
}
