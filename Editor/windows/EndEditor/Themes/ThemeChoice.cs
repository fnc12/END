namespace EndEditor.Themes;

/// The look of the client: Windows' own light controls, or the dark ones of DarkControls.xaml.
public enum AppTheme
{
    Light,
    Dark,
}

/// Which theme the client shows for the Windows app theme (Settings > Personalization > Colors > "Choose your
/// app mode"), like the macOS client that follows the system appearance. No WPF here: the tests check it alone.
public static class ThemeChoice
{
    /// Where Windows keeps the app mode: AppsUseLightTheme (DWORD) under HKEY_CURRENT_USER.
    public const string RegistryKey = @"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize";
    public const string RegistryValue = "AppsUseLightTheme";

    /// The theme for AppsUseLightTheme's value (null: no value, as on Windows before 10 1809) and high contrast.
    /// Dark only for a DWORD 0; anything else is Windows' default, light. A high contrast theme has its own colors,
    /// which only the system controls follow: the client keeps those then, dark mode or not.
    public static AppTheme Choose(object? appsUseLightTheme, bool highContrast)
    {
        if (highContrast) return AppTheme.Light;
        return appsUseLightTheme is int value && value == 0 ? AppTheme.Dark : AppTheme.Light;
    }
}
