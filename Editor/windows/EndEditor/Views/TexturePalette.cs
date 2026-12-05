using System.Runtime.CompilerServices;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using EndEditor.Core;

namespace EndEditor.Views;

/// The texture tools' palette (WorldBuilder's terrain material tree): the Terrain.ini types in the file's order,
/// grouped by their Class like WorldBuilder's folders, each with its swatch and name; the one Paint and Fill use
/// (map_editor.texture) highlighted, a RestrictConstruction mark, the types the tools cannot paint with (no TGA in
/// the game's files, BlendEdges) disabled. Every type and the terms the palette shows have the core's "?"
/// (terrain_textures.help, editor_terms subject "terrain"). Choosing one sends terrain.texture; the core decides.
/// A pop-up over the placement bar's texture button (the bar is under the map): open until a texture is chosen,
/// the button is clicked again, Esc, or a click on the window or the map (PlacementBar.Pressed); its own "?"
/// pop-ups keep it open.
public sealed class TexturePalette
{
    private readonly EditorModel editor;
    public readonly Popup Popup;
    private readonly StackPanel content;
    private List<TerrainTextureItem>? builtTextures;
    private Dictionary<string, EditorTerm>? builtTerms;
    private TextureUsage? builtUsage;
    private string builtTexture = "";
    private long closedAt;

    public TexturePalette(EditorModel editor)
    {
        this.editor = editor;
        content = new StackPanel { Margin = new Thickness(8) };
        var scroll = new ScrollViewer
        {
            Content = content, Width = 640, MaxHeight = 480, VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
            HorizontalScrollBarVisibility = ScrollBarVisibility.Disabled,
        }.Id("textures.palette");
        Popup = new Popup
        {
            Child = new Border
            {
                Child = scroll, Background = SystemColors.WindowBrush, BorderBrush = SystemColors.ActiveBorderBrush,
                BorderThickness = new Thickness(1),
            },
            StaysOpen = true, Placement = PlacementMode.Top, AllowsTransparency = false,
        };
        Popup.KeyDown += (_, e) =>
        {
            if (e.Key != Key.Escape) return;
            Close();
            e.Handled = true;
        };
        Popup.Closed += (_, _) => closedAt = Environment.TickCount64;
    }

    /// How many times the palette was built (a rebuild closes the "?" pop-ups in it).
    public int Builds { get; private set; }

    /// The texture button's click: opens the palette under it, or closes it.
    public void Toggle(UIElement target)
    {
        if (Popup.IsOpen)
        {
            Close();
            return;
        }
        if (Environment.TickCount64 - closedAt < 200) return;  // the click that closed it
        Popup.PlacementTarget = target;
        Refresh();
        Popup.IsOpen = true;
    }

    public void Close() => Popup.IsOpen = false;

    /// Builds the palette again when what it shows changed: the textures (their swatches came), the chosen one, the
    /// terms' help.
    public void Refresh()
    {
        var texture = editor.MapEditor.Texture;
        if (ReferenceEquals(builtTextures, editor.TerrainTextures) && builtTexture == texture &&
            ReferenceEquals(builtTerms, editor.EditorTerms) && ReferenceEquals(builtUsage, editor.TextureUsage))
            return;
        builtUsage = editor.TextureUsage;
        builtTextures = editor.TerrainTextures;
        builtTexture = texture;
        builtTerms = editor.EditorTerms;
        ++Builds;
        content.Children.Clear();

        // The terms of the palette, each with its "?".
        var legend = new WrapPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 4) };
        void Term(string label, string term, string id)
        {
            legend.Children.Add(Ui.Text(label, 11, Ui.Secondary));
            if (editor.EditorTerms.TryGetValue("terrain/" + term, out var found)) legend.Children.Add(Ui.HelpMark(found.Help, id));
            legend.Children.Add(new Border { Width = 10 });
        }
        Term("Class", "texture_class", "textures.help.class");
        Term(RestrictMark + " RestrictConstruction", "restrict_construction", "textures.help.restrictConstruction");
        Term("BlendEdges", "blend_edges", "textures.help.blendEdges");
        Term("Blend tile", "blend_tile", "textures.help.blendTile");
        Term("Limits", "texture_limits", "textures.help.limits");
        Term("Optimize", "optimize", "textures.help.optimize");
        content.Children.Add(legend);
        content.Children.Add(UsageLine(editor.TextureUsage));

        if (editor.TerrainTextures.Count == 0)
        {
            content.Children.Add(Ui.Text("No Terrain.ini types: open a game folder", 12, Ui.Secondary));
            return;
        }
        // Grouped by Class in the order the classes first come in Terrain.ini.
        foreach (var group in editor.TerrainTextures.GroupBy(t => t.TerrainClass))
        {
            var header = Ui.Text(group.Key.Length > 0 ? group.Key : "(no Class)", 12, Ui.Secondary, FontWeights.SemiBold);
            header.Margin = new Thickness(2, 6, 0, 2);
            content.Children.Add(header);
            var tiles = new WrapPanel { Orientation = Orientation.Horizontal };
            foreach (var item in group)
                tiles.Children.Add(Tile(item, item.Name == texture, editor.TextureUsage.Refusals.GetValueOrDefault(item.Name)));
            content.Children.Add(tiles);
        }
    }

    private const string RestrictMark = "⊘";

    /// The line under the terms: how much of the engine's terrain texture the open map's textures take, a bar and the
    /// "?" (the core's words, and the nearer limit when another one is).
    private FrameworkElement UsageLine(TextureUsage usage)
    {
        var line = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 6) };
        var text = Ui.Text(usage.Revision < 0 ? "Terrain texture: no map open" : $"Terrain texture: {usage.AtlasPercent}% used", 12);
        text.VerticalAlignment = VerticalAlignment.Center;
        line.Children.Add(text.Id("textures.usage"));
        var bar = new ProgressBar
        {
            Minimum = 0, Maximum = 100, Value = Math.Clamp(usage.AtlasPercent, 0, 100), Width = 120, Height = 8,
            Margin = new Thickness(8, 0, 6, 0), VerticalAlignment = VerticalAlignment.Center,
        }.Id("textures.usage.bar");
        if (usage.AtlasPercent >= 85) bar.Foreground = Brushes.DarkOrange;
        line.Children.Add(bar);
        var help = editor.EditorTerms.TryGetValue("terrain/texture_usage", out var term) ? term.Help : "";
        line.Children.Add(Ui.HelpMark(usage.ClosestNote.Length == 0 ? help : help + "\n\n" + usage.ClosestNote, "textures.help.usage"));
        return line;
    }

    /// One type: its swatch and name (a button that chooses it), its RestrictConstruction mark and its "?". A type the
    /// open map could not take now (`refusal`, the core's reason) is greyed, says so in its tooltip and "?", and can
    /// still be chosen (Fill with replace can put it in place of one of the map's textures).
    private FrameworkElement Tile(TerrainTextureItem item, bool chosen, string? refusal)
    {
        var name = new TextBlock
        {
            Text = item.Name, FontSize = 10, Width = 84, TextAlignment = TextAlignment.Center, TextTrimming = TextTrimming.CharacterEllipsis,
            Margin = new Thickness(0, 2, 0, 0),
        };
        var stack = new StackPanel();
        stack.Children.Add(Swatch(item, 56));
        stack.Children.Add(name);
        var button = new Button
        {
            Content = stack, Padding = new Thickness(2), Margin = new Thickness(2), IsEnabled = item.Paintable,
            BorderThickness = new Thickness(chosen ? 3 : 1),
            ToolTip = item.Texture + (item.Available ? "" : " (not in the game's files)") + (item.BlendEdges ? " (BlendEdges)" : "") +
                      (refusal != null && item.Paintable ? "\n" + refusal : ""),
        }.Id("textures.palette." + item.Name);
        ToolTipService.SetShowOnDisabled(button, true);
        AutomationProperties.SetName(button, item.Name);
        if (chosen)
        {
            button.BorderBrush = SystemColors.HighlightBrush;
            button.Background = new SolidColorBrush(Color.FromArgb(0x40, SystemColors.HighlightColor.R, SystemColors.HighlightColor.G,
                                                                  SystemColors.HighlightColor.B));
            AutomationProperties.SetItemStatus(button, "chosen");
        }
        if (!item.Paintable || refusal != null) button.Opacity = 0.45;
        if (refusal != null && item.Paintable) AutomationProperties.SetHelpText(button, refusal);
        button.Click += (_, _) =>
        {
            editor.Send(CommandText.Of("terrain.texture", item.Name));
            Close();
        };
        var tile = new Grid();
        tile.Children.Add(button);
        if (item.RestrictConstruction)
        {
            var mark = new TextBlock
            {
                Text = RestrictMark, FontSize = 13, Foreground = Ui.ErrorBrush, Margin = new Thickness(6, 4, 0, 0),
                HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Top, IsHitTestVisible = false,
            }.Id("textures.palette." + item.Name + ".restrict");
            tile.Children.Add(mark);
        }
        if (item.Help.Length > 0)
        {
            var help = Ui.HelpMark(refusal != null ? item.Help + "\n\n" + refusal : item.Help, "textures.palette." + item.Name + ".help");
            help.HorizontalAlignment = HorizontalAlignment.Right;
            help.VerticalAlignment = VerticalAlignment.Top;
            help.Margin = new Thickness(0, 4, 4, 0);
            help.Background = SystemColors.WindowBrush;
            tile.Children.Add(help);
        }
        return tile;
    }

    /// A type's swatch: its thumbnail, its average color until the core read the thumbnail, gray without either.
    public static FrameworkElement Swatch(TerrainTextureItem item, double size)
    {
        Brush fill = item.Thumbnail is { Length: >= SwatchSide * SwatchSide * 4 } thumbnail
            ? new ImageBrush(Bitmap(thumbnail)) { Stretch = Stretch.UniformToFill }
            : item.Color >= 0
                ? Ui.Rgb((uint)item.Color)
                : Brushes.LightGray;
        return new Border
        {
            Width = size, Height = size, Background = fill, BorderBrush = Ui.Tertiary, BorderThickness = new Thickness(1),
            HorizontalAlignment = HorizontalAlignment.Center,
        };
    }

    private const int SwatchSide = 64;
    private static readonly ConditionalWeakTable<byte[], BitmapSource> bitmaps = new();

    /// The core's 64 x 64 RGBA thumbnail (rows from the top) as a WPF bitmap (BGRA), made once per thumbnail.
    private static BitmapSource Bitmap(byte[] rgba) => bitmaps.GetValue(rgba, pixels =>
    {
        var bgra = new byte[SwatchSide * SwatchSide * 4];
        for (var at = 0; at < bgra.Length; at += 4)
        {
            bgra[at] = pixels[at + 2];
            bgra[at + 1] = pixels[at + 1];
            bgra[at + 2] = pixels[at];
            bgra[at + 3] = 255;  // the swatch is opaque: some terrain TGAs keep other data in their alpha
        }
        var bitmap = BitmapSource.Create(SwatchSide, SwatchSide, 96, 96, PixelFormats.Bgra32, null, bgra, SwatchSide * 4);
        bitmap.Freeze();
        return bitmap;
    });
}
