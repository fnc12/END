using System.Windows;

namespace EndEditor.Themes;

/// The dark theme's control templates (DarkControls.xaml); Theme adds its colors (End.<Name>, the system color keys)
/// and merges it into the application's resources while Windows is in dark mode.
public partial class DarkControls : ResourceDictionary
{
    public DarkControls()
    {
        InitializeComponent();
    }
}
