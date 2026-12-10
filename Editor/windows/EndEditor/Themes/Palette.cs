namespace EndEditor.Themes;

/// A color of the client in both themes, as 0xAARRGGBB. A null Light is the Windows system color of that name
/// (Theme reads it when it applies the light theme, so the light look stays Windows' own).
public sealed record PaletteColor(string Name, uint? Light, uint Dark);

/// The client's colors. No WPF here: the tests check them alone (contrast on the dark background).
/// The dark values are the macOS client's dark look (its window #23292B, controls #33393B, accent blue), in Windows' neutral grays.
public static class Palette
{
    // What the views paint with (Ui.Text, Ui.Secondary, the purple of what differs from its default, ...).
    public static readonly PaletteColor Text = new("Text", null, 0xFFE4E6E8);
    public static readonly PaletteColor Window = new("Window", null, 0xFF25282C);
    public static readonly PaletteColor Border = new("Border", null, 0xFF44494E);
    /// The chosen one among others (a texture of the palette, a polygon trigger's point): Windows' highlight in light.
    public static readonly PaletteColor Accent = new("Accent", null, 0xFF3D9BFF);
    public static readonly PaletteColor AccentBack = new("AccentBack", null, 0x403D9BFF);
    public static readonly PaletteColor Secondary = new("Secondary", 0xFF6B6B6B, 0xFFA4A9AE);
    public static readonly PaletteColor Tertiary = new("Tertiary", 0xFF9A9A9A, 0xFF868B90);
    public static readonly PaletteColor Error = new("Error", 0xFFC42B1C, 0xFFFF6B5E);
    public static readonly PaletteColor Warning = new("Warning", 0xFFCA6A00, 0xFFF2A23C);
    /// The map's own objects and fields (MapObjectPanel, ObjectsScreen, PolygonTriggerPanel).
    public static readonly PaletteColor MapPurple = new("MapPurple", 0xFF9E52F2, 0xFFB585FA);
    /// What differs from its default in the triggers (TriggersPanel, MapPropertiesDialog).
    public static readonly PaletteColor TriggerPurple = new("TriggerPurple", 0xFF9E40D9, 0xFFBD72F0);
    /// A trigger line's arguments, a script's values.
    public static readonly PaletteColor Link = new("Link", 0xFF0A5FC8, 0xFF4DA6FF);
    public static readonly PaletteColor ValueBack = new("ValueBack", 0x180A5FC8, 0x304DA6FF);
    public static readonly PaletteColor HintBack = new("HintBack", 0x140A5FC8, 0x1E4DA6FF);
    public static readonly PaletteColor DropBack = new("DropBack", 0x400A5FC8, 0x504DA6FF);
    /// OR and AND of a script's conditions.
    public static readonly PaletteColor Or = new("Or", 0xFF8E44AD, 0xFFC08BE0);
    public static readonly PaletteColor SearchBack = new("SearchBack", 0x60FFE000, 0x66B89A00);
    public static readonly PaletteColor FocusBack = new("FocusBack", 0x30E02020, 0x40FF4040);

    public static readonly PaletteColor[] Content =
    [
        Text, Window, Border, Accent, AccentBack, Secondary, Tertiary, Error, Warning, MapPurple, TriggerPurple, Link, ValueBack,
        HintBack, DropBack, Or, SearchBack, FocusBack,
    ];

    /// The dark controls' own colors (DarkControls.xaml, as {DynamicResource End.<Name>}); the light theme is
    /// Windows' controls, which have theirs.
    public static readonly (string Name, uint Color)[] DarkControls =
    [
        ("ControlBack", 0xFF33383C),
        ("ControlHover", 0xFF3D4347),
        ("ControlPressed", 0xFF484E53),
        ("ControlBorder", 0xFF4A5055),
        ("ControlBorderHover", 0xFF60676D),
        ("InputBack", 0xFF1D2023),
        ("Checked", 0xFF0A6FDB),
        ("CheckedHover", 0xFF0B64C8),
        ("CheckedBorder", 0xFF3D9BFF),
        ("OnAccent", 0xFFFFFFFF),
        ("Selection", 0xFF1F5FBF),
        ("SelectionInactive", 0xFF3A4046),
        ("Hover", 0xFF2F3439),
        ("DisabledText", 0xFF7A7F84),
        ("Menu", 0xFF2B2F33),
        ("ScrollThumb", 0xFF565C62),
        ("ScrollThumbHover", 0xFF70777E),
        ("Header", 0xFF2E3236),
        ("Glyph", 0xFFC8CCD0),
    ];

    /// One of DarkControls by name.
    public static uint DarkControl(string name) => DarkControls.First(control => control.Name == name).Color;

    /// WCAG 2 contrast ratio of a text color over an opaque background (an alpha color is blended over the background).
    public static double Contrast(uint foreground, uint background)
    {
        var over = Blend(foreground, background);
        var lighter = Math.Max(Luminance(over), Luminance(background));
        var darker = Math.Min(Luminance(over), Luminance(background));
        return (lighter + 0.05) / (darker + 0.05);
    }

    /// A color with alpha over an opaque one.
    public static uint Blend(uint color, uint background)
    {
        var alpha = (color >> 24) / 255.0;
        uint Channel(int shift) =>
            (uint)Math.Round(((color >> shift) & 0xFF) * alpha + ((background >> shift) & 0xFF) * (1 - alpha));
        return 0xFF000000 | (Channel(16) << 16) | (Channel(8) << 8) | Channel(0);
    }

    private static double Luminance(uint color)
    {
        static double Linear(uint channel)
        {
            var value = channel / 255.0;
            return value <= 0.03928 ? value / 12.92 : Math.Pow((value + 0.055) / 1.055, 2.4);
        }
        return 0.2126 * Linear((color >> 16) & 0xFF) + 0.7152 * Linear((color >> 8) & 0xFF) + 0.0722 * Linear(color & 0xFF);
    }
}
