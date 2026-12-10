using EndEditor.Themes;
using Xunit;

namespace EndEditor.Tests;

/// Which theme the client shows for the Windows app mode (HKCU ...\Themes\Personalize AppsUseLightTheme).
public class ThemeChoiceTests
{
    [Fact]
    public void DarkAppModeIsDark() => Assert.Equal(AppTheme.Dark, ThemeChoice.Choose(0, highContrast: false));

    [Fact]
    public void LightAppModeIsLight() => Assert.Equal(AppTheme.Light, ThemeChoice.Choose(1, highContrast: false));

    [Fact]
    public void NoValueIsLight() => Assert.Equal(AppTheme.Light, ThemeChoice.Choose(null, highContrast: false));

    /// Only a DWORD counts (the registry gives it as an int): a value of another type is not Windows' setting.
    [Theory]
    [InlineData("0")]
    [InlineData(0L)]
    [InlineData(new byte[] { 0, 0, 0, 0 })]
    public void AValueOfAnotherTypeIsLight(object value) => Assert.Equal(AppTheme.Light, ThemeChoice.Choose(value, highContrast: false));

    /// Any DWORD but 0 is light, as Windows reads it.
    [Theory]
    [InlineData(2)]
    [InlineData(-1)]
    public void ANonZeroValueIsLight(int value) => Assert.Equal(AppTheme.Light, ThemeChoice.Choose(value, highContrast: false));

    /// High contrast has its own colors, which the system controls follow: the client leaves them to Windows.
    [Theory]
    [InlineData(0)]
    [InlineData(1)]
    public void HighContrastIsLeftToWindows(int value) => Assert.Equal(AppTheme.Light, ThemeChoice.Choose(value, highContrast: true));

    [Fact]
    public void TheRegistryPlaceIsWindows()
    {
        Assert.Equal(@"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize", ThemeChoice.RegistryKey);
        Assert.Equal("AppsUseLightTheme", ThemeChoice.RegistryValue);
    }
}

/// The dark palette is readable (WCAG 2 contrast) on the dark window and lists.
public class PaletteTests
{
    private static readonly uint DarkWindow = Palette.Window.Dark;
    private static readonly uint DarkInput = Palette.DarkControl("InputBack");

    public static TheoryData<string> TextColors => new() { "Text", "Secondary", "Error", "Warning", "MapPurple", "TriggerPurple", "Link", "Or", "Accent" };

    private static PaletteColor Named(string name) => Palette.Content.Single(color => color.Name == name);

    [Theory]
    [MemberData(nameof(TextColors))]
    public void DarkTextIsReadableOnTheWindow(string name) => Assert.True(Palette.Contrast(Named(name).Dark, DarkWindow) >= 4.5,
        $"{name}: {Palette.Contrast(Named(name).Dark, DarkWindow):0.00}");

    [Theory]
    [MemberData(nameof(TextColors))]
    public void DarkTextIsReadableInLists(string name) => Assert.True(Palette.Contrast(Named(name).Dark, DarkInput) >= 4.5,
        $"{name}: {Palette.Contrast(Named(name).Dark, DarkInput):0.00}");

    /// Hints (the map view's help line, the "drag to turn" of a preview) only need large-text contrast.
    [Fact]
    public void DarkTertiaryIsReadableAsAHint() => Assert.True(Palette.Contrast(Palette.Tertiary.Dark, DarkWindow) >= 3);

    /// Text over the dark controls and the selection.
    [Theory]
    [InlineData("ControlBack")]
    [InlineData("ControlHover")]
    [InlineData("ControlPressed")]
    [InlineData("Menu")]
    [InlineData("Header")]
    [InlineData("SelectionInactive")]
    public void DarkTextIsReadableOnControls(string control) =>
        Assert.True(Palette.Contrast(Palette.Text.Dark, Palette.DarkControl(control)) >= 4.5, control);

    [Theory]
    [InlineData("Selection")]
    [InlineData("Checked")]
    [InlineData("CheckedHover")]
    public void TextOnTheAccentIsReadable(string control) =>
        Assert.True(Palette.Contrast(Palette.DarkControl("OnAccent"), Palette.DarkControl(control)) >= 4.5, control);

    /// The light theme keeps the client's colors as they were before the dark one.
    [Fact]
    public void LightColorsAreTheClientsOwn()
    {
        Assert.Equal(0xFF6B6B6Bu, Palette.Secondary.Light);
        Assert.Equal(0xFF9E40D9u, Palette.TriggerPurple.Light);
        Assert.Equal(0xFF9E52F2u, Palette.MapPurple.Light);
        Assert.Equal(0xFF0A5FC8u, Palette.Link.Light);
        // Windows' own system colors in light.
        Assert.Null(Palette.Text.Light);
        Assert.Null(Palette.Window.Light);
    }

    [Fact]
    public void NamesAreUnique()
    {
        var names = Palette.Content.Select(color => color.Name).Concat(Palette.DarkControls.Select(control => control.Name)).ToList();
        Assert.Equal(names.Count, names.Distinct().Count());
    }

    [Fact]
    public void ContrastIsWcag()
    {
        Assert.Equal(21, Palette.Contrast(0xFFFFFFFF, 0xFF000000), 3);
        Assert.Equal(1, Palette.Contrast(0xFF777777, 0xFF777777), 3);
        // A half transparent white over black is a mid gray.
        Assert.Equal(0xFF808080u, Palette.Blend(0x80FFFFFF, 0xFF000000));
    }
}
