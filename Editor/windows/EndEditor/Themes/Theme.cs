using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Interop;
using System.Windows.Media;
using Microsoft.Win32;

namespace EndEditor.Themes;

/// Follows the Windows app theme, now and when it changes: light is Windows' own controls; dark adds DarkControls.xaml
/// (the controls' templates) to the application's resources, points the system color keys at the dark palette,
/// and darkens every window's title bar.
///
/// The views paint with the palette's brushes (Ui.Text, Ui.Secondary, ...): one shared brush per color, whose color
/// changes with the theme, so what is on screen follows without being built again.
public static class Theme
{
    private static readonly Dictionary<string, SolidColorBrush> brushes = new();
    private static DarkControls? dark;

    public static AppTheme Current { get; private set; } = AppTheme.Light;

    /// Raised after the theme changed (for what draws itself without brushes).
    public static event Action? Changed;

    /// The application resource key of a color, for what cannot hold the palette's brush itself: a Style's setter
    /// (a sealed style freezes its values) takes `new DynamicResourceExtension(Theme.Key(color))`. The resources hold
    /// frozen copies, replaced on each change (WPF freezes what the application's resources hold).
    public static string Key(PaletteColor color) => "End." + color.Name;

    /// The palette's brush for a color; it changes with the theme. Not frozen (only the UI thread uses it), so never
    /// in a resource dictionary or a style.
    public static SolidColorBrush Brush(PaletteColor color)
    {
        if (!brushes.TryGetValue(color.Name, out var brush))
        {
            brush = new SolidColorBrush(ToColor(Current == AppTheme.Dark ? color.Dark : LightOf(color)));
            brushes[color.Name] = brush;
        }
        return brush;
    }

    /// The theme Windows asks for now (HKCU AppsUseLightTheme, high contrast).
    public static AppTheme FromSystem()
    {
        object? value = null;
        try
        {
            using var key = Registry.CurrentUser.OpenSubKey(ThemeChoice.RegistryKey);
            value = key?.GetValue(ThemeChoice.RegistryValue);
        }
        catch (Exception)
        {
            // No access to the key: Windows' default, light.
        }
        return ThemeChoice.Choose(value, SystemParameters.HighContrast);
    }

    /// Applies the system's theme to the application and keeps following it: every window gets its title bar
    /// in the theme when it is made, `window` (the main one) listens for Windows' setting changes.
    public static void Follow(Application application, Window window)
    {
        EventManager.RegisterClassHandler(typeof(Window), FrameworkElement.LoadedEvent, new RoutedEventHandler((sender, _) =>
        {
            if (sender is Window loaded) SetTitleBar(loaded);
        }));
        window.SourceInitialized += (_, _) =>
        {
            SetTitleBar(window);
            HwndSource.FromHwnd(new WindowInteropHelper(window).Handle)?.AddHook(WindowMessage);
        };
        Apply(application, FromSystem());
    }

    /// Shows `theme` (the UI check sets it directly too).
    public static void Apply(Application application, AppTheme theme)
    {
        Current = theme;
        foreach (var color in Palette.Content)
        {
            Brush(color).Color = ToColor(theme == AppTheme.Dark ? color.Dark : LightOf(color));
            application.Resources[Key(color)] = Frozen(Brush(color).Color);
        }
        var merged = application.Resources.MergedDictionaries;
        if (theme == AppTheme.Dark)
        {
            if (dark == null)
            {
                dark = new DarkControls();
                foreach (var (name, color) in Palette.DarkControls) dark["End." + name] = Frozen(ToColor(color));
                SetSystemColors(dark);
            }
            if (!merged.Contains(dark)) merged.Add(dark);
        }
        else if (dark != null)
        {
            merged.Remove(dark);
        }
        foreach (Window window in application.Windows) SetTitleBar(window);
        Changed?.Invoke();
    }

    /// The system colors' keys that Windows' control templates and the views' default text use (WPF looks them up
    /// in the application's resources before the system).
    private static void SetSystemColors(ResourceDictionary resources)
    {
        SolidColorBrush text = Frozen(ToColor(Palette.Text.Dark)), window = Frozen(ToColor(Palette.Window.Dark)),
            border = Frozen(ToColor(Palette.Border.Dark));
        SolidColorBrush Control(string name) => (SolidColorBrush)resources["End." + name];
        resources[SystemColors.WindowBrushKey] = window;
        resources[SystemColors.WindowTextBrushKey] = text;
        resources[SystemColors.ControlBrushKey] = Control("ControlBack");
        resources[SystemColors.ControlTextBrushKey] = text;
        resources[SystemColors.ControlLightBrushKey] = Control("ControlHover");
        resources[SystemColors.ControlLightLightBrushKey] = Control("ControlPressed");
        resources[SystemColors.ControlDarkBrushKey] = border;
        resources[SystemColors.ControlDarkDarkBrushKey] = Control("InputBack");
        resources[SystemColors.GrayTextBrushKey] = Control("DisabledText");
        resources[SystemColors.HighlightBrushKey] = Control("Selection");
        resources[SystemColors.HighlightTextBrushKey] = Control("OnAccent");
        resources[SystemColors.InactiveSelectionHighlightBrushKey] = Control("SelectionInactive");
        resources[SystemColors.InactiveSelectionHighlightTextBrushKey] = text;
        resources[SystemColors.HotTrackBrushKey] = Frozen(ToColor(Palette.Accent.Dark));
        resources[SystemColors.MenuBrushKey] = Control("Menu");
        resources[SystemColors.MenuBarBrushKey] = window;
        resources[SystemColors.MenuTextBrushKey] = text;
        resources[SystemColors.MenuHighlightBrushKey] = Control("Selection");
        resources[SystemColors.ActiveBorderBrushKey] = border;
        resources[SystemColors.InactiveBorderBrushKey] = border;
        resources[SystemColors.InfoBrushKey] = Control("ControlBack");
        resources[SystemColors.InfoTextBrushKey] = text;
        resources[SystemColors.ControlColorKey] = Control("ControlBack").Color;
        resources[SystemColors.WindowColorKey] = window.Color;
        resources[SystemColors.ControlTextColorKey] = text.Color;
        resources[SystemColors.HighlightColorKey] = Control("Selection").Color;
    }

    private static uint LightOf(PaletteColor color) => color.Light ?? color.Name switch
    {
        "Text" => FromColor(SystemColors.ControlTextColor),
        "Window" => FromColor(SystemColors.WindowColor),
        "Border" => FromColor(SystemColors.ActiveBorderColor),
        "Accent" => FromColor(SystemColors.HighlightColor),
        "AccentBack" => FromColor(SystemColors.HighlightColor) & 0x00FFFFFF | 0x40000000,
        _ => throw new ArgumentException("no system color for " + color.Name),
    };

    private static SolidColorBrush Frozen(Color color)
    {
        var brush = new SolidColorBrush(color);
        brush.Freeze();
        return brush;
    }

    private static Color ToColor(uint argb) => Color.FromArgb((byte)(argb >> 24), (byte)(argb >> 16), (byte)(argb >> 8), (byte)argb);

    private static uint FromColor(Color color) => (uint)color.A << 24 | (uint)color.R << 16 | (uint)color.G << 8 | color.B;

    private const int WM_SETTINGCHANGE = 0x001A, WM_SYSCOLORCHANGE = 0x0015, WM_THEMECHANGED = 0x031A;

    /// Windows says a setting changed ("ImmersiveColorSet" for the app mode, high contrast, the colors): the theme
    /// is read again and applied if it is another one, or again if it is light (its colors are the system's).
    private static IntPtr WindowMessage(IntPtr hwnd, int message, IntPtr wParam, IntPtr lParam, ref bool handled)
    {
        if (message is WM_SETTINGCHANGE or WM_SYSCOLORCHANGE or WM_THEMECHANGED && Application.Current is { } application)
        {
            // After WPF's own handling of the message (its system colors and high contrast).
            application.Dispatcher.BeginInvoke(() =>
            {
                var theme = FromSystem();
                if (theme != Current || theme == AppTheme.Light) Apply(application, theme);
            });
        }
        return IntPtr.Zero;
    }

    // MARK: The title bar (DWM)

    private const int DWMWA_USE_IMMERSIVE_DARK_MODE = 20;
    /// The attribute's number before Windows 10 20H1.
    private const int DWMWA_USE_IMMERSIVE_DARK_MODE_OLD = 19;

    [DllImport("dwmapi.dll")]
    private static extern int DwmSetWindowAttribute(IntPtr hwnd, int attribute, ref int value, int size);

    /// The window's title bar (and its frame) dark or light, with the theme.
    public static void SetTitleBar(Window window)
    {
        var handle = new WindowInteropHelper(window).Handle;
        if (handle == IntPtr.Zero) return;
        var on = Current == AppTheme.Dark ? 1 : 0;
        if (DwmSetWindowAttribute(handle, DWMWA_USE_IMMERSIVE_DARK_MODE, ref on, sizeof(int)) != 0)
            DwmSetWindowAttribute(handle, DWMWA_USE_IMMERSIVE_DARK_MODE_OLD, ref on, sizeof(int));
    }
}
