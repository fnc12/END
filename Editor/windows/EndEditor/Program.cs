using System.IO;
using System.Windows;
using EndEditor.Core;
using EndEditor.Themes;

namespace EndEditor;

public static class Program
{
    /// `END Editor.exe [--play-app <game exe>]` opens the last Zero Hour folder (or the one END remembers, the
    /// installers' or Steam's; with none it asks where it is); --play-app
    /// sets the game Play starts (kept by the core, like the Play settings' Game app).
    /// `END Editor.exe --find-game` prints the Zero Hour folder a start opens and exits (3: none).
    /// `END Editor.exe --ui-check <zh> <base> <map path> <template> <save name> <game exe> <out.txt>` drives the
    /// real window through UI Automation and posted input (UICheck.cs); the exit code is the number
    /// of failed checks.
    [STAThread]
    public static int Main(string[] args)
    {
        // The store is read with the pinned SQLite only (Core/PinnedSqlite.cs); refuse any other.
        try
        {
            EndEditor.Core.PinnedSqlite.Use();
        }
        catch (Exception error)
        {
            Console.Error.WriteLine("END Editor: " + error.Message);
            if (args.Length == 0) MessageBox.Show(error.Message, "END Editor", MessageBoxButton.OK, MessageBoxImage.Error);
            return 1;
        }
        if (args is ["--find-game"])
        {
            var found = GameFolders.InitialGameDir(Settings.Load());
            Console.WriteLine("game folder: " + (found ?? "none"));
            return found != null ? 0 : 3;
        }
        if (Snapshot.RunIfRequested(args) is { } snapshot) return snapshot;
        // The core's thread reads a map's blobs (tens of MB of large arrays): no blocking full
        // collections that would stop the UI thread too, only background ones.
        System.Runtime.GCSettings.LatencyMode = System.Runtime.GCLatencyMode.SustainedLowLatency;
        var app = new Application { ShutdownMode = ShutdownMode.OnMainWindowClose };
        var check = UICheck.Parse(args);
        // The games a check starts with Play inherit GENERALSX_NO_AUDIO=1 and stay silent (the game's -noaudio).
        if (check != null) Environment.SetEnvironmentVariable("GENERALSX_NO_AUDIO", "1");
        // A failure in a view is reported, not a crash that loses the user's edits (the core keeps them).
        app.DispatcherUnhandledException += (_, e) =>
        {
            Console.Error.WriteLine("END Editor: " + e.Exception);
            if (check != null) UICheck.Failures.Add(e.Exception.Message);
            else MessageBox.Show(e.Exception.Message, "END Editor", MessageBoxButton.OK, MessageBoxImage.Error);
            e.Handled = true;
        };
        var editor = new EditorModel(check != null ? Path.Combine(Path.GetTempPath(), "end-editor-ui-check.sqlite") : null);
        var window = new MainWindow(editor);
        // Light or dark like the Windows app theme, now and when it changes (the macOS client follows its system too).
        Theme.Follow(app, window);
        window.Loaded += (_, _) =>
        {
            if (check != null) editor.Start(check.ZeroHour, check.Base);
            else if (!editor.Start()) window.Dispatcher.BeginInvoke(new Action(window.AskForGameFolder));
            var playApp = Array.IndexOf(args, "--play-app");
            if (check == null && playApp >= 0 && playApp + 1 < args.Length) editor.Send(CommandText.Of("play.app", args[playApp + 1]));
            if (check != null) UICheck.Run(check, window);
        };
        window.Closed += (_, _) => editor.Shutdown();
        var code = app.Run(window);
        return check != null ? UICheck.ExitCode : code;
    }
}
