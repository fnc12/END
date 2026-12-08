using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Numerics;
using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Interop;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using EndEditor.Core;
using EndEditor.Render;
using Microsoft.Data.Sqlite;

namespace EndEditor;

public sealed record UICheckRequest(string ZeroHour, string Base, string Map, string Template, string SaveName, string GameApp,
                                    string Output, bool MapObjects = false, bool Scripts = false, string Search = "",
                                    string Multiplayer = "", string Empty = "", bool Triggers = false, bool Polygons = false,
                                    bool MapProperties = false, bool Water = false, bool NewMap = false,
                                    bool Heights = false, bool Textures = false, bool Passability = false);

/// `--ui-check <zh> <base> <map path> <template> <save name> <game exe> <out.txt>`: walks the editor's
/// features through the real window, as a user does: controls through UI Automation (what
/// Narrator uses: Invoke, Toggle, Value, Selection, ExpandCollapse), clicks, drags, the wheel and
/// keys as window messages posted to the map view (the modifiers in the thread's key state, where
/// the view reads them). It never sets model state itself; every check reads what the store and
/// the views show. It runs on a worker thread (a UI Automation client must not block the UI
/// thread it asks). The exit code is the number of failed checks; out.txt lists them.
/// The longest time the UI thread did not run a 10 ms timer: whether the UI kept responding.
public sealed class Heartbeat
{
    private readonly DispatcherTimer timer;
    private readonly Stopwatch clock = Stopwatch.StartNew();
    private double last;
    public double Longest { get; private set; }

    public Heartbeat()
    {
        timer = new DispatcherTimer(TimeSpan.FromMilliseconds(10), DispatcherPriority.Input, (_, _) => Beat(),
                                    Dispatcher.CurrentDispatcher);
        timer.Start();
    }

    private void Beat()
    {
        var now = clock.Elapsed.TotalMilliseconds;
        Longest = Math.Max(Longest, now - last);
        last = now;
    }

    /// After work of the check itself on the UI thread (a UI Automation request): not counted.
    public void Skip() => last = clock.Elapsed.TotalMilliseconds;

    public double Stop()
    {
        timer.Stop();
        return Longest;
    }
}

public static class UICheck
{
    public static int ExitCode;
    /// Exceptions on the UI thread while the check ran (each is a failed check).
    public static readonly System.Collections.Concurrent.ConcurrentBag<string> Failures = [];

    public static UICheckRequest? Parse(string[] args)
    {
        var scenario = Array.IndexOf(args, "--ui-check-mapobjects");
        if (scenario >= 0)
        {
            var a = args[(scenario + 1)..];
            if (a.Length < 6)
            {
                Console.Error.WriteLine("usage: --ui-check-mapobjects <zh> <base> <map path> <save name> <game exe or -> <out.txt>");
                Environment.Exit(2);
            }
            return new UICheckRequest(a[0], a[1], a[2], "AmericaInfantryColonelBurton", a[3], a[4], a[5], true);
        }
        var triggers = Array.IndexOf(args, "--ui-check-triggers");
        if (triggers >= 0)
        {
            var a = args[(triggers + 1)..];
            if (a.Length < 5)
            {
                Console.Error.WriteLine("usage: --ui-check-triggers <zh> <base> <map path> <saved .endmap> <out.txt>");
                Environment.Exit(2);
            }
            return new UICheckRequest(a[0], a[1], a[2], "", "", "-", a[4], Search: a[3], Triggers: true);
        }
        var properties = Array.IndexOf(args, "--ui-check-map-properties");
        if (properties >= 0)
        {
            var a = args[(properties + 1)..];
            if (a.Length < 5)
            {
                Console.Error.WriteLine("usage: --ui-check-map-properties <zh> <base> <map path> <saved .endmap> <out.txt>");
                Environment.Exit(2);
            }
            return new UICheckRequest(a[0], a[1], a[2], "", "", "-", a[4], Search: a[3], MapProperties: true);
        }
        var water = Array.IndexOf(args, "--ui-check-water");
        if (water >= 0)
        {
            var a = args[(water + 1)..];
            if (a.Length < 4)
            {
                Console.Error.WriteLine("usage: --ui-check-water <zh> <base> <map path> <out.txt>");
                Environment.Exit(2);
            }
            return new UICheckRequest(a[0], a[1], a[2], "", "", "-", a[3], Water: true);
        }
        var heights = Array.IndexOf(args, "--ui-check-heights");
        if (heights >= 0)
        {
            var a = args[(heights + 1)..];
            if (a.Length < 4)
            {
                Console.Error.WriteLine("usage: --ui-check-heights <zh> <base> <map path> <out.txt>");
                Environment.Exit(2);
            }
            return new UICheckRequest(a[0], a[1], a[2], "", "", "-", a[3], Heights: true);
        }
        var textures = Array.IndexOf(args, "--ui-check-textures");
        if (textures >= 0)
        {
            var a = args[(textures + 1)..];
            if (a.Length < 4)
            {
                Console.Error.WriteLine("usage: --ui-check-textures <zh> <base> <map path> <out.txt>");
                Environment.Exit(2);
            }
            return new UICheckRequest(a[0], a[1], a[2], "", "", "-", a[3], Textures: true);
        }
        var passability = Array.IndexOf(args, "--ui-check-passability");
        if (passability >= 0)
        {
            var a = args[(passability + 1)..];
            if (a.Length < 4)
            {
                Console.Error.WriteLine("usage: --ui-check-passability <zh> <base> <map path> <out.txt>");
                Environment.Exit(2);
            }
            return new UICheckRequest(a[0], a[1], a[2], "", "", "-", a[3], Passability: true);
        }
        var newMap = Array.IndexOf(args, "--ui-check-new-map");
        if (newMap >= 0)
        {
            var a = args[(newMap + 1)..];
            if (a.Length < 4)
            {
                Console.Error.WriteLine("usage: --ui-check-new-map <zh> <base> <name> <out.txt>");
                Environment.Exit(2);
            }
            return new UICheckRequest(a[0], a[1], "", "", a[2], "-", a[3], NewMap: true);
        }
        var polygons = Array.IndexOf(args, "--ui-check-polygons");
        if (polygons >= 0)
        {
            var a = args[(polygons + 1)..];
            if (a.Length < 4)
            {
                Console.Error.WriteLine("usage: --ui-check-polygons <zh> <base> <map path> <out.txt>");
                Environment.Exit(2);
            }
            return new UICheckRequest(a[0], a[1], a[2], "", "", "-", a[3], Polygons: true);
        }
        var scripts = Array.IndexOf(args, "--ui-check-scripts");
        if (scripts >= 0)
        {
            var a = args[(scripts + 1)..];
            if (a.Length < 7)
            {
                Console.Error.WriteLine("usage: --ui-check-scripts <zh> <base> <campaign map path> <search text> <multiplayer map path> " +
                                        "<path of a map without scripts> <out.txt>");
                Environment.Exit(2);
            }
            return new UICheckRequest(a[0], a[1], a[2], "", "", "-", a[6], Scripts: true, Search: a[3], Multiplayer: a[4], Empty: a[5]);
        }
        var at = Array.IndexOf(args, "--ui-check");
        if (at < 0) return null;
        var v = args[(at + 1)..];
        if (v.Length < 7)
        {
            Console.Error.WriteLine("usage: --ui-check <zh> <base> <map path> <template> <save name> <game exe> <out.txt>");
            Environment.Exit(2);
        }
        return new UICheckRequest(v[0], v[1], v[2], v[3], v[4], v[5], v[6]);
    }

    public static void Run(UICheckRequest request, MainWindow window)
    {
        var check = new Checker(request, window);
        var thread = new Thread(check.Run) { IsBackground = true, Name = "ui-check" };
        thread.SetApartmentState(ApartmentState.MTA);
        thread.Start();
    }

    private sealed class Checker(UICheckRequest request, MainWindow window)
    {
        private readonly Dispatcher ui = window.Dispatcher;
        private readonly List<string> lines = [];
        private int failed, passed;
        private readonly Stopwatch clock = Stopwatch.StartNew();
        private EditorModel Editor => window.Editor;
        private IntPtr mainHandle;
        private IntPtr mapHandle;

        private void Log(string line)
        {
            var text = $"[{clock.Elapsed.TotalSeconds,7:0.0}] {line}";
            lock (lines) lines.Add(text);
            Console.WriteLine(text);
            File.WriteAllLines(request.Output, lines);
        }

        private bool Check(string what, bool ok)
        {
            if (ok) ++passed;
            else ++failed;
            Log((ok ? "ok   " : "FAIL ") + what);
            return ok;
        }

        private T Ui<T>(Func<T> work) => ui.Invoke(work);
        private void Ui(Action work) => ui.Invoke(work);

        /// Lets the UI thread run what was posted and render.
        private void Settle(int ms = 150)
        {
            Thread.Sleep(ms);
            ui.Invoke(() => { }, DispatcherPriority.ApplicationIdle);
        }

        private bool Wait(string what, Func<bool> done, double seconds = 120)
        {
            var start = Stopwatch.StartNew();
            while (!Ui(done))
            {
                if (start.Elapsed.TotalSeconds > seconds) return Check("timeout: " + what, false);
                Thread.Sleep(100);
            }
            return true;
        }

        // MARK: UI Automation

        private AutomationElement? Find(string id, double seconds = 5)
        {
            var condition = new PropertyCondition(AutomationElement.AutomationIdProperty, id);
            var start = Stopwatch.StartNew();
            do
            {
                // The app's windows: the main one, pop-ups, the save sheet (found by their handles: the
                // desktop's element is not this session's in every window station).
                foreach (var handle in TopWindows())
                {
                    AutomationElement top;
                    try
                    {
                        top = AutomationElement.FromHandle(handle);
                    }
                    catch (ElementNotAvailableException)
                    {
                        continue;
                    }
                    if (top.Current.AutomationId == id) return top;
                    if (top.FindFirst(TreeScope.Descendants, condition) is { } inside) return inside;
                }
                Thread.Sleep(100);
            } while (start.Elapsed.TotalSeconds < seconds);
            Log($"     (no {id} in {string.Join(", ", TopWindows().Select(h => { try { var e = AutomationElement.FromHandle(h); return $"'{e.Current.Name}'/{e.Current.ClassName}"; } catch (Exception) { return h.ToString(); } }))})");
            return null;
        }

        private delegate bool EnumWindowsProc(IntPtr hwnd, IntPtr parameter);
        [DllImport("user32.dll")] private static extern bool EnumWindows(EnumWindowsProc callback, IntPtr parameter);
        [DllImport("user32.dll")] private static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint process);
        [DllImport("user32.dll")] private static extern bool IsWindowVisible(IntPtr hwnd);

        /// The visible top-level windows of this process, the main window first.
        private List<IntPtr> TopWindows()
        {
            var result = new List<IntPtr> { mainHandle };
            EnumWindows((hwnd, _) =>
            {
                GetWindowThreadProcessId(hwnd, out var process);
                if (process == Environment.ProcessId && hwnd != mainHandle && IsWindowVisible(hwnd)) result.Add(hwnd);
                return true;
            }, IntPtr.Zero);
            return result;
        }

        private AutomationElement? FindByName(AutomationElement root, string name) =>
            root.FindFirst(TreeScope.Descendants, new PropertyCondition(AutomationElement.NameProperty, name));

        /// The menu that holds each menu item (its items are in the tree only while it is open).
        private static readonly Dictionary<string, string> Menus = new()
        {
            ["menu.zeroHourFolder"] = "File", ["menu.baseFolder"] = "File", ["menu.openMap"] = "File", ["menu.save"] = "File",
            ["menu.saveAs"] = "File", ["menu.undo"] = "Edit", ["menu.redo"] = "Edit", ["menu.copy"] = "Edit", ["menu.paste"] = "Edit",
            ["menu.duplicate"] = "Edit", ["menu.selectAll"] = "Edit", ["menu.delete"] = "Edit", ["menu.play"] = "Map", ["menu.stop"] = "Map",
            ["menu.mapProperties"] = "Map", ["menu.newMap"] = "File",
        };

        /// Opens a menu of the menu bar, as a click on it does.
        private void OpenMenu(string name)
        {
            var menu = AutomationElement.FromHandle(mainHandle).FindFirst(TreeScope.Descendants, new AndCondition(
                new PropertyCondition(AutomationElement.ControlTypeProperty, ControlType.MenuItem),
                new PropertyCondition(AutomationElement.NameProperty, name)));
            if (menu != null && menu.TryGetCurrentPattern(ExpandCollapsePattern.Pattern, out var expand))
            {
                ((ExpandCollapsePattern)expand).Expand();
                Settle();
            }
        }

        private bool Invoke(string id)
        {
            AutomationElement? element;
            if (Menus.TryGetValue(id, out var menuName))
            {
                // A slow machine may not have the menu's items in the tree yet: opened once more.
                OpenMenu(menuName);
                element = Find(id, 3);
                if (element == null)
                {
                    OpenMenu(menuName);
                    element = Find(id, 15);
                }
            }
            else
            {
                element = Find(id);
            }
            if (element == null) return false;
            if (element.TryGetCurrentPattern(InvokePattern.Pattern, out var invoke)) ((InvokePattern)invoke).Invoke();
            else if (element.TryGetCurrentPattern(TogglePattern.Pattern, out var toggle)) ((TogglePattern)toggle).Toggle();
            else if (element.TryGetCurrentPattern(SelectionItemPattern.Pattern, out var select)) ((SelectionItemPattern)select).Select();
            else return false;
            Settle();
            return true;
        }

        private bool? Toggled(string id) =>
            Find(id) is { } element && element.TryGetCurrentPattern(TogglePattern.Pattern, out var toggle)
                ? ((TogglePattern)toggle).Current.ToggleState == ToggleState.On : null;

        /// Opens a pop-up (combo box) and chooses the item showing `label`.
        private bool Choose(string id, string label)
        {
            if (Find(id) is not { } box || !box.TryGetCurrentPattern(ExpandCollapsePattern.Pattern, out var expand)) return false;
            ((ExpandCollapsePattern)expand).Expand();
            Settle();
            var item = FindByName(box, label);
            if (item == null || !item.TryGetCurrentPattern(SelectionItemPattern.Pattern, out var select))
            {
                ((ExpandCollapsePattern)expand).Collapse();
                return false;
            }
            ((SelectionItemPattern)select).Select();
            Settle();
            if (box.TryGetCurrentPattern(ExpandCollapsePattern.Pattern, out var again)) ((ExpandCollapsePattern)again).Collapse();
            Settle();
            return true;
        }

        /// Types into a text field and presses Enter (the field commits on Enter). The Enter goes to the
        /// window the field is in, as a key pressed by a user goes to the active window: posted to the
        /// main window while a dialog's field had the focus, it reached the main window's focused
        /// button too (New Trigger… opened a second, empty dialog).
        private bool Fill(string id, string text, bool enter = true)
        {
            if (Find(id) is not { } field || !field.TryGetCurrentPattern(ValuePattern.Pattern, out var value)) return false;
            field.SetFocus();
            ((ValuePattern)value).SetValue(text);
            Settle();
            if (enter) Key(WindowOf(field), 0x0D);
            Settle();
            return true;
        }

        /// The handle of the app's top-level window that holds `element` (the main window when none does).
        private IntPtr WindowOf(AutomationElement element)
        {
            var walker = TreeWalker.ControlViewWalker;
            for (var node = element; node != null; node = walker.GetParent(node))
            {
                var handle = (IntPtr)node.Current.NativeWindowHandle;
                if (handle != IntPtr.Zero && TopWindows().Contains(handle)) return handle;
            }
            return mainHandle;
        }

        private string Text(string id) => Find(id, 1) is { } element ? element.Current.Name : "";

        /// Selects the list item showing `name` (scrolled into view first: the lists are virtual).
        private bool SelectItem(string listId, string name)
        {
            if (Find(listId) is not { } list) return false;
            AutomationElement? item = null;
            if (list.TryGetCurrentPattern(ItemContainerPattern.Pattern, out var container))
            {
                item = ((ItemContainerPattern)container).FindItemByProperty(null, AutomationElement.NameProperty, name);
                if (item != null && item.TryGetCurrentPattern(VirtualizedItemPattern.Pattern, out var virtualized))
                    ((VirtualizedItemPattern)virtualized).Realize();
            }
            item ??= FindByName(list, name);
            if (item == null || !item.TryGetCurrentPattern(SelectionItemPattern.Pattern, out var select)) return false;
            ((SelectionItemPattern)select).Select();
            Settle();
            return true;
        }

        // MARK: Input

        [DllImport("user32.dll")] private static extern bool PostMessageW(IntPtr hwnd, int msg, IntPtr wParam, IntPtr lParam);
        [DllImport("user32.dll")] private static extern bool GetKeyboardState(byte[] state);
        [DllImport("user32.dll")] private static extern bool SetKeyboardState(byte[] state);
        [DllImport("user32.dll")] private static extern bool ClientToScreen(IntPtr hwnd, ref POINT point);

        [StructLayout(LayoutKind.Sequential)]
        private struct POINT
        {
            public int X, Y;
        }

        private const int VK_SHIFT = 0x10, VK_CONTROL = 0x11, VK_MENU = 0x12;

        /// The UI thread's key state: these modifiers held (what GetKeyState reads in the views).
        private void Hold(params int[] keys)
        {
            Ui(() =>
            {
                var state = new byte[256];
                GetKeyboardState(state);
                foreach (var key in new[] { VK_SHIFT, VK_CONTROL, VK_MENU, 0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5 }) state[key] = 0;
                foreach (var key in keys) state[key] = 0x80;
                SetKeyboardState(state);
            });
        }

        private static IntPtr Pixel(Vector2 p) => (IntPtr)(((int)MathF.Round(p.Y) << 16) | ((int)MathF.Round(p.X) & 0xFFFF));

        private void Post(IntPtr hwnd, int msg, int wParam, IntPtr lParam)
        {
            PostMessageW(hwnd, msg, wParam, lParam);
            Settle(40);
        }

        private void Click(Vector2 p, params int[] modifiers)
        {
            Hold(modifiers);
            Post(mapHandle, 0x0200, 0, Pixel(p));  // WM_MOUSEMOVE
            Post(mapHandle, 0x0201, 1, Pixel(p));  // WM_LBUTTONDOWN
            Post(mapHandle, 0x0202, 0, Pixel(p));  // WM_LBUTTONUP
            Hold();
            Settle();
        }

        private void RightClick(Vector2 p)
        {
            Post(mapHandle, 0x0200, 0, Pixel(p));
            Post(mapHandle, 0x0204, 2, Pixel(p));  // WM_RBUTTONDOWN
            Post(mapHandle, 0x0205, 0, Pixel(p));  // WM_RBUTTONUP
            Settle();
        }

        private void Drag(Vector2 from, Vector2 to, params int[] modifiers)
        {
            Hold(modifiers);
            Post(mapHandle, 0x0200, 0, Pixel(from));
            Post(mapHandle, 0x0201, 1, Pixel(from));
            for (int i = 1; i <= 12; ++i) Post(mapHandle, 0x0200, 1, Pixel(Vector2.Lerp(from, to, i / 12f)));
            Post(mapHandle, 0x0202, 0, Pixel(to));
            Hold();
            Settle();
        }

        private void Wheel(Vector2 p, float notches)
        {
            var point = new POINT { X = (int)p.X, Y = (int)p.Y };
            ClientToScreen(mapHandle, ref point);
            Post(mapHandle, 0x020A, (int)(notches * 120) << 16, (IntPtr)((point.Y << 16) | (point.X & 0xFFFF)));
            Settle();
        }

        /// A key press (virtual key) with modifiers held; Ctrl+letter also posts its control character.
        private void Key(IntPtr hwnd, int key, params int[] modifiers)
        {
            Hold(modifiers);
            Post(hwnd, 0x0100, key, (IntPtr)1);  // WM_KEYDOWN
            Post(hwnd, 0x0101, key, unchecked((IntPtr)0xC0000001));  // WM_KEYUP
            Hold();
            Settle();
        }

        private void Char(char c)
        {
            Post(mapHandle, 0x0102, c, (IntPtr)1);  // WM_CHAR
            Settle();
        }

        // MARK: The map view

        private MapRenderer Renderer => window.MapsScreen.View.Renderer;
        private Vector2 ViewSize => Ui(() => window.MapsScreen.View.Size);
        private Vector2? Shown(Vector3 world) => Ui(() => Renderer.Camera.ViewPoint(world, window.MapsScreen.View.Size));
        private Vector3? GroundAt(Vector2 p) => Ui(() => Renderer.Camera.GroundPoint(p, window.MapsScreen.View.Size, Renderer.Scene));
        private MapObjectItem? Object(long id) => Ui(() => Editor.MapScene.Objects.FirstOrDefault(o => o.Id == id));
        private List<long> Selection => Ui(() => Editor.MapSelection.ToList());
        private int ObjectCount => Ui(() => Editor.MapScene.Objects.Count);

        /// A point of the view on the object, where a click hits it first.
        private Vector2? PointOn(long id)
        {
            return Ui(() =>
            {
                if (Renderer.Object(id) is not { } item) return (Vector2?)null;
                var size = window.MapsScreen.View.Size;
                foreach (var z in new[] { 4f, 6f, 2f, 8f, 10f })
                {
                    if (Renderer.Camera.ViewPoint(item.Position + new Vector3(0, 0, z), size) is not { } middle) continue;
                    // Around its middle too: another object can be in front of that (like the Mac check).
                    for (int radius = 0; radius <= 40; radius += 4)
                    {
                        for (int dx = -radius; dx <= radius; dx += 4)
                        {
                            for (int dy = -radius; dy <= radius; dy += 4)
                            {
                                if (Math.Abs(dx) != radius && Math.Abs(dy) != radius) continue;
                                var p = middle + new Vector2(dx, dy);
                                if (p.X > 2 && p.Y > 2 && p.X < size.X - 2 && p.Y < size.Y - 2 && Renderer.Pick(p, size) == id) return p;
                            }
                        }
                    }
                }
                return null;
            });
        }

        /// A frame of the current view drawn offscreen at the view's size: BGRA rows.
        private (byte[] Pixels, int Width, int Height) Frame() => Ui(() =>
        {
            var size = window.MapsScreen.View.Size;
            int w = (int)size.X, h = (int)size.Y;
            return (Renderer.RenderPixels(w, h, window.MapsScreen.View.Host.Scale), w, h);
        });

        /// One value of a saved END map, read as the database it is (read-only, its own connection).
        private static object? EndMapValue(string path, string sql)
        {
            if (!File.Exists(path)) return null;
            using var connection = new SqliteConnection(new SqliteConnectionStringBuilder
            {
                DataSource = path, Mode = SqliteOpenMode.ReadOnly, Pooling = false
            }.ToString());
            connection.Open();
            using var command = connection.CreateCommand();
            command.CommandText = sql;
            return command.ExecuteScalar();
        }

        private static long EndMapNumber(string path, string sql) => EndMapValue(path, sql) is long number ? number : 0;

        private static string EndMapText(string path, string sql) => EndMapValue(path, sql) as string ?? "";

        private static double Brightness(byte[] pixels, int width, int x0, int y0, int x1, int y1)
        {
            double sum = 0;
            int count = 0;
            for (int y = y0; y < y1; y += 2)
            for (int x = x0; x < x1; x += 2)
            {
                var i = (y * width + x) * 4;
                sum += (pixels[i] + pixels[i + 1] + pixels[i + 2]) / 3.0;
                ++count;
            }
            return count == 0 ? 0 : sum / count;
        }

        /// The share of a label's pixels that have its color.
        private static double Coverage(byte[] pixels, int width, int height, StartLabel label)
        {
            int r = (int)(label.Color >> 16) & 0xFF, g = (int)(label.Color >> 8) & 0xFF, b = (int)label.Color & 0xFF;
            int hits = 0, count = 0;
            for (var y = (int)Math.Max(label.Frame.Top, 0); y < (int)Math.Min(label.Frame.Bottom, height); ++y)
            for (var x = (int)Math.Max(label.Frame.Left, 0); x < (int)Math.Min(label.Frame.Right, width); ++x)
            {
                var i = (y * width + x) * 4;
                ++count;
                if (Math.Abs(pixels[i + 2] - r) < 24 && Math.Abs(pixels[i + 1] - g) < 24 && Math.Abs(pixels[i] - b) < 24) ++hits;
            }
            return count == 0 ? 0 : hits / (double)count;
        }

        private static int Differing(byte[] a, byte[] b)
        {
            int count = 0;
            for (int i = 0; i < Math.Min(a.Length, b.Length); i += 4)
                if (Math.Abs(a[i] - b[i]) + Math.Abs(a[i + 1] - b[i + 1]) + Math.Abs(a[i + 2] - b[i + 2]) > 30) ++count;
            return count;
        }

        public void Run()
        {
            Check($"SQLite: the store is read with the pinned {Native.SqliteVersion} (loaded {PinnedSqlite.Linked})",
                  PinnedSqlite.Linked == Native.SqliteVersion);
            try
            {
                if (request.MapObjects) MapObjectsScenario();
                else if (request.Scripts) ScriptsScenario();
                else if (request.Triggers) TriggersScenario();
                else if (request.Polygons) PolygonsScenario();
                else if (request.Water) WaterScenario();
                else if (request.Heights) HeightsScenario();
                else if (request.Textures) TexturesScenario();
                else if (request.Passability) PassabilityScenario();
                else if (request.NewMap) NewMapScenario();
                else if (request.MapProperties) MapPropertiesScenario();
                else Walk();
            }
            catch (Exception error)
            {
                Check("the check ran to its end: " + error, false);
            }
            foreach (var failure in Failures) Check("no error on the UI thread: " + failure, false);
            Log($"-- {passed} ok, {failed} FAIL");
            ExitCode = failed;
            Ui(() =>
            {
                if (Editor.Play.State == "running") Editor.StopGame();
                window.Close();
            });
        }

        private void Walk()
        {
            mainHandle = Ui(() => new WindowInteropHelper(window).Handle);
            Log($"END Editor --ui-check on {Environment.MachineName}, GPU {Gpu.Shared.AdapterName}{(Gpu.Shared.Software ? " (WARP)" : "")}");

            // Game data.
            Wait("the game data is read", () => Editor.Status.State is "ready" or "error", 300);
            Check($"the game folder is open: {Ui(() => Editor.Status.Message)}",
                  Ui(() => Editor.Status.State == "ready" && Editor.Status.GameDir == request.ZeroHour && Editor.Objects.Count > 1000));
            Check($"the user Maps folder is the game's: {Ui(() => Editor.UserMapsFolder)}",
                  Ui(() => Editor.UserMapsFolder.EndsWith(@"Command and Conquer Generals Zero Hour Data\Maps", StringComparison.OrdinalIgnoreCase)));
            Check("the toolbar's Maps segment is clicked", Invoke("toolbar.mode.Maps") && Ui(() => window.Mode) == "Maps");

            // A big map opens without stopping the UI: its progress shows while the core writes it on its
            // own thread, the UI thread keeps running, and the next map chosen meanwhile is the one shown
            // at the end; the first one's load is dropped.
            var heavy = Ui(() => new[] { "MD_GLA04_INTRO", "GLA07", "MD_CHI05" }
                .Select(n => Editor.Maps.FirstOrDefault(m => string.Equals(m.Name, n, StringComparison.OrdinalIgnoreCase)))
                .FirstOrDefault(m => m != null));
            var nextMap = heavy == null ? null : Ui(() => Editor.Maps.SkipWhile(m => m.Path != heavy.Path).Skip(1).FirstOrDefault());
            if (heavy != null && nextMap != null)
            {
                var beat = Ui(() => new Heartbeat());
                Check($"the big map {heavy.Name} is clicked in the map list", SelectItem("maps.list", heavy.Name));
                Ui(beat.Skip);
                Wait("its loading", () => Editor.MapState == "loading" && Editor.MapLoadingName == Path.GetFileNameWithoutExtension(heavy.Path), 5);
                var bar = Find("map.progress", 2);
                Ui(beat.Skip);
                Check($"it loads with its progress shown ({Ui(() => Editor.MapMessage)}, {Ui(() => Editor.MapProgress) * 100:0}%)",
                      Ui(() => Editor.MapState) == "loading" && bar != null);
                var stillLoading = Ui(() => Editor.MapState) == "loading";
                Check($"the next map {nextMap.Name} is clicked while it still loads", SelectItem("maps.list", nextMap.Name) && stillLoading &&
                      Ui(() => Editor.MapLoadingName) == Path.GetFileNameWithoutExtension(nextMap.Path));
                Ui(beat.Skip);
                var heavyMapShown = false;
                Wait("the next map", () =>
                {
                    if (Editor.MapState == "ready" && Editor.MapScene.Key.StartsWith(heavy.Path + "#")) heavyMapShown = true;
                    return Editor.MapState == "ready" && Editor.MapScene.Key.StartsWith(nextMap.Path + "#") &&
                           Editor.MapModelsLoaded >= Editor.MapModelCount && Renderer.LoadedModelCount >= Editor.MapModels.Count;
                }, 300);
                var longest = Ui(beat.Stop);
                Check($"the next map {nextMap.Name} is shown at the end, {heavy.Name} never was (its load was dropped)",
                      Ui(() => Editor.MapScene.Key.StartsWith(nextMap.Path + "#")) && !heavyMapShown);
                // The VM runs the x64 app emulated, several times slower than a PC; the core's work on the
                // UI thread stopped it for 2.3–2.5 s per map there.
                Check($"the UI thread kept running while they loaded (longest pause {longest:0} ms)", longest < 750);
            }
            else
            {
                Check("the game has a big map to open (MD_GLA04_INTRO, GLA07 or MD_CHI05) and a map after it", false);
            }

            // Open a map from the list, with a search.
            var mapName = Ui(() => Editor.Maps.FirstOrDefault(m => m.Path == request.Map)?.Name ?? "");
            Check($"the map list has {mapName} ({Ui(() => Editor.Maps.Count)} maps)", mapName.Length > 0);
            Check("the map list's search is typed into", Fill("maps.search", mapName, false));
            Check("the search left that map", Ui(() => window.MapsScreen.List.Items.Count) is > 0 and < 10);
            Check($"the map {mapName} is clicked in the map list", SelectItem("maps.list", mapName));
            Wait("the map is ready", () => Editor.MapState == "ready" && Editor.MapScene.Key.StartsWith(request.Map + "#"), 120);
            Wait("its models are loaded", () => Editor.MapModelCount > 0 && Editor.MapModelsLoaded >= Editor.MapModelCount &&
                                                Renderer.LoadedModelCount >= Editor.MapModels.Count, 300);
            mapHandle = Ui(() => window.MapsScreen.View.Host.Window);
            Settle(500);
            var size = ViewSize;
            Check($"the map view is {size.X}x{size.Y} pixels", size.X > 400 && size.Y > 250);

            // Framed: the playable area's middle in the middle of the view.
            var camera = Ui(() => (Renderer.Camera.Target, Renderer.Camera.Distance, Editor.MapScene.Playable));
            var middle = new Vector2((camera.Playable.X + camera.Playable.Z) / 2, (camera.Playable.Y + camera.Playable.W) / 2);
            Check("the map is framed: the camera looks at the playable area's middle",
                  Vector2.Distance(new Vector2(camera.Target.X, camera.Target.Y), middle) < 1 && camera.Distance > 100);

            // Pixels of the framed view.
            var (pixels, width, height) = Frame();
            var terrain = Brightness(pixels, width, width / 4, height / 4, width * 3 / 4, height * 3 / 4);
            Check($"the terrain is drawn, not black (mean brightness {terrain:0})", terrain > 25);
            Ui(() => window.MapsScreen.View.Renderer.ShowModels = false);
            var withoutModels = Frame().Pixels;
            Ui(() => window.MapsScreen.View.Renderer.ShowModels = true);
            var modelPixels = Differing(pixels, withoutModels);
            Check($"models are drawn ({modelPixels} pixels change without them)", modelPixels > 500);

            // Start labels and colors.
            var starts = Ui(() => Editor.MapScene.Objects.Where(o => o.Start > 0).ToList());
            Check($"the map's start waypoints ({starts.Count}) are named Player_N_Start", starts.Count >= 2 &&
                  starts.All(s => s.TemplateName == "Waypoint" || s.Kind == "waypoint"));
            Check($"each start position has its own color: {string.Join(" ", starts.Select(s => $"#{s.Color:X6}"))}",
                  starts.Select(s => s.Color).Distinct().Count() == starts.Count &&
                  starts.All(w => Ui(() => Editor.MapPlayers.FirstOrDefault(p => p.Start == w.Start)?.Color) == w.Color));
            Ui(() => window.MapsScreen.View.Host.RenderNow(true));
            var labels = Ui(() => Renderer.StartLabels.ToList());
            Check($"the framed view has {labels.Count} start labels, each at its waypoint's projected point",
                  labels.Count == starts.Count && labels.All(l =>
                      starts.FirstOrDefault(s => s.Id == l.Object) is { } s && Shown(s.Position + new Vector3(0, 0, 13)) is { } p &&
                      Vector2.Distance(p, l.Anchor) < 1.5f && l.Color == s.Color && l.Start == s.Start));
            var frame = Frame();
            var coverage = labels.Select(l => Coverage(frame.Pixels, frame.Width, frame.Height, l)).ToList();
            Check($"each label is drawn in its start's color ({string.Join(" ", coverage.Select(c => $"{c * 100:0}%"))} of its pixels)",
                  coverage.Count > 0 && coverage.All(c => c > 0.3));
            Check("Markers off is clicked", Invoke("map.showMarkers") && Toggled("map.showMarkers") == false);
            Ui(() => window.MapsScreen.View.Host.RenderNow(true));
            var hidden = Frame();
            var hiddenCoverage = labels.Select(l => Coverage(hidden.Pixels, hidden.Width, hidden.Height, l)).ToList();
            Check($"Markers off: no start labels ({Ui(() => Renderer.StartLabels.Count)}), their pixels gone " +
                  $"({string.Join(" ", hiddenCoverage.Select(c => $"{c * 100:0}%"))})",
                  Ui(() => Renderer.StartLabels.Count) == 0 && hiddenCoverage.Zip(coverage).All(p => p.First < p.Second * 0.5));
            Check("Markers on again", Invoke("map.showMarkers") && Toggled("map.showMarkers") == true);
            Check("the Water checkbox turns it off and on", Invoke("map.showWater") && !Ui(() => Renderer.ShowWater) &&
                                                             Invoke("map.showWater") && Ui(() => Renderer.ShowWater));
            Check("the Models checkbox turns them off and on", Invoke("map.showModels") && !Ui(() => Renderer.ShowModels) &&
                                                                 Invoke("map.showModels") && Ui(() => Renderer.ShowModels));

            // Camera: pan, zoom at the cursor, turn.
            var center = size / 2;
            Vector2 EmptyGround(Vector2 near)
            {
                foreach (var dx in new[] { 0f, 60, -60, 120, -120, 180, -180 })
                foreach (var dy in new[] { 0f, 50, -50, 100, -100 })
                {
                    var p = near + new Vector2(dx, dy);
                    if (Ui(() => Renderer.Hits(p, window.MapsScreen.View.Size).Count) == 0 && GroundAt(p) != null) return p;
                }
                return near;
            }
            var panStart = EmptyGround(center);
            var before = Ui(() => Renderer.Camera.Target);
            var groundBefore = GroundAt(panStart);
            Drag(panStart, panStart + new Vector2(120, 60));
            var after = Ui(() => Renderer.Camera.Target);
            Check($"a drag on empty ground pans the camera ({Vector3.Distance(before, after):0} units)", Vector3.Distance(before, after) > 20);
            var groundAfter = GroundAt(panStart + new Vector2(120, 60));
            Check("the ground under the cursor followed it",
                  groundBefore is { } gb && groundAfter is { } ga && Vector2.Distance(new Vector2(gb.X, gb.Y), new Vector2(ga.X, ga.Y)) <
                  Ui(() => Renderer.Camera.Distance) * 0.05f);
            Check("the pan selected nothing", Selection.Count == 0);
            var zoomAt = new Vector2(size.X * 0.3f, size.Y * 0.55f);
            var underCursor = GroundAt(zoomAt);
            var distance = Ui(() => Renderer.Camera.Distance);
            Wheel(zoomAt, 2);
            var zoomed = Ui(() => Renderer.Camera.Distance);
            var stillUnder = GroundAt(zoomAt);
            Check($"the wheel zooms in ({distance:0} -> {zoomed:0})", zoomed < distance * 0.9f);
            Check($"and keeps the ground under the cursor ({(underCursor is { } u && stillUnder is { } s2 ? Vector3.Distance(u, s2) : -1):0.0} units)",
                  underCursor is { } u1 && stillUnder is { } s1 && Vector2.Distance(new Vector2(u1.X, u1.Y), new Vector2(s1.X, s1.Y)) < 3);
            var labelAnchors = Ui(() => Renderer.StartLabels.Select(l => l.Anchor).ToList());
            Wheel(zoomAt, -2);
            Check("the wheel zooms out again", Math.Abs(Ui(() => Renderer.Camera.Distance) - distance) < distance * 0.05f);
            Ui(() => window.MapsScreen.View.Host.RenderNow(true));
            Check("the start labels moved with the zoom", !Ui(() => Renderer.StartLabels.Select(l => l.Anchor).ToList()).SequenceEqual(labelAnchors));
            var yaw = Ui(() => Renderer.Camera.Yaw);
            var orbitStart = EmptyGround(center);
            Drag(orbitStart, orbitStart + new Vector2(80, 0), VK_MENU);
            Check($"Alt-drag turns the camera (yaw {yaw:0.00} -> {Ui(() => Renderer.Camera.Yaw):0.00})", Math.Abs(Ui(() => Renderer.Camera.Yaw) - yaw) > 0.3f);
            Drag(orbitStart + new Vector2(80, 0), orbitStart, VK_MENU);
            Check("and back", Math.Abs(Ui(() => Renderer.Camera.Yaw) - yaw) < 0.05f);

            // Placing through the picker.
            Check("no object is chosen at start", Ui(() => Editor.MapEditor.TemplateName).Length == 0);
            var placeAt = EmptyGround(center + new Vector2(-40, 30));
            var clickedGround = GroundAt(placeAt);
            var count0 = ObjectCount;
            RightClick(placeAt);
            Check("a right click with no object chosen: the store asks for the picker and holds the right click",
                  Ui(() => Editor.MapEditor.Picker && Editor.MapEditor.Pending != null));
            Check($"the store's note says what to do: {Ui(() => Editor.MapEditor.Note)}", Ui(() => Editor.MapEditor.Note).Length > 0);
            Check("the picker shows", Find("picker.search") != null && Ui(() => window.MapsScreen.Bar.Picker.IsOpen));
            Check($"the picker's search is typed into", Fill("picker.search", request.Template, false));
            Check($"the picker's row {request.Template} is clicked", SelectItem("picker.list", request.Template));
            var placed = Ui(() => Editor.MapScene.Objects.LastOrDefault());
            Check($"the click on the row placed {request.Template}", ObjectCount == count0 + 1 && placed?.TemplateName == request.Template);
            if (placed == null || clickedGround == null) throw new InvalidOperationException("nothing placed");
            Check("at the right-clicked ground point", Vector2.Distance(new Vector2(placed.Position.X, placed.Position.Y),
                                                                         new Vector2(clickedGround.Value.X, clickedGround.Value.Y)) < 1);
            Check("at the terrain height", Math.Abs(placed.Position.Z - Ui(() => Editor.MapScene.GroundHeight(placed.Position.X, placed.Position.Y))) < 0.5f);
            Check("selected, picker closed", Selection.SequenceEqual([placed.Id]) && !Ui(() => Editor.MapEditor.Picker) &&
                                              !Ui(() => window.MapsScreen.Bar.Picker.IsOpen));
            Check("the inspector shows it", Ui(() => window.MapsScreen.Inspector.Children.Count) > 5 &&
                                             Text("inspector.title") == request.Template);
            var players = Ui(() => Editor.MapPlayers.ToList());
            if (players.FirstOrDefault(p => p.Team != Ui(() => Editor.MapEditor.Team)) is { } other)
                Check($"the placement bar's Owner pop-up chose {other.Label}", Choose("placement.owner", other.Label) &&
                                                                               Ui(() => Editor.MapEditor.Team) == other.Team);
            var secondAt = EmptyGround(placeAt + new Vector2(90, 0));
            RightClick(secondAt);
            var second = Ui(() => Editor.MapScene.Objects.LastOrDefault());
            Check("a second right click placed another one", ObjectCount == count0 + 2 && second?.Id != placed.Id);
            if (second == null) throw new InvalidOperationException("no second object");
            Check("owned by the chosen team", second.Owner == Ui(() => Editor.MapEditor.Team));
            Check("only it is selected", Selection.SequenceEqual([second.Id]));
            Check("the bar's angle + is clicked", Invoke("placement.angle.up") && Math.Abs(Ui(() => Editor.MapEditor.Angle) - 15) < 0.01);
            Check("and − again", Invoke("placement.angle.down") && Math.Abs(Ui(() => Editor.MapEditor.Angle)) < 0.01);

            // Select, Shift-click, move.
            if (PointOn(placed.Id) is not { } firstShown) throw new InvalidOperationException("the first object is not in view");
            Click(firstShown, VK_SHIFT);
            Check("Shift-click selected both", Selection.ToHashSet().SetEquals([placed.Id, second.Id]));
            var cameraBefore = Ui(() => Renderer.Camera.Target);
            var p1 = PointOn(placed.Id) ?? firstShown;
            Drag(p1, p1 + new Vector2(70, 25));
            var moved1 = Object(placed.Id)!;
            var moved2 = Object(second.Id)!;
            var d1 = new Vector2(moved1.Position.X - placed.Position.X, moved1.Position.Y - placed.Position.Y);
            var d2 = new Vector2(moved2.Position.X - second.Position.X, moved2.Position.Y - second.Position.Y);
            Check($"the drag moved both by the same offset ({d1.X:0.0}, {d1.Y:0.0})", d1.Length() > 10 && Vector2.Distance(d1, d2) < 0.01f);
            Check("on the ground there", Math.Abs(moved1.Position.Z - Ui(() => Editor.MapScene.GroundHeight(moved1.Position.X, moved1.Position.Y))) < 0.5f);
            Check("the camera did not pan", Ui(() => Renderer.Camera.Target) == cameraBefore);
            Check($"the move is one undo step ({Ui(() => Editor.MapEdit.UndoCount)})", Ui(() => Editor.MapEdit.UndoCount) == 3);

            // Turn with [ ] { }.
            Char(']');
            var turned = Object(placed.Id)!;
            Check("] turned the selection by 15°", Math.Abs(turned.Angle - moved1.Angle - MathF.PI / 12) < 0.001f);
            Char('}');
            Check("} turned it by 1° more", Math.Abs(Object(placed.Id)!.Angle - turned.Angle - MathF.PI / 180) < 0.001f);
            Char('{');
            Char('[');
            Check("{ and [ turned it back", Math.Abs(Object(placed.Id)!.Angle - moved1.Angle) < 0.001f);

            // Copy, paste at the cursor, duplicate, select all, a click on empty ground, Delete, undo, redo.
            Key(mapHandle, 'C', VK_CONTROL);
            Check("Ctrl+C copied 2 objects", Ui(() => Editor.MapEditor.ClipboardCount) == 2);
            var pasteAt = EmptyGround(center + new Vector2(150, -60));
            Post(mapHandle, 0x0200, 0, Pixel(pasteAt));
            var cursor = Ui(() => Editor.CursorGround);
            Check("the cursor's ground point is known", cursor != null);
            var countBeforePaste = ObjectCount;
            Key(mapHandle, 'V', VK_CONTROL);
            var pasted = Selection;
            Check($"Ctrl+V pasted 2 objects, selected", ObjectCount == countBeforePaste + 2 && pasted.Count == 2 && !pasted.Contains(placed.Id));
            var pastedObjects = pasted.Select(Object).OfType<MapObjectItem>().ToList();
            if (pastedObjects.Count == 2 && cursor is { } c)
            {
                var layout = new Vector2(moved2.Position.X - moved1.Position.X, moved2.Position.Y - moved1.Position.Y);
                var copied = new Vector2(pastedObjects[1].Position.X - pastedObjects[0].Position.X, pastedObjects[1].Position.Y - pastedObjects[0].Position.Y);
                Check("with their layout kept", Vector2.Distance(copied, layout) < 0.01f || Vector2.Distance(copied, -layout) < 0.01f);
                var mid = (new Vector2(pastedObjects[0].Position.X, pastedObjects[0].Position.Y) + new Vector2(pastedObjects[1].Position.X, pastedObjects[1].Position.Y)) / 2;
                Check("around the cursor", Vector2.Distance(mid, c) < 1);
            }
            Key(mapHandle, 'D', VK_CONTROL);
            var duplicates = Selection;
            Check("Ctrl+D duplicated them", ObjectCount == countBeforePaste + 4 && duplicates.Count == 2 && !duplicates.Intersect(pasted).Any());
            Key(mapHandle, 'A', VK_CONTROL);
            Check($"Ctrl+A selected all {ObjectCount} objects", Selection.Count == ObjectCount);
            Click(EmptyGround(center + new Vector2(-150, -80)));
            Check("a click on empty ground cleared the selection", Selection.Count == 0);
            var bandPoints = duplicates.Select(id => Ui(() => Renderer.Object(id) is { } o ? Renderer.Camera.ViewPoint(o.Position + new Vector3(0, 0, 5), window.MapsScreen.View.Size) : null)).ToList();
            if (bandPoints.Count == 2 && bandPoints.All(p => p != null))
            {
                var lo = Vector2.Min(bandPoints[0]!.Value, bandPoints[1]!.Value) - new Vector2(25);
                var hi = Vector2.Max(bandPoints[0]!.Value, bandPoints[1]!.Value) + new Vector2(25);
                Drag(lo, hi, VK_SHIFT);
                Check("the Shift-drag band selected the duplicates", duplicates.All(Selection.Contains));
            }
            else
            {
                Check("the duplicates are in view", false);
            }
            var selectedNow = Selection;
            Key(mapHandle, 0x2E);
            Check("Delete removed the selection", selectedNow.Count > 0 && selectedNow.All(id => Object(id) == null));
            Key(mapHandle, 'Z', VK_CONTROL);
            Check("Ctrl+Z brought it back", selectedNow.All(id => Object(id) != null));
            Key(mapHandle, 'Y', VK_CONTROL);
            Check("Ctrl+Y removed it again", selectedNow.All(id => Object(id) == null));
            Check("Edit > Undo is chosen", Invoke("menu.undo"));
            Check("it brought the selection back", selectedNow.All(id => Object(id) != null));

            // The inspector.
            var inspectorClick = PointOn(placed.Id);
            Click(inspectorClick ?? firstShown);
            if (!Selection.SequenceEqual([placed.Id]))
            {
                Settle(1000);
                Log($"     (selection {string.Join(",", Selection)} of {placed.Id} at {inspectorClick?.ToString() ?? "-"}, " +
                    $"hits {string.Join(",", Ui(() => Renderer.Hits(inspectorClick ?? firstShown, window.MapsScreen.View.Size)))}, " +
                    $"gesture '{Ui(() => Editor.MapGesture.Kind)}', note '{Ui(() => Editor.MapEditor.Note)}')");
            }
            Check("a click selected only the first object", Selection.SequenceEqual([placed.Id]));
            Check("height typed into the inspector", Fill("inspector.height", "25"));
            Check("the object is 25 above the ground", Math.Abs(Object(placed.Id)!.Height - 25) < 0.01f);
            Check("angle typed into the inspector", Fill("inspector.angle", "30"));
            Check("the object is turned to 30°", Math.Abs(Object(placed.Id)!.Angle - MathF.PI / 6) < 0.001f);
            Check("the inspector's angle + is clicked", Invoke("inspector.angleUp"));
            Check("it turned the object by 15°", Math.Abs(Object(placed.Id)!.Angle - MathF.PI / 4) < 0.001f);
            MapObjectProperty? Property(string key) => Ui(() => Editor.MapObjectProperties(placed.Id).FirstOrDefault(p => p.Key == key));
            Check("name typed into the inspector", Fill("inspector.name", "UICheck"));
            Check("its objectName is UICheck", Property("objectName")?.Value == "UICheck");
            Check("script typed into the inspector", Fill("inspector.script", "UICheckScript"));
            Check("its objectScriptAttachment is UICheckScript", Property("objectScriptAttachment")?.Value == "UICheckScript");
            Check("health typed into the inspector", Fill("inspector.health", "40"));
            Check("its objectInitialHealth is 40", Property("objectInitialHealth") is { Type: "int", Value: "40" });
            var indestructible = Property("objectIndestructible")?.Value == "true";
            Check("the Indestructible checkbox is clicked", Invoke("inspector.flag.objectIndestructible"));
            Check($"objectIndestructible is {!indestructible}", (Property("objectIndestructible")?.Value == "true") == !indestructible);
            var startOwner = players.FirstOrDefault(p => p.Start == 1);
            Check($"the Owner pop-up lists the start positions: {string.Join(", ", players.Where(p => p.Start > 0).Select(p => p.Label))}",
                  players.Count(p => p.Start > 0) == starts.Count);
            if (startOwner != null)
            {
                Check("the inspector's Owner pop-up chose Start 1", Choose("inspector.owner", "Start 1") && Object(placed.Id)!.Owner == "teamStart1");
                var startWaypoint = starts.FirstOrDefault(s => s.Start == 1);
                Check($"Start 1's object is drawn in Start 1's color #{Object(placed.Id)!.Color:X6} (its waypoint's #{startWaypoint?.Color ?? 0:X6})",
                      Object(placed.Id)!.Color == startOwner.Color && startWaypoint?.Color == startOwner.Color);
            }
            Check("a new property's key typed", Fill("inspector.newKey", "uiCheckKey", false));
            Check("its type chosen in the pop-up", Choose("inspector.newType", "int"));
            Check("its value typed", Fill("inspector.newValue", "7", false));
            Check("Add is clicked", Invoke("inspector.add"));
            Check("the property uiCheckKey is an int 7", Property("uiCheckKey") is { Type: "int", Value: "7" });
            Check("its value field is typed into", Fill("inspector.property.uiCheckKey", "8"));
            Check("uiCheckKey is 8", Property("uiCheckKey")?.Value == "8");
            Check("its remove button is clicked", Invoke("inspector.remove.uiCheckKey"));
            Check("uiCheckKey is removed", Property("uiCheckKey") == null);
            var undoBefore = Ui(() => Editor.MapEdit.UndoCount);
            Check("the bar's Undo is clicked", Invoke("placement.undo"));
            Check("it brought uiCheckKey back", Property("uiCheckKey")?.Value == "8" && Ui(() => Editor.MapEdit.UndoCount) == undoBefore - 1);
            Check("the bar's Redo is clicked", Invoke("placement.redo"));
            Check("it removed it again", Property("uiCheckKey") == null);

            // Waypoints and a road.
            Check("the Waypoint button chose the waypoint tool", Invoke("placement.tool.waypoint") && Ui(() => Editor.MapEditor.Tool) == "waypoint");
            Click(EmptyGround(center + new Vector2(-150, -80)));
            var linksBefore = Ui(() => Editor.MapScene.Links.Count(l => l.Kind == "waypoint"));
            var countBeforeWaypoints = ObjectCount;
            foreach (var offset in new[] { new Vector2(-120, 80), new Vector2(-60, 100), new Vector2(0, 80) })
                RightClick(EmptyGround(center + offset));
            Check("three right clicks placed three waypoints", ObjectCount == countBeforeWaypoints + 3 &&
                                                               Ui(() => Editor.MapScene.Objects.TakeLast(3).All(o => o.Kind == "waypoint")));
            Check("linked into a path", Ui(() => Editor.MapScene.Links.Count(l => l.Kind == "waypoint")) == linksBefore + 2);
            Check("the Road button chose the road tool", Invoke("placement.tool.road") && Ui(() => Editor.MapEditor.Tool) == "road" &&
                                                         Ui(() => Editor.MapEditor.RoadType).Length > 0);
            RightClick(EmptyGround(center + new Vector2(-100, -100)));
            var started = Ui(() => Editor.MapEditor.RoadStart != null);
            Key(mapHandle, 0x1B);
            Check("Esc cancelled a started road", started && Ui(() => Editor.MapEditor.RoadStart == null));
            var countBeforeRoad = ObjectCount;
            RightClick(EmptyGround(center + new Vector2(-100, -100)));
            RightClick(EmptyGround(center + new Vector2(60, -100)));
            Check("the second right click placed the road segment", ObjectCount == countBeforeRoad + 2 &&
                                                                    Ui(() => Editor.MapScene.Links.Any(l => l.Kind == "road")));
            Check("the Bridge button chose the bridge tool", Invoke("placement.tool.bridge") && Ui(() => Editor.MapEditor.Tool) == "bridge");
            Check("the Object button chose the object tool again", Invoke("placement.tool.object") && Ui(() => Editor.MapEditor.Tool) == "object");

            // Save Map As.
            var maps = Ui(() => Editor.UserMapsFolder);
            var target = Path.Combine(maps, request.SaveName, request.SaveName + ".endmap");
            if (File.Exists(target)) File.Delete(target);
            Check("the bar's Save As… is clicked", Invoke("placement.saveAs"));
            Check("the Save Map As sheet shows", Find("save.name") != null);
            Check("its Cancel is clicked", Invoke("save.cancel") && Find("save.name", 1) == null && Ui(() => window.SaveSheet) == null);
            Check("File > Save Map As… is chosen", Invoke("menu.saveAs") && Find("save.name") != null);
            Check("the name is typed", Fill("save.name", request.SaveName, false));
            Check("Save is clicked", Invoke("save.save"));
            Wait("the sheet closes", () => window.SaveSheet == null, 20);
            Check($"saved as {target}", File.Exists(target) && string.Equals(Ui(() => Editor.MapEdit.SavedPath), target, StringComparison.OrdinalIgnoreCase) &&
                                        !Ui(() => Editor.MapEdit.Edited));
            Check("with its 128×128 preview inside, the EA map chunks inside, nothing next to it",
                  EndMapNumber(target, "SELECT length(bytes) FROM map_files WHERE name = 'preview.tga'") == 18 + 128 * 128 * 4 + 26 &&
                  EndMapNumber(target, "SELECT length(bytes) FROM map_chunks WHERE substr(bytes, 1, 4) = CAST('CkMp' AS BLOB)") > 0 &&
                  !File.Exists(Path.ChangeExtension(target, ".map")) && !File.Exists(Path.ChangeExtension(target, ".tga")));
            Check("it is listed in the map list", Wait("the saved map is listed", () => Editor.Maps.Any(m => m.Name == request.SaveName), 10));
            var otherName = request.SaveName + "Other";
            var otherFile = Path.Combine(maps, otherName, otherName + ".endmap");
            Directory.CreateDirectory(Path.GetDirectoryName(otherFile)!);
            File.WriteAllText(otherFile, "someone else's map");
            Click(PointOn(placed.Id) ?? firstShown);
            Key(mapHandle, 0x2E);
            Check("Ctrl+Shift+S opened the sheet", PostShortcut('S', VK_CONTROL, VK_SHIFT) && Find("save.name") != null);
            Fill("save.name", otherName, false);
            Invoke("save.save");
            Check("the sheet asks before it replaces another map", Find("save.conflict") is { } conflict && conflict.Current.Name.Contains("Replace") &&
                                                                   File.ReadAllText(otherFile) == "someone else's map");
            Check("Replace is clicked", Text("save.save") == "Replace" && Invoke("save.save"));
            Wait("the sheet closes", () => window.SaveSheet == null, 20);
            Check("Replace saved over it", new FileInfo(otherFile).Length > 1000);
            foreach (var folder in new[] { Path.GetDirectoryName(otherFile)!, Path.GetDirectoryName(target)! })
                if (Directory.Exists(folder)) Directory.Delete(folder, true);

            // Play.
            Check("the toolbar's Play Settings is clicked", Invoke("toolbar.playSettings") && Ui(() => window.PlaySettings.IsOpen));
            Check("Faction: FactionChina chosen", Choose("play.faction", "FactionChina") && Ui(() => Editor.Play.Faction) == "FactionChina");
            Check("Color: Blue chosen", Choose("play.color", "Blue") && Ui(() => Editor.Play.Color) == "ColorBlue");
            Check("Start position: 2 chosen", Choose("play.start", "2") && Ui(() => Editor.Play.StartPosition) == 2);
            Check("AI opponents: 1 chosen", Choose("play.ai", "1") && Ui(() => Editor.Play.AiCount) == 1);
            Check("the difficulty's Hard is clicked", Invoke("play.difficulty.hard") && Ui(() => Editor.Play.AiDifficulty) == "hard");
            Check("the difficulty's Easy is clicked", Invoke("play.difficulty.easy") && Ui(() => Editor.Play.AiDifficulty) == "easy");
            Check("the game app typed", Fill("play.app", request.GameApp) && Ui(() => Editor.Play.App) == request.GameApp);
            Check($"it starts {Ui(() => Editor.Play.AppResolved)}", Ui(() => Editor.Play.AppResolved) == request.GameApp);
            Ui(() => window.PlaySettings.IsOpen = false);
            Settle();
            // An edit the map was not saved with: Play takes it to the test copy.
            var countBeforePlay = ObjectCount;
            RightClick(EmptyGround(center + new Vector2(30, 90)));
            Check("an object placed after the save: the map is edited", ObjectCount == countBeforePlay + 1 && Ui(() => Editor.MapEdit.Edited));
            var runsBefore = Ui(() => Editor.Play.Runs);
            Check("the toolbar's Play is clicked", Invoke("toolbar.play"));
            var play = Ui(() => Editor.Play);
            Check($"the game runs (pid {play.Pid}): {play.Message}", play.State == "running" && play.Pid > 0 && play.Runs == runsBefore + 1 &&
                                                                     processRuns(play.Pid));
            var testCopy = Path.Combine(maps, "__EditorTest", "__EditorTest.endmap");
            Check("with -testMap on the test copy and the settings",
                  play.Command == string.Join('\t', request.GameApp, "-testMap", testCopy, "-testMapFaction", "FactionChina", "-testMapAI", "1",
                                              "-testMapAIDifficulty", "easy", "-testMapStart", "2", "-testMapColor", "2"));
            Check("the test copy holds the unsaved edits, the map stays edited", File.Exists(testCopy) && Ui(() => Editor.MapEdit.Edited));
            // The real game prints a TEST_MAP line; the core's stand-in game (tests/fake_game.cpp, for a
            // machine without a Windows build of the game) writes the arguments it got to args.txt.
            var argsFile = Path.Combine(Path.GetDirectoryName(request.GameApp)!, "args.txt");
            if (File.Exists(Path.Combine(Path.GetDirectoryName(request.GameApp)!, "fake.cfg")))
            {
                Wait("the stand-in game writes its arguments", () => File.Exists(argsFile) && File.GetLastWriteTime(argsFile) > DateTime.Now.AddMinutes(-1), 20);
                var got = File.Exists(argsFile) ? File.ReadAllLines(argsFile) : [];
                Check($"the game (the core's stand-in) got -testMap on the test copy: {string.Join(" ", got)}",
                      got.Length >= 2 && got[0] == "-testMap" && string.Equals(got[1], testCopy, StringComparison.OrdinalIgnoreCase));
            }
            else
            {
                string? startLine = null;
                Wait("the game prints its TEST_MAP line", () =>
                {
                    startLine = ReadShared(play.LogPath).Split('\n').FirstOrDefault(l => l.Contains("TEST_MAP start"));
                    return startLine != null || Editor.Play.State != "running";
                }, 90);
                Check($"the game started the test copy: {startLine?.Trim() ?? "no TEST_MAP line; " + Ui(() => Editor.Play.Message)}",
                      startLine != null && startLine.Contains("__editortest", StringComparison.OrdinalIgnoreCase));
            }
            var firstPid = play.Pid;
            Check("Ctrl+R started it again", PostShortcut('R', VK_CONTROL) && Wait("the second game", () => Editor.Play.Runs == runsBefore + 2, 20) &&
                                             Ui(() => Editor.Play.State) == "running" && Ui(() => Editor.Play.Pid) != firstPid);
            Check("the first game is closed", !processRuns(firstPid));
            var secondPid = Ui(() => Editor.Play.Pid);
            Settle(3000);
            Check("Map > Stop Game is chosen", Invoke("menu.stop"));
            Wait("the game ends", () => Editor.Play.State != "running", 15);
            Check($"the game ended ({Ui(() => Editor.Play.Message)})", Ui(() => Editor.Play.State) == "exited" && !processRuns(secondPid));
            Check("no game process is left", Process.GetProcessesByName(Path.GetFileNameWithoutExtension(request.GameApp)).Length == 0);

            // Objects mode and the model preview.
            Check("the toolbar's Objects segment is clicked", Invoke("toolbar.mode.Objects") && Ui(() => window.Mode) == "Objects");
            Check("All objects is listed with every object", Ui(() => window.Objects.Sides.Items.Count) > 3);
            // A model that takes long (the first with animations indexes every animation file of the
            // game), then another object chosen while it loads: the UI keeps running, the preview says
            // what loads and ends showing the object chosen last.
            var heavyObject = Ui(() => Editor.Objects.FirstOrDefault(o => o.Name == "AmericaJetSpectreGunship"));
            var otherObject = Ui(() => Editor.Objects.FirstOrDefault(o => o.Name == "SpectreGunshipGattlingCannon"));
            if (heavyObject != null && otherObject != null)
            {
                Check("the object table's search is typed into", Fill("objects.search", "SpectreGunship", false));
                var beat = Ui(() => new Heartbeat());
                // What the preview shows right after the selection (the load runs on the core's thread).
                var loadingShown = Ui(() =>
                {
                    window.Objects.Table.SelectedItem = window.Objects.Table.Items.Cast<ObjectItem>().FirstOrDefault(o => o == heavyObject);
                    return Editor.ModelState == "loading" && Editor.ModelMessage == heavyObject.Model && window.Objects.Preview.ShowsLoading;
                });
                Check($"the row {heavyObject.Name} is selected", SelectRow(heavyObject.Name));
                Ui(beat.Skip);
                Check($"the preview says it loads {heavyObject.Model} with its progress bar", loadingShown);
                Ui(() => window.Objects.Table.SelectedItem = window.Objects.Table.Items.Cast<ObjectItem>().FirstOrDefault(o => o == otherObject));
                Check($"the row {otherObject.Name} is selected while it loads", SelectRow(otherObject.Name));
                var heavyShown = false;
                Wait("the second model", () =>
                {
                    if (Editor.ModelState == "ready" && Editor.Preview.Name == heavyObject.Model) heavyShown = true;
                    return Editor.ModelState == "ready" && Editor.Preview.Name == otherObject.Model;
                }, 60);
                var longest = Ui(beat.Stop);
                Check($"the preview ends showing {otherObject.Model}, not {heavyObject.Model} on the way",
                      Ui(() => Editor.ModelState == "ready" && Editor.Preview.Name == otherObject.Model) && !heavyShown);
                // As above: the first model with animations stopped it for 5.3 s here before.
                Check($"the UI thread kept running while the models loaded (longest pause {longest:0} ms)", longest < 500);
            }
            else
            {
                Check("the objects AmericaJetSpectreGunship and SpectreGunshipGattlingCannon are listed", false);
            }
            Check("the object table's search is typed into", Fill("objects.search", request.Template, false));
            Check($"the search left {Ui(() => window.Objects.Table.Items.Count)} rows", Ui(() => window.Objects.Table.Items.Count) is > 0 and < 50);
            Ui(() => window.Objects.Table.SelectedItem = window.Objects.Table.Items.Cast<ObjectItem>().FirstOrDefault(o => o.Name == request.Template));
            Check($"its row {request.Template} is selected", SelectRow(request.Template));
            var templateModel = Ui(() => Editor.Objects.First(o => o.Name == request.Template).Model);
            Wait("the preview loads", () => Editor.ModelState is "ready" or "error" && Editor.Preview.Name == templateModel &&
                                            window.Objects.Preview.Renderer.PartCount > 0, 60);
            Check($"the preview shows its model ({Ui(() => Editor.Preview.Parts.Count)} parts, {Ui(() => Editor.Animations.Count)} animations)",
                  Ui(() => Editor.Preview.Parts.Count) > 0);
            Check($"the details show its source {Text("objects.source")}", Ui(() => Editor.Objects.First(o => o.Name == request.Template).SourceFile).Length > 0);
            var previewPixels = Ui(() => window.Objects.Preview.Renderer.RenderPixels(400, 300));
            var background = Brightness(previewPixels, 400, 0, 0, 40, 40);
            var modelBrightness = Brightness(previewPixels, 400, 150, 100, 250, 200);
            Check($"the model is drawn in the preview (middle {modelBrightness:0} vs corner {background:0})", Math.Abs(modelBrightness - background) > 8);
            var animation = Ui(() => Editor.Animations.FirstOrDefault());
            if (animation != null)
            {
                Check($"the animation pop-up chose {animation}", Choose("preview.animation", animation));
                Wait("the animation loads", () => Editor.Preview.Animation == animation, 20);
                Check($"the preview plays it ({Ui(() => Editor.Preview.FrameCount)} frames)", Ui(() => Editor.Preview.FrameCount) > 1);
                var playing = Ui(() => window.Objects.Preview.Renderer.Playback.Playing);
                Check("play/pause is clicked", Invoke("preview.playPause") && Ui(() => window.Objects.Preview.Renderer.Playback.Playing) == !playing);
                Invoke("preview.playPause");
            }
            var hiddenParts = Ui(() => window.Objects.Preview.Renderer.Playback.ShowHidden);
            Check("Hidden parts is clicked", Invoke("preview.hiddenParts") && Ui(() => window.Objects.Preview.Renderer.Playback.ShowHidden) == !hiddenParts);
            Check("the game folder is still the one opened", Ui(() => Editor.Status.GameDir) == request.ZeroHour);
            MapObjects();
            Ui(() => window.SetMode("Maps"));
        }

        /// The open map's own objects (README "Map objects"): the template copied to the map through the
        /// detail pane's buttons and its name prompt, its scale, cost and tint typed in, the sidebar's
        /// "This map" entry, the map.ini text, then the copy deleted again.
        private void MapObjects()
        {
            if (!Ui(() => Editor.CanEditMap))
            {
                Check("a map is open for the map objects", false);
                return;
            }
            const string copy = "UICheckCopy";
            // The button opens a modal prompt: pressed from another thread, the prompt is driven from here.
            var pressed = Task.Run(() => Invoke("mapobj.copy"));
            Check("Copy to This Map… opened the name prompt", Find("mapobj.namePrompt.name", 30) != null);
            Check($"the copy's name {copy} typed", Fill("mapobj.namePrompt.name", copy, false));
            Check("the prompt's Copy is clicked", Invoke("mapobj.namePrompt.ok"));
            pressed.Wait(10000);
            Check($"the copy {copy} is a map copy of {request.Template}",
                  Wait("the copy", () => Editor.Objects.Any(o => o.Name == copy && o.Layer == "copy" && o.Parent == request.Template), 20));
            Check("the sidebar lists This map", Ui(() => window.Objects.Sides.Items.Cast<Views.SideEntry>().Any(e => e.Side == Views.SideEntry.MapLayer)));
            Check("the search is typed into", Fill("objects.search", copy, false));
            Ui(() => window.Objects.Table.SelectedItem = window.Objects.Table.Items.Cast<ObjectItem>().FirstOrDefault(o => o.Name == copy));
            Check($"its row {copy} is selected", SelectRow(copy));
            Check("its badge says Map copy", Find("mapobj.badge") != null);
            Check("Scale 2 typed", Fill("mapobj.scale", "2") &&
                                   Wait("the scale", () => Editor.Objects.Any(o => o.Name == copy && Math.Abs(o.Scale - 2) < 0.001), 10));
            Check("the preview draws it at scale 2", Math.Abs(Ui(() => window.Objects.Preview.Renderer.Playback.Scale) - 2) < 0.001);
            // One history with the map: the typed scale is one step, undone and redone like a placement.
            var undoAfterScale = Ui(() => Editor.MapEdit.UndoCount);
            Check("This map's Undo is clicked", Invoke("mapobj.undo") &&
                                                Wait("the scale undone", () => Editor.Objects.Any(o => o.Name == copy && Math.Abs(o.Scale - 1) < 0.001), 10));
            Check("one step: the copy is still there, unscaled", Ui(() => Editor.MapEdit.UndoCount) == undoAfterScale - 1 &&
                                                                 !Ui(() => Editor.Layer.IniText).Contains("Scale = 2.0"));
            Check("Edit > Redo is chosen", Invoke("menu.redo") &&
                                           Wait("the scale redone", () => Editor.Objects.Any(o => o.Name == copy && Math.Abs(o.Scale - 2) < 0.001), 10));
            Check("Build cost 3000 typed", Fill("mapobj.buildCost", "3000") &&
                                           Wait("the cost", () => Editor.Objects.Any(o => o.Name == copy && o.BuildCost == 3000), 10));
            Check("tint G 0.3 typed", Fill("mapobj.tint.G.value", "0.3") &&
                                      Wait("the tint", () => Editor.Objects.Any(o => o.Name == copy && Math.Abs(o.Tint.Y - 0.3f) < 0.001), 10));
            Check("the preview is tinted", Math.Abs(Ui(() => window.Objects.Preview.Renderer.Playback.Tint.Y) - 0.3f) < 0.001);
            var ini = Ui(() => Editor.Layer.IniText);
            Check("map.ini has the reskin and its changes", ini.Contains($"ObjectReskin {copy} {request.Template}") && ini.Contains("Scale = 2.0") &&
                                                           ini.Contains("BuildCost = 3000") && ini.Contains("ColorTint = R:1.0 G:0.3 B:1.0"));
            Check("Delete from Map is clicked", Invoke("mapobj.delete") &&
                                                Wait("the copy goes", () => Editor.Objects.All(o => o.Name != copy), 10));
            Check("map.ini is empty again", Ui(() => !Editor.Layer.IniText.Contains(copy)));
            Fill("objects.search", request.Template, false);
        }

        // MARK: Screenshots

        [DllImport("user32.dll")] private static extern IntPtr GetDC(IntPtr hwnd);
        [DllImport("user32.dll")] private static extern int ReleaseDC(IntPtr hwnd, IntPtr dc);
        [DllImport("user32.dll")] private static extern bool GetWindowRect(IntPtr hwnd, out RECT rect);
        [DllImport("gdi32.dll")] private static extern IntPtr CreateCompatibleDC(IntPtr dc);
        [DllImport("gdi32.dll")] private static extern IntPtr CreateCompatibleBitmap(IntPtr dc, int width, int height);
        [DllImport("gdi32.dll")] private static extern IntPtr SelectObject(IntPtr dc, IntPtr bitmap);
        [DllImport("gdi32.dll")] private static extern bool BitBlt(IntPtr dest, int x, int y, int w, int h, IntPtr src, int sx, int sy, int rop);
        [DllImport("gdi32.dll")] private static extern bool DeleteObject(IntPtr bitmap);
        [DllImport("gdi32.dll")] private static extern bool DeleteDC(IntPtr dc);

        [StructLayout(LayoutKind.Sequential)]
        private struct RECT
        {
            public int Left, Top, Right, Bottom;
        }

        /// The app's windows as they are on the screen (the map view's Direct3D content and an open
        /// dialog or menu too), saved as shots/<name>.png next to the report: what a user sees then.
        private void Shot(string name)
        {
            Settle(800);
            var path = Path.Combine(Path.GetDirectoryName(Path.GetFullPath(request.Output))!, "shots", name + ".png");
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            var windows = TopWindows();
            // The map view's Direct3D swap chain is not in what the screen capture gets in the VM (it
            // keeps an old frame there): its area is the frame the view draws, rendered offscreen.
            var mapShown = Ui(() => window.Mode) == "Maps" && mapHandle != IntPtr.Zero;
            var map = mapShown ? Frame() : default;
            var composedAt = "";
            var saved = Ui(() =>
            {
                if (!GetWindowRect(mainHandle, out var rect)) return false;
                foreach (var handle in windows)
                {
                    if (handle == mainHandle || !GetWindowRect(handle, out var top)) continue;
                    rect.Left = Math.Min(rect.Left, top.Left);
                    rect.Top = Math.Min(rect.Top, top.Top);
                    rect.Right = Math.Max(rect.Right, top.Right);
                    rect.Bottom = Math.Max(rect.Bottom, top.Bottom);
                }
                int w = rect.Right - rect.Left, h = rect.Bottom - rect.Top;
                if (w <= 0 || h <= 0) return false;
                var screen = GetDC(IntPtr.Zero);
                var memory = CreateCompatibleDC(screen);
                var bitmap = CreateCompatibleBitmap(screen, w, h);
                var old = SelectObject(memory, bitmap);
                BitBlt(memory, 0, 0, w, h, screen, rect.Left, rect.Top, 0x00CC0020 | 0x40000000);  // SRCCOPY | CAPTUREBLT
                SelectObject(memory, old);
                BitmapSource source = Imaging.CreateBitmapSourceFromHBitmap(bitmap, IntPtr.Zero, Int32Rect.Empty, BitmapSizeOptions.FromEmptyOptions());
                if (mapShown && map.Pixels != null && GetWindowRect(mapHandle, out var view))
                {
                    var composed = new WriteableBitmap(new FormatConvertedBitmap(source, System.Windows.Media.PixelFormats.Bgra32, null, 0));
                    int x = view.Left - rect.Left, y = view.Top - rect.Top;
                    int mw = Math.Min(map.Width, w - x), mh = Math.Min(map.Height, h - y);
                    composedAt = $" (the map view: a {map.Width}x{map.Height} frame at {x},{y} of {w}x{h})";
                    if (x >= 0 && y >= 0 && mw > 0 && mh > 0)
                    {
                        for (var i = 3; i < map.Pixels.Length; i += 4) map.Pixels[i] = 255;
                        composed.WritePixels(new Int32Rect(0, 0, mw, mh), map.Pixels, map.Width * 4, x, y);
                        // The app's pop-ups (the texture palette, a "?") are over the map: as the screen has them.
                        var converted = new FormatConvertedBitmap(source, System.Windows.Media.PixelFormats.Bgra32, null, 0);
                        foreach (var handle in windows)
                        {
                            if (handle == mainHandle || !GetWindowRect(handle, out var top)) continue;
                            int left = Math.Max(top.Left - rect.Left, 0), upper = Math.Max(top.Top - rect.Top, 0);
                            int right = Math.Min(top.Right - rect.Left, w), lower = Math.Min(top.Bottom - rect.Top, h);
                            if (right <= left || lower <= upper) continue;
                            var area = new Int32Rect(left, upper, right - left, lower - upper);
                            var pixels = new byte[area.Width * area.Height * 4];
                            converted.CopyPixels(area, pixels, area.Width * 4, 0);
                            composed.WritePixels(new Int32Rect(0, 0, area.Width, area.Height), pixels, area.Width * 4, area.X, area.Y);
                        }
                    }
                    source = composed;
                }
                DeleteObject(bitmap);
                DeleteDC(memory);
                ReleaseDC(IntPtr.Zero, screen);
                var encoder = new PngBitmapEncoder();
                encoder.Frames.Add(BitmapFrame.Create(source));
                using var file = File.Create(path);
                encoder.Save(file);
                return true;
            });
            Log((saved ? "SHOT " : "no shot ") + path + composedAt);
        }

        // MARK: The owner's scenario

        /// A row of the object table chosen as a user does: the search typed, then the row showing the
        /// name selected (UI Automation's SelectionItem of the DataGrid row).
        private bool ChooseRow(string name)
        {
            if (!Fill("objects.search", name, false)) return false;
            Settle(400);
            if (Find("objects.table") is not { } table) return false;
            var cell = table.FindFirst(TreeScope.Descendants, new PropertyCondition(AutomationElement.NameProperty, name));
            for (var element = cell; element != null; element = TreeWalker.ControlViewWalker.GetParent(element))
            {
                if (element.TryGetCurrentPattern(SelectionItemPattern.Pattern, out var select))
                {
                    ((SelectionItemPattern)select).Select();
                    return SelectRow(name);
                }
            }
            return false;
        }

        /// An item of a list (a picker's object or button) selected by its automation id.
        private bool PickItem(string id)
        {
            if (Find(id) is not { } item || !item.TryGetCurrentPattern(SelectionItemPattern.Pattern, out var select)) return false;
            ((SelectionItemPattern)select).Select();
            Settle();
            return true;
        }

        /// A control that opens a modal window (its ShowDialog blocks the invoke): pressed from another
        /// thread, the window is then driven from here.
        private Task<bool> Press(string id) => Task.Run(() => Invoke(id));

        private ObjectItem? Item(string name) => Ui(() => Editor.Objects.FirstOrDefault(o => o.Name == name));
        private string? SlotOf(string name, int slot) =>
            Ui(() => Editor.Objects.FirstOrDefault(o => o.Name == name) is { } item ? Editor.Slots(item)[slot - 1] : null);
        private string Ini => Ui(() => Editor.Layer.IniText);
        private bool CopyTint(string name, float g) => Ui(() => Editor.Objects.Any(o => o.Name == name && Math.Abs(o.Tint.Y - g) < 0.001));

        /// The share of an area's pixels that are clearly red (the tinted copy) in a frame of the map view.
        private static double Redness(byte[] pixels, int width, int height, Vector2 at, int radius)
        {
            int red = 0, count = 0;
            for (var y = Math.Max((int)at.Y - radius, 0); y < Math.Min((int)at.Y + radius, height); ++y)
            for (var x = Math.Max((int)at.X - radius, 0); x < Math.Min((int)at.X + radius, width); ++x)
            {
                var i = (y * width + x) * 4;
                ++count;
                if (pixels[i + 2] > 60 && pixels[i + 2] > pixels[i + 1] * 2.2 && pixels[i + 2] > pixels[i] * 2.2) ++red;
            }
            return count == 0 ? 0 : red / (double)count;
        }

        /// `--ui-check-mapobjects`: the owner's Red Burton scenario of README "Map objects" with real input
        /// (UI Automation on the real controls, the slot menus and pickers, messages posted to the map
        /// view): the map opened from the list; in the Objects mode Colonel Burton copied to the map with
        /// a name typed; its name in game, scale, tint, cost and both damages typed; Jarmen Kell's vehicle
        /// snipe from a slot's menu; the barracks, Edit for This Map, Build Unit… with the copy; the last
        /// steps undone and redone; the copy placed on the map (drawn scaled and tinted; a tint taken away
        /// and undone there); Save Map As; the map.ini and map.str read back from the disk; every step
        /// undone and redone. Screenshots of the window at the steps (shots/ next to the report).
        private void MapObjectsScenario()
        {
            const string original = "AmericaInfantryColonelBurton", copy = "AmericaInfantryColonelBurtonRed";
            const string source = "GLAInfantryJarmenKell", ability = "Command_GLAInfantryJarmenKellSnipeVehicleAttack";
            const string building = "AmericaBarracks", barracksSet = "AmericaBarracksCommandSet";
            mainHandle = Ui(() => new WindowInteropHelper(window).Handle);
            Log($"END Editor --ui-check-mapobjects on {Environment.MachineName}, GPU {Gpu.Shared.AdapterName}{(Gpu.Shared.Software ? " (WARP)" : "")}");
            Ui(() => window.WindowState = WindowState.Maximized);
            Wait("the game data is read", () => Editor.Status.State is "ready" or "error", 300);
            Check($"the game folder is open: {Ui(() => Editor.Status.Message)}", Ui(() => Editor.Status.State) == "ready");
            var folder = Path.Combine(Ui(() => Editor.UserMapsFolder), request.SaveName);
            if (Directory.Exists(folder)) Directory.Delete(folder, true);

            // Without a map: any object's game values, read-only (the owner's question: where is ChinaCommandCenter's list?).
            Check("the toolbar's Objects segment is clicked", Invoke("toolbar.mode.Objects"));
            Check("the row ChinaCommandCenter is chosen", ChooseRow("ChinaCommandCenter"));
            Check("its game values and command set are shown without a map: slot 1 the dozer, slot 9 the radar upgrade",
                  Find("game.buildCost") != null && Find("mapobj.slot.1") != null && Find("mapobj.slot.9") != null && Find("mapobj.copy", 1) == null &&
                  SlotOf("ChinaCommandCenter", 1) == "Command_ConstructChinaDozer" && SlotOf("ChinaCommandCenter", 9) == "Command_UpgradeChinaRadar");
            Shot("00-china-command-center-no-map");
            Check("the toolbar's Maps segment is clicked", Invoke("toolbar.mode.Maps"));
            var mapName = Ui(() => Editor.Maps.FirstOrDefault(m => m.Path == request.Map)?.Name ?? "");
            Check($"the map list's search is typed into ({mapName})", mapName.Length > 0 && Fill("maps.search", mapName, false));
            Check($"the map {mapName} is clicked in the map list", SelectItem("maps.list", mapName));
            Wait("the map is ready", () => Editor.MapState == "ready" && Editor.MapScene.Key.StartsWith(request.Map + "#"), 180);
            Wait("its models", () => Editor.MapModelsLoaded >= Editor.MapModelCount && Renderer.LoadedModelCount >= Editor.MapModels.Count, 300);
            mapHandle = Ui(() => window.MapsScreen.View.Host.Window);
            var iniAtOpen = Ini;
            var undoAtOpen = Ui(() => Editor.MapEdit.UndoCount);
            Check($"the map is open ({iniAtOpen.Split('\n').Length} lines of its own map.ini)", Ui(() => Editor.MapState) == "ready");

            Check("the toolbar's Objects segment is clicked", Invoke("toolbar.mode.Objects") && Ui(() => window.Mode) == "Objects");
            Check($"the row {original} is chosen", ChooseRow(original));
            Wait("its model", () => Editor.ModelState is "ready" or "error", 60);
            Check("it is a game object: Copy to This Map… and Edit for This Map are shown", Find("mapobj.copy") != null && Find("mapobj.override") != null);
            var prompt = Press("mapobj.copy");
            Check("Copy to This Map… opened the name prompt", Find("mapobj.namePrompt.name", 30) != null);
            Check($"the name {copy} is typed", Fill("mapobj.namePrompt.name", copy, false));
            Shot("01-copy-prompt");
            Check("Copy is clicked", Invoke("mapobj.namePrompt.ok"));
            prompt.Wait(10000);
            Check($"{copy} is a copy of {original} on this map",
                  Wait("the copy", () => Editor.Objects.Any(o => o.Name == copy && o.Layer == "copy" && o.Parent == original), 20));
            Check("its row is chosen", ChooseRow(copy));
            Check("its badge says Map copy", Find("mapobj.badge") != null);

            void Type(string id, string text, string what, Func<bool> done)
            {
                var before = Ui(() => Editor.MapEdit.UndoCount);
                Check($"{what}: \"{text}\" typed", Fill(id, text) && Wait(what, done, 15));
                Check($"{what}: one undo step", Ui(() => Editor.MapEdit.UndoCount) == before + 1);
            }
            Type("mapobj.displayName", "Red Burton", "its name in game", () => Editor.Objects.Any(o => o.Name == copy && o.DisplayText == "Red Burton"));
            Type("mapobj.scale", "2", "scale 2", () => Editor.Objects.Any(o => o.Name == copy && Math.Abs(o.Scale - 2) < 0.001));
            Type("mapobj.tint.G.value", "0.3", "tint G 0.3", () => Editor.Objects.Any(o => o.Name == copy && Math.Abs(o.Tint.Y - 0.3f) < 0.001));
            Type("mapobj.tint.B.value", "0.3", "tint B 0.3", () => Editor.Objects.Any(o => o.Name == copy && Math.Abs(o.Tint.Z - 0.3f) < 0.001));
            Check("tint R is 1", Item(copy)?.Tint.X is > 0.999f and < 1.001f);
            Type("mapobj.buildCost", "3000", "cost 3000", () => Editor.Objects.Any(o => o.Name == copy && o.BuildCost == 3000));
            Type("mapobj.damage.PRIMARY", "250", "primary damage 250 (double)",
                 () => Editor.LayerWeapons.Any(w => w.Object == copy && w.Slot == "PRIMARY" && w.HasDamage && Math.Abs(w.Damage - 250) < 0.01 && w.MapWeapon));
            Type("mapobj.damage.SECONDARY", "500", "secondary damage 500 (double)",
                 () => Editor.LayerWeapons.Any(w => w.Object == copy && w.Slot == "SECONDARY" && w.HasDamage && Math.Abs(w.Damage - 500) < 0.01 && w.MapWeapon));
            Check("the preview draws it at scale 2, tinted", Math.Abs(Ui(() => window.Objects.Preview.Renderer.Playback.Scale) - 2) < 0.001 &&
                                                             Math.Abs(Ui(() => window.Objects.Preview.Renderer.Playback.Tint.Y) - 0.3f) < 0.001);
            Shot("02-copy-fields");

            // Slot 3: its menu, Ability from Another Object…, Jarmen Kell and his vehicle snipe.
            Check("slot 3 is clicked: its menu opens", Invoke("mapobj.slot.3") && Find("mapobj.slot.ability") != null);
            Shot("03-slot-menu");
            var picker = Press("mapobj.slot.ability");
            Check("Ability from Another Object… opened the picker", Find("mapobj.picker.search", 30) != null);
            Check($"{source} is typed into its search", Fill("mapobj.picker.search", source, false));
            Check($"{source} is chosen in the list", PickItem("mapobj.picker." + source));
            Check($"its button {ability} is listed and chosen", PickItem("mapobj.ability.button." + ability));
            Shot("04-ability-picker");
            Check("Choose is clicked", Invoke("mapobj.picker.ok"));
            picker.Wait(10000);
            var snipe = ability + "_TERTIARY";
            Check($"slot 3 of the copy's own command set is {snipe}", Wait("the ability", () => SlotOf(copy, 3) == snipe, 15) &&
                                                                       Item(copy)?.CommandSet != "AmericaInfantryColonelBurtonCommandSet");
            Check("the copy got the sniper rifle as its TERTIARY weapon",
                  Ui(() => Editor.LayerWeapons.Any(w => w.Object == copy && w.Slot == "TERTIARY" && w.Weapon == "GLAJarmenKellVehiclePilotSniperRifle")));
            Check("Burton's own command set is unchanged", SlotOf(original, 3) == null);

            // Purple, like Warcraft III's object editor: the copy's changed fields and slots.
            Check($"the copy's changed fields are the map's (purple): {Item(copy)?.MapChanged}, slots {Item(copy)?.ChangedSlots}",
                  Item(copy) is { } changedCopy && new[] { "display_name", "scale", "tint", "build_cost", "command_set" }.All(changedCopy.Changed) &&
                  !changedCopy.Changed("armor") && changedCopy.SlotChanged(3) && !changedCopy.SlotChanged(1));

            // The barracks: its game values read-only first (its command set as the game has it).
            Check($"the row {building} is chosen", ChooseRow(building));
            Check("its game values are shown read-only: the command set grid with Burton in slot 3, no + yet",
                  Find("game.buildCost") != null && Find("mapobj.slot.3") is { } burtonSlot && burtonSlot.Current.Name.Contains("Slot 3") &&
                  Find("mapobj.add", 1) == null);
            Shot("05-barracks-game-values");
            Check("Edit for This Map is clicked", Invoke("mapobj.override") &&
                  Wait("the override", () => Editor.Objects.Any(o => o.Name == building && o.Layer == "override"), 10));
            var iniWithOverride = Ini;
            // + Add Button > Build Unit…: the copy into the next free slot (5).
            Check("+ Add Button is clicked: its menu opens", Invoke("mapobj.add") && Find("mapobj.add.build") != null);
            Shot("06-add-button-menu");
            var unitPicker = Press("mapobj.add.build");
            Check("Build Unit… opened the picker", Find("mapobj.picker.search", 30) != null);
            Check("the copy is typed into its search", Fill("mapobj.picker.search", copy, false));
            Check("the copy is chosen in the list", PickItem("mapobj.picker." + copy));
            Shot("07-build-unit-picker");
            Check("Choose is clicked", Invoke("mapobj.picker.ok"));
            unitPicker.Wait(10000);
            var build = "Command_Construct" + copy;
            Check($"the next free slot (5) of {barracksSet} builds the copy ({build})", Wait("the build button", () => SlotOf(building, 5) == build, 15));
            Check("the barracks' Burton button stays", SlotOf(building, 3) == "Command_ConstructAmericaInfantryColonelBurton");
            Check($"slot 5 is the map's (purple), slot 3 the game's: {Item(building)?.ChangedSlots}",
                  Item(building) is { } barracks && barracks.SlotChanged(5) && !barracks.SlotChanged(3) && barracks.Changed("command_set"));
            Check("no errors in the map's map.ini", Ui(() => Editor.Layer.ErrorCount) == 0);
            var iniWithBuild = Ini;
            Invoke("mapobj.add");
            var buildAgain = Press("mapobj.add.build");
            Check("+ Build Unit with the copy again is refused: it builds it already (slot 5), nothing changes",
                  Find("mapobj.picker.search", 30) != null && Fill("mapobj.picker.search", copy, false) &&
                  PickItem("mapobj.picker." + copy) && Invoke("mapobj.picker.ok") && buildAgain.Wait(10000) &&
                  Wait("the refusal", () => Editor.MapEditor.NoteKind == "error" && Editor.MapEditor.Note.Contains("already (slot 5)"), 10) &&
                  Ini == iniWithBuild);

            // + Add Button > Command Button…: any button of the game, as it is.
            const string upgradeButton = "Command_UpgradeAmericaAdvancedTraining";
            Check("+ Add Button is clicked again", Invoke("mapobj.add") && Find("mapobj.add.button") != null);
            var buttonPicker = Press("mapobj.add.button");
            Check("Command Button… opened the button picker", Find("mapobj.buttonPicker.search", 30) != null);
            Check("AdvancedTraining is typed into its search", Fill("mapobj.buttonPicker.search", "AdvancedTraining", false));
            Check($"{upgradeButton} is chosen", PickItem("mapobj.buttonPicker." + upgradeButton));
            Shot("08-command-button-picker");
            Check("Choose is clicked", Invoke("mapobj.buttonPicker.ok"));
            buttonPicker.Wait(10000);
            Check($"{upgradeButton} is in the next free slot (9)", Wait("the button", () => SlotOf(building, 9) == upgradeButton, 15));
            var iniWithButton = Ini;
            Shot("09-barracks-plus");

            // Undo and redo: the button, the build button, the override, back and forward, the exact text.
            var undoCount = Ui(() => Editor.MapEdit.UndoCount);
            Check("Edit > Undo undid the command button", Invoke("menu.undo") && Wait("undo", () => Editor.Layer.IniText == iniWithBuild, 10) &&
                                                          SlotOf(building, 9) == null);
            Check("This map's Undo undid the build button", Invoke("mapobj.undo") && Wait("undo", () => Editor.Layer.IniText == iniWithOverride, 10) &&
                                                           SlotOf(building, 5) == null);
            Check($"the core says what was undone: {Ui(() => Editor.MapEditor.Note)}", Ui(() => Editor.MapEditor.Note) == $"Undone: {building} builds {copy}");
            Check("Undo again undid Edit for This Map: the barracks is the game's again", Invoke("mapobj.undo") &&
                  Wait("undo", () => Editor.Objects.Any(o => o.Name == building && o.Layer == ""), 10));
            Check($"three steps undone ({undoCount} -> {Ui(() => Editor.MapEdit.UndoCount)}), three to redo",
                  Ui(() => Editor.MapEdit.UndoCount) == undoCount - 3 && Ui(() => Editor.MapEdit.RedoCount) == 3);
            Shot("10-undone");
            Check("Edit > Redo put Edit for This Map back",
                  Invoke("menu.redo") && Wait("redo", () => Editor.Layer.IniText == iniWithOverride, 10));
            Check("This map's Redo put the build button back", Invoke("mapobj.redo") && Wait("redo", () => Editor.Layer.IniText == iniWithBuild, 10));
            Check("Edit > Redo put the command button back, map.ini as it was", Invoke("menu.redo") &&
                  Wait("redo", () => Editor.Layer.IniText == iniWithButton, 10) && SlotOf(building, 9) == upgradeButton);
            Check("the copy's row is chosen again", ChooseRow(copy));

            // The map view: the copy placed with a right click, drawn at scale 2 and tinted.
            Check("the copy is what a right click places", Wait("the placement template", () => Editor.MapEditor.TemplateName == copy, 10));
            Check("the toolbar's Maps segment is clicked", Invoke("toolbar.mode.Maps"));
            Settle(1000);
            var near = ViewSize / 2;
            foreach (var dx in new[] { 0f, 80, -80, 160, -160 })
            {
                var p = ViewSize / 2 + new Vector2(dx, 0);
                if (Ui(() => Renderer.Hits(p, window.MapsScreen.View.Size).Count) == 0 && GroundAt(p) != null)
                {
                    near = p;
                    break;
                }
            }
            var count = ObjectCount;
            RightClick(near);
            Check("a right click placed the copy", Wait("the placed copy", () => Editor.MapScene.Objects.Any(o => o.TemplateName == copy), 10) &&
                                                   ObjectCount == count + 1);
            var placed = Ui(() => Editor.MapScene.Objects.FirstOrDefault(o => o.TemplateName == copy));
            if (placed == null) return;
            Wait("its model", () => Renderer.LoadedModelCount >= Editor.MapModels.Count, 60);
            var drawn = Ui(() => Renderer.Object(placed.Id));
            Check($"the map view draws it at scale {drawn?.Scale} with tint {drawn?.Tint}",
                  drawn != null && Math.Abs(drawn.Scale - 2) < 0.001 && Math.Abs(drawn.Tint.X - 1) < 0.001 && Math.Abs(drawn.Tint.Y - 0.3f) < 0.001 &&
                  Math.Abs(drawn.Tint.Z - 0.3f) < 0.001);
            // Closer, with the wheel at the copy (as a user zooms in to look at it).
            var farAway = Ui(() => Renderer.Camera.Distance);
            for (int i = 0; i < 9; ++i)
                if (Shown(placed.Position) is { } at) Wheel(at, 2);
            Settle(800);
            Check($"the wheel at the copy zoomed in ({farAway:0} -> {Ui(() => Renderer.Camera.Distance):0})", Ui(() => Renderer.Camera.Distance) < farAway * 0.3f);
            var point = Shown(placed.Position + new Vector3(0, 0, 12)) ?? ViewSize / 2;
            var tinted = Frame();
            var redTinted = Redness(tinted.Pixels, tinted.Width, tinted.Height, point, 40);
            Shot("11-map-scaled-tinted");
            // The tint taken away in the Objects mode, then undone with Ctrl+Z on the map view.
            Check("the Objects segment is clicked", Invoke("toolbar.mode.Objects"));
            Check("the tint's None is clicked", Invoke("mapobj.tint.none") && Wait("no tint", () => CopyTint(copy, 1), 10));
            Check("the Maps segment is clicked", Invoke("toolbar.mode.Maps"));
            Settle(800);
            var plain = Frame();
            var redPlain = Redness(plain.Pixels, plain.Width, plain.Height, point, 40);
            var changed = Differing(tinted.Pixels, plain.Pixels);
            Check($"without the tint the copy is drawn in its own colors (red share {redTinted:0.000} -> {redPlain:0.000}, {changed} pixels differ; " +
                  $"drawn tint {Ui(() => Renderer.Object(placed.Id)?.Tint)}, the store's {Ui(() => Editor.MapScene.Objects.FirstOrDefault(o => o.Id == placed.Id)?.Tint)}, " +
                  $"map objects revision {Ui(() => Editor.MapScene.ObjectsRevision)} / {Ui(() => Renderer.Scene.ObjectsRevision)})",
                  Ui(() => Renderer.Object(placed.Id)?.Tint.Y) is > 0.999f && changed > 20 && redTinted > redPlain);
            Shot("12-map-no-tint");
            Check("Ctrl+Z on the map view undid it", PostShortcut('Z', VK_CONTROL) && Wait("the tint back", () => CopyTint(copy, 0.3f), 10));
            Settle(800);
            var again = Frame();
            var left = Differing(tinted.Pixels, again.Pixels);
            Check($"the map view draws it tinted again ({left} pixels differ from the first tinted frame, {changed} without the tint)",
                  Ui(() => Renderer.Object(placed.Id)?.Tint.Y) is > 0.299f and < 0.301f && left < changed / 4 + 10);
            Check("Ctrl+Y redid it, Ctrl+Z undid it again", PostShortcut('Y', VK_CONTROL) && Wait("no tint", () => CopyTint(copy, 1), 10) &&
                                                            PostShortcut('Z', VK_CONTROL) && Wait("tint", () => CopyTint(copy, 0.3f), 10));
            Check("Ctrl+Z again undid the placement, Ctrl+Y put it back",
                  PostShortcut('Z', VK_CONTROL) && Wait("unplaced", () => Editor.MapScene.Objects.All(o => o.TemplateName != copy), 10) &&
                  PostShortcut('Y', VK_CONTROL) && Wait("placed", () => Editor.MapScene.Objects.Any(o => o.TemplateName == copy), 10));
            Check("map.ini is the text it had with the barracks' new buttons", Ini == iniWithButton);
            Shot("13-map-undo-redo");

            // Save Map As, then the files on the disk.
            Check("File > Save Map As… is chosen", Invoke("menu.saveAs") && Find("save.name") != null);
            Check("the name is typed", Fill("save.name", request.SaveName, false));
            Check("Save is clicked", Invoke("save.save"));
            var target = Path.Combine(folder, request.SaveName + ".endmap");
            Check($"saved as {target}", Wait("the save", () => File.Exists(target) && !Editor.MapEdit.Edited, 30));
            // An END map: its map.ini and strings inside, read as the database it is.
            var ini = EndMapText(target, "SELECT CAST(text AS TEXT) FROM map_ini WHERE name = 'map.ini'");
            var strings = EndMapText(target, "SELECT group_concat(text, char(10)) FROM map_strings");
            Check("map.ini in the END map is the text the editor showed", ini == iniWithButton);
            foreach (var line in new[] { $"ObjectReskin {copy} {original}", $"Object {copy}", "  Scale = 2.0", "  ColorTint = R:1.0 G:0.3 B:0.3",
                                         "  BuildCost = 3000", "Weapon = TERTIARY GLAJarmenKellVehiclePilotSniperRifle", $"CommandButton {snipe}",
                                         $"CommandButton {build}", $"CommandSet {barracksSet}", $"5 = {build}" })
                Check($"map.ini has \"{line.Trim()}\"", ini.Contains(line));
            var lines = ini.Split('\n');
            var reskinLine = Array.FindIndex(lines, l => l.StartsWith("ObjectReskin "));
            Check($"the reskin (line {reskinLine + 1}) comes before the Object blocks",
                  reskinLine >= 0 && reskinLine < Array.FindIndex(lines, l => l.StartsWith("Object ")));
            Check("map.str has \"Red Burton\"", strings.Split('\n').Contains("Red Burton"));
            Check("the copy placed on the map is saved with it", Ui(() => Editor.MapScene.Objects.Any(o => o.TemplateName == copy)));
            // Undone past the save: the map's own map.ini again and the map edited; redone: as saved.
            var steps = Ui(() => Editor.MapEdit.UndoCount) - undoAtOpen;
            for (int i = 0; i < steps; ++i) Invoke("menu.undo");
            Check($"all {steps} steps undone: map.ini is the map's own again, the copy gone, the map unsaved",
                  Wait("undone", () => Editor.Layer.IniText == iniAtOpen, 20) && Ui(() => Editor.MapEdit.Edited) &&
                  Ui(() => Editor.Objects.All(o => o.Name != copy)));
            for (int i = 0; i < steps; ++i) Invoke("menu.redo");
            Check("and all redone: as saved", Wait("redone", () => Editor.Layer.IniText == iniWithButton && !Editor.MapEdit.Edited, 20));
            Shot("14-saved");
        }

        // MARK: The scripts

        /// `--ui-check-scripts`: the Scripts pane of the Maps mode (Views/ScriptsPanel.cs), like the macOS
        /// check (macos/ScriptsCheck.swift): a campaign map opened from the list, the Scripts segment, the
        /// player with the most scripts, a group of it, a script of that group selected and opened in the
        /// tree (UI Automation's SelectionItem and ExpandCollapse, what a click and the arrow do); every
        /// sentence shown compared with the store; a search typed, a found script; a multiplayer map's
        /// FactionCivilian player and an AI template player with their hints; a map without scripts: it
        /// says so above the tree, no player can be opened (no expander), a player's details say so.
        [DllImport("user32.dll")] private static extern bool SetCursorPos(int x, int y);
        [DllImport("user32.dll")] private static extern void mouse_event(int flags, int dx, int dy, int data, IntPtr extra);

        /// A drag with the real mouse from one element's middle to another's.
        private bool DragMouse(string fromId, string toId)
        {
            if (Find(fromId) is not { } from || Find(toId) is not { } to) return false;
            var start = from.Current.BoundingRectangle;
            var end = to.Current.BoundingRectangle;
            int x0 = (int)(start.Left + start.Width / 2), y0 = (int)(start.Top + start.Height / 2);
            int x1 = (int)(end.Left + end.Width / 2), y1 = (int)(end.Top + end.Height / 2);
            SetCursorPos(x0, y0);
            Settle(100);
            mouse_event(0x0002, 0, 0, 0, IntPtr.Zero);  // MOUSEEVENTF_LEFTDOWN
            Settle(100);
            for (var step = 1; step <= 20; ++step)
            {
                SetCursorPos(x0 + (x1 - x0) * step / 20, y0 + (y1 - y0) * step / 20);
                mouse_event(0x0001, 0, 0, 0, IntPtr.Zero);  // MOUSEEVENTF_MOVE
                Settle(30);
            }
            mouse_event(0x0004, 0, 0, 0, IntPtr.Zero);  // MOUSEEVENTF_LEFTUP
            Settle(300);
            return true;
        }

        /// `--ui-check-triggers`: the Triggers pane with real input (UI Automation, the mouse for the
        /// drag), the same flow as macos/TriggersCheck.swift: a category, a trigger, a variable, a
        /// predefined start value (purple on and off), an event and an action from the function list,
        /// a nested argument, an if and a line dragged into its Then, the text view applied and a
        /// broken text refused at its line, undo and redo, saved as an END map and opened again; a test
        /// play's play.log with END trigger runtime errors read (play.read_log): the failed trigger
        /// marked, its line red with the error, the error's entry clicked, the text view's list, then a
        /// log without errors clearing them; the "?" help of the engine terms: the object events and the
        /// KindOf condition picked from the function list (their "?" there), the "?" of the line and of
        /// the KindOf argument opened, its text the core's (a screenshot of each with the pop-up open).
        private void TriggersScenario()
        {
            mainHandle = Ui(() => new WindowInteropHelper(window).Handle);
            Log($"END Editor --ui-check-triggers on {Environment.MachineName}");
            Ui(() => window.WindowState = WindowState.Maximized);
            Wait("the game data is read", () => Editor.Status.State is "ready" or "error", 300);
            Check("the toolbar's Maps segment is clicked", Invoke("toolbar.mode.Maps"));
            Ui(() => Editor.OpenMap(request.Map));
            Wait("the map is ready", () => Editor.MapState == "ready", 180);
            Check("the map is open", Ui(() => Editor.MapState) == "ready");
            TriggerItem? Trigger(string name) => Ui(() => Editor.MapTriggers.Triggers.FirstOrDefault(t => t.Name == name));
            TriggerLineItem? Line(string name, string path) => Ui(() =>
            {
                var trigger = Editor.MapTriggers.Triggers.FirstOrDefault(t => t.Name == name);
                return trigger == null ? null : Editor.MapTriggers.Lines.FirstOrDefault(line => line.TriggerId == trigger.Id && line.Path == path && !line.IsHeader);
            });
            Check("the segments are Map, Triggers, Legacy scripts", Find("map.pane.scripts") != null && Invoke("map.pane.triggers"));
            Check("the Triggers pane is shown", Wait("the pane", () => window.MapsScreen.Triggers.IsVisible, 10));
            Check("the pane says the map has none yet", Text("triggers.counts") == "triggers: 0, variables: 0, errors: 0");
            var undoStart = Ui(() => Editor.MapEdit.UndoCount);

            Check("New Category… is clicked", Invoke("triggers.newCategory"));
            Check("the category name is typed", Fill("triggers.newCategoryName", "Oil"));
            Wait("the category", () => Editor.MapTriggers.Categories.Any(c => c.Name == "Oil"), 10);
            Check("the category Oil is in the store, not purple (the game has no triggers to differ from)",
                  Ui(() => Editor.MapTriggers.Categories.FirstOrDefault()?.Purple == false));
            Check("the name dialog is closed (Enter added it; no other dialog opened)", Find("triggers.newCategoryName", 1) == null);
            Check("New Trigger… is clicked", Invoke("triggers.newTrigger"));
            Check("the trigger name is typed", Fill("triggers.newTriggerName", "Oil income"));
            Wait("the trigger", () => Editor.MapTriggers.Triggers.Any(t => t.Name == "Oil income"), 10);
            Check("the trigger is in Oil, not purple", Trigger("Oil income") is { Category: "Oil", Purple: false });
            Check("the name dialog is closed (Enter added it; no other dialog opened)", Find("triggers.newTriggerName", 1) == null);
            Check("its details are shown", Find("trigger.add.events/0") != null);
            Shot("triggers-1-new-trigger");

            Check("Variables… is clicked", Invoke("triggers.variables"));
            Check("the variable name is typed", Fill("variables.name", "Tension", false));
            Check("Add is clicked", Invoke("variables.add"));
            Wait("the variable", () => Editor.MapTriggers.Variables.Any(v => v.Name == "Tension"), 10);
            Check("the variable Tension is integer 0, not purple", Ui(() => Editor.MapTriggers.Variables.FirstOrDefault(v => v.Name == "Tension"))
                      is { Type: "integer", InitialValue: "0", Purple: false });
            var derrick = Ui(() => Editor.MapTriggers.Predefined.FirstOrDefault(p => p.Label == "TechOilDerrick")
                                   ?? Editor.MapTriggers.Predefined.FirstOrDefault(p => p.DefaultValue.Length > 0));
            if (derrick != null)
            {
                Check($"a start value is typed for {derrick.Label}", Fill("predefined.value." + derrick.Label, "777"));
                Wait("purple", () => Editor.MapTriggers.Predefined.Any(p => p.Reference == derrick.Reference && p.Purple), 10);
                Check($"{derrick.Label} starts at 777 on this map: purple",
                      Ui(() => Editor.MapTriggers.Predefined.First(p => p.Reference == derrick.Reference)) is { Purple: true, InitialValue: "777" });
                Shot("triggers-2-variables-purple");
                Check("the game's value is typed back", Fill("predefined.value." + derrick.Label, derrick.DefaultValue));
                Wait("not purple", () => Editor.MapTriggers.Predefined.Any(p => p.Reference == derrick.Reference && !p.Purple), 10);
                Check("back to the game's value: not purple, nothing stored",
                      Ui(() => Editor.MapTriggers.Predefined.First(p => p.Reference == derrick.Reference)) is { Purple: false, InitialValue: "" });
            }
            else Check("the game data has an object type with an oil income", false);
            Check("Done is clicked", Invoke("variables.done"));

            Check("the + of Events is clicked", Invoke("trigger.add.events/0"));
            Check("Periodic event is picked", Invoke("newLine.function.time.every"));
            Check("Add is clicked", Invoke("newLine.add"));
            Wait("the event", () => Line("Oil income", "events/0") != null, 10);
            Check("the event reads \"Every 5 seconds of game time\"", Line("Oil income", "events/0")?.Phrase == "Every 5 seconds of game time");
            Check("the + of Actions is clicked", Invoke("trigger.add.actions/0"));
            Check("Set Variable is clicked", Invoke("newLine.set"));
            Check("Add is clicked", Invoke("newLine.add"));
            Wait("the action", () => Line("Oil income", "actions/0") != null, 10);
            Check("the action is set Tension = 0", Line("Oil income", "actions/0")?.Text == "set Tension = 0");

            Check("the value 0 is clicked", Invoke("trigger.arg.actions/0/value"));
            Check("Function is chosen", Invoke("argument.kind.Function"));
            Check("Minimum is picked", Invoke("argument.function.min"));
            Check("OK is clicked", Invoke("argument.ok"));
            Wait("min", () => Line("Oil income", "actions/0")?.Text == "set Tension = min(0, 0)", 10);
            Check("the action is set Tension = min(0, 0)", Line("Oil income", "actions/0")?.Text == "set Tension = min(0, 0)");
            Check("min's second argument is clicked", Invoke("trigger.arg.actions/0/value/argument/1"));
            Check("Value is chosen", Invoke("argument.kind.Value"));
            Check("1000 is typed", Fill("argument.value", "1000", false));
            Check("OK is clicked", Invoke("argument.ok"));
            Wait("1000", () => Line("Oil income", "actions/0")?.Text == "set Tension = min(0, 1000)", 10);
            Check("the action is set Tension = min(0, 1000)", Line("Oil income", "actions/0")?.Text == "set Tension = min(0, 1000)");
            Check("the phrase shows it", Line("Oil income", "actions/0")?.Phrase == "Set Tension to Min(0, 1000)");
            Shot("triggers-3-nested-argument");

            Check("the + of Actions is clicked", Invoke("trigger.add.actions/1"));
            Check("If / Then / Else is clicked", Invoke("newLine.if"));
            Check("Add is clicked", Invoke("newLine.add"));
            Wait("the if", () => Line("Oil income", "actions/1")?.Kind == "if", 10);
            Check("the if is the second action", Line("Oil income", "actions/1")?.Text == "if true");
            Check("the set line is dragged by its handle onto the if's Then",
                  DragMouse("trigger.handle.actions/0", "trigger.header.actions/1/then/0.then"));
            Wait("the moved line", () => Line("Oil income", "actions/0/then/0") != null, 10);
            Check("the set line is in the if's Then", Line("Oil income", "actions/0/then/0")?.Text == "set Tension = min(0, 1000)");
            Shot("triggers-4-dragged");

            Check("Text is chosen", Invoke("trigger.view.text"));
            var before = Trigger("Oil income")?.Text ?? "";
            var edited = before.Replace("time.every(5)", "time.every(10)");
            Check("the edited text is typed", Fill("trigger.text", edited, false));
            Check("Apply is clicked", Invoke("trigger.apply"));
            Wait("applied", () => Editor.MapTriggers.Triggers.Any(t => t.Text == edited), 10);
            Check("the trigger's text is applied (every 10 seconds)", Trigger("Oil income")?.Text == edited &&
                  Line("Oil income", "events/0")?.Phrase == "Every 10 seconds of game time");
            Check("Text is chosen", Find("trigger.text") != null || Invoke("trigger.view.text"));
            var broken = edited.Replace("time.every(10)", "time.every(10");
            Check("a broken text is typed", Fill("trigger.text", broken, false));
            Check("Apply is clicked", Invoke("trigger.apply"));
            Wait("refused", () => !Editor.MapTriggers.Apply.Ok, 10);
            Check("the broken text is refused at line 3", Ui(() => Editor.MapTriggers.Apply) is { Ok: false, Line: 3 } && Trigger("Oil income")?.Text == edited);
            Check("the text view lists the error", Text("trigger.textErrors").Trim() == "errors: 1" && Find("trigger.textError") != null);
            Shot("triggers-5-text-error");
            Check("Lines is chosen", Invoke("trigger.view.lines"));

            var steps = Ui(() => Editor.MapEdit.UndoCount) - undoStart;
            Check($"every edit was one undo step (12 steps: {steps})", steps == 12);
            Check("Edit > Undo is chosen", Invoke("menu.undo"));
            Wait("undone", () => Editor.MapTriggers.Triggers.Any(t => t.Text == before), 10);
            Check("Undo brings the text back (every 5 seconds)", Trigger("Oil income")?.Text == before);
            Check("Edit > Redo is chosen", Invoke("menu.redo"));
            Wait("redone", () => Editor.MapTriggers.Triggers.Any(t => t.Text == edited), 10);
            Check("Redo applies it again", Trigger("Oil income")?.Text == edited);

            var saved = Ui(() => Editor.MapTriggers);
            var file = request.Search;
            if (File.Exists(file)) File.Delete(file);
            Ui(() => Editor.SaveMap(file));
            Wait("saved", () => File.Exists(file) && !Editor.MapEdit.Edited, 30);
            Check("the END map is saved", File.Exists(file));
            Ui(() => Editor.OpenMap(file));
            Wait("reopened", () => Editor.MapState == "ready" && Editor.MapTriggers.Triggers.Count > 0 &&
                                   Editor.MapScene.Key.StartsWith(file + "#"), 120);
            Check("opened again: the same triggers, variables and categories", Ui(() =>
                Editor.MapTriggers.Triggers.Select(t => t.Text).SequenceEqual(saved.Triggers.Select(t => t.Text)) &&
                Editor.MapTriggers.Variables.SequenceEqual(saved.Variables) && Editor.MapTriggers.Categories.SequenceEqual(saved.Categories)));
            Shot("triggers-6-reopened");

            // The last test play's runtime errors, from a play.log as the game writes it (other output, a
            // cut line, a start value's error, Windows line ends): the trigger marked failed, its line red.
            const string failedMessage = "Trigger \"Oil income\" failed: integer overflow in actions/0/then/0 (min(0, 1000): 0 * 0)";
            var playLog = Path.Combine(Path.GetDirectoryName(Path.GetFullPath(request.Output))!, "triggers-play.log");
            File.WriteAllText(playLog, string.Join("\r\n",
                "TEST_MAP start map='__editortest.endmap'",
                """TRIGGER_ERROR frame=150 trigger="Oil income" path=actions/0/then/0 line=7 column=21 length=12 kind=overflow message="Trigger \"Oil income\" failed: integer overflow in actions/0/then/0 (min(0, 1000): 0 * 0)" """.TrimEnd(),
                """TRIGGER_ERROR frame=151 trigger="Oil inc""",
                """TRIGGER_ERROR frame=0 trigger="" path=variables/0 line=1 column=26 length=1 kind=division_by_zero message="The start values failed: division by zero in variables/0 (0 / 0)" """.TrimEnd()) + "\r\n");
            Ui(() => Editor.Send(CommandText.Of("play.read_log", playLog)));
            Wait("the test play's errors", () => Editor.MapTriggers.RunErrors.Count == 2, 10);
            Check("the store has the log's two errors (the cut line skipped)", Ui(() => Editor.MapTriggers.RunErrors.Count == 2 &&
                  Editor.MapTriggers.RunErrors[0].LinePath == "actions/0/then/0" && Editor.MapTriggers.RunErrors[1].Subject == "Tension"));
            Check("Oil income is failed in the store", Trigger("Oil income")?.Failed == true &&
                  Line("Oil income", "actions/0/then/0")?.RunError == failedMessage);
            Check("the tree marks Oil income failed in test play", Find("triggers.failed.Oil income") != null);
            Check("the pane lists the last test play's errors",
                  Text("triggers.runErrors") == "Last test play: 2 runtime errors" && Find("triggers.runError.1") != null);
            Check("the error of Oil income is clicked", Invoke("triggers.runError.0"));
            Wait("its line", () => Find("trigger.runError.actions/0/then/0", 0.2) != null, 10);
            Check("the failing line is red with the error", Text("trigger.runError.actions/0/then/0").Contains(failedMessage));
            Check("only that line has it", Ui(() => Editor.MapTriggers.Lines.Count(l => l.RunError.Length > 0)) == 1);
            Shot("triggers-7-test-play-error");
            Check("Text is chosen", Invoke("trigger.view.text"));
            Check("the text view lists the test play's error at line 7, column 21", Text("trigger.textErrors").Trim() == "errors: 1" &&
                  Text("trigger.textError").Contains("line 7, column 21: test play: " + failedMessage));
            Shot("triggers-8-test-play-error-text");
            Check("Lines is chosen", Invoke("trigger.view.lines"));
            // A test play without errors (the next Play does the same with its own play.log).
            File.WriteAllText(playLog, "TEST_MAP ok frames=300\r\n");
            Ui(() => Editor.Send(CommandText.Of("play.read_log", playLog)));
            Wait("no errors", () => Editor.MapTriggers.RunErrors.Count == 0, 10);
            Settle(500);
            Check("a log without errors clears them", Ui(() => Editor.MapTriggers.RunErrors.Count == 0) && Trigger("Oil income")?.Failed == false &&
                  Find("triggers.failed.Oil income", 1) == null && Find("triggers.runErrors", 1) == null);

            // The "?" help of the engine terms: the object events and the KindOf condition.
            Check("New Trigger… is clicked", Invoke("triggers.newTrigger"));
            Check("the trigger name is typed", Fill("triggers.newTriggerName", "Deaths"));
            Wait("the trigger Deaths", () => Trigger("Deaths") != null && Find("trigger.add.events/0", 0.2) != null, 10);
            Check("the + of Events is clicked", Invoke("trigger.add.events/0"));
            foreach (var objectEvent in new[] { "object.did_die", "object.will_destroy", "object.did_destroy" })
                Check($"the function list has the \"?\" of {objectEvent}", Find("newLine.help." + objectEvent) != null);
            Check("time.every, no engine term, has none", Find("newLine.help.time.every", 1) == null);
            Check("the \"?\" of object.did_die in the list is clicked", Invoke("newLine.help.object.did_die"));
            Check("the list's \"?\" opens the help", Find("newLine.help.object.did_die.text") != null);
            Shot("triggers-9-help-picker");
            Check("the \"?\" is clicked again: closed", Invoke("newLine.help.object.did_die"));
            Check("An object did die is picked", Invoke("newLine.function.object.did_die"));
            Check("Add is clicked", Invoke("newLine.add"));
            Wait("the event", () => Line("Deaths", "events/0") != null, 10);
            var didDie = Line("Deaths", "events/0");
            Check("the event is object.did_die, with its help in the store", didDie?.Text == "object.did_die()" &&
                  didDie?.Help.StartsWith("object.did_die: An object has died", StringComparison.Ordinal) == true);
            Check("the line has a \"?\"", Find("trigger.help.events/0") != null);
            Check("the line's \"?\" is clicked", Invoke("trigger.help.events/0"));
            var didDieHelp = Text("trigger.help.events/0.text");
            Check("the pop-up shows the core's help: dead, the kill counted, still on the map, debris",
                  didDieHelp == didDie?.Help && didDieHelp.Contains("already counts the object as dead") &&
                  didDieHelp.Contains("kill is already counted") && didDieHelp.Contains("still whole and on the map") &&
                  didDieHelp.Contains("debris") && didDieHelp.Contains("kind_of(\"STRUCTURE\")"));
            Shot("triggers-10-help-did-die");
            Check("the line's \"?\" is clicked again: closed", Invoke("trigger.help.events/0"));
            Check("the + of Conditions is clicked", Invoke("trigger.add.conditions/0"));
            Check("the KindOf condition has its \"?\"", Find("newLine.help.object.is_kind_of") != null);
            Check("Object is of a KindOf is picked", Invoke("newLine.function.object.is_kind_of"));
            Check("Add is clicked", Invoke("newLine.add"));
            Wait("the condition", () => Line("Deaths", "conditions/0") != null, 10);
            Check("the condition is object.is_kind_of(event.object(), kind_of(\"STRUCTURE\"))",
                  Line("Deaths", "conditions/0")?.Text == "object.is_kind_of(event.object(), kind_of(\"STRUCTURE\"))" &&
                  Line("Deaths", "conditions/0")?.Help.StartsWith("object.is_kind_of: KindOf: ", StringComparison.Ordinal) == true);
            Check("the KindOf argument is clicked", Invoke("trigger.arg.conditions/0/condition/argument/1"));
            Check("the argument dialog has the \"?\" of KindOf", Find("argument.help") != null);
            Check("Preset is chosen", Invoke("argument.kind.Preset"));
            Check("the presets are the engine's KindOf names",
                  Find("argument.preset.STRUCTURE") != null && Find("argument.preset.INFANTRY") != null);
            Check("the \"?\" of KindOf is clicked", Invoke("argument.help"));
            var kindOfHelp = Text("argument.help.text");
            Check("it says what KindOf is in the engine", kindOfHelp.StartsWith("KindOf: ", StringComparison.Ordinal) && kindOfHelp.Contains("INI"));
            Shot("triggers-11-help-kind-of");
            Check("the \"?\" is clicked again: closed", Invoke("argument.help"));
            Check("INFANTRY is picked", Invoke("argument.preset.INFANTRY"));
            Check("OK is clicked", Invoke("argument.ok"));
            Wait("INFANTRY", () => Line("Deaths", "conditions/0")?.Text.Contains("INFANTRY") == true, 10);
            Check("the condition is now KindOf INFANTRY",
                  Line("Deaths", "conditions/0")?.Text == "object.is_kind_of(event.object(), kind_of(\"INFANTRY\"))");

            // The Hormuz set's engine terms (END-TRIGGERS-DESIGN.md 13): their "?" in the function lists,
            // and an action line with its help.
            Check("the + of Conditions is clicked again", Invoke("trigger.add.conditions/1"));
            foreach (var function in new[] { "area.contains", "object.is_structure" })
                Check($"the condition list has the \"?\" of {function}", Find("newLine.help." + function) != null);
            Check("Cancel is clicked", Invoke("newLine.cancel"));
            Wait("the list closed", () => Find("newLine.function.area.contains", 0.2) == null, 5);
            Check("the + of Actions is clicked", Invoke("trigger.add.actions/0"));
            foreach (var function in new[] { "oil.set_income", "oil.show_income", "oil.hide_income", "message.all" })
                Check($"the action list has the \"?\" of {function}", Find("newLine.help." + function) != null);
            Check("trigger.enable, no engine term, has none", Find("newLine.help.trigger.enable", 1) == null);
            Check("the \"?\" of oil.show_income is clicked", Invoke("newLine.help.oil.show_income"));
            Check("it names EA's script action", Text("newLine.help.oil.show_income.text").Contains("OIL_DERRICK_INCOME_DISPLAY"));
            Shot("triggers-12-help-income-display");
            Check("the \"?\" is clicked again: closed", Invoke("newLine.help.oil.show_income"));
            // The radar event (END-TRIGGERS-DESIGN.md 13.2): in the list, with its "?".
            Check("the action list has radar.create_event", Find("newLine.function.radar.create_event") != null);
            Check("the \"?\" of radar.create_event is clicked", Invoke("newLine.help.radar.create_event"));
            Check("it names EA's script action and the engine's Radar::createEvent",
                  Text("newLine.help.radar.create_event.text").Contains("OBJECT_CREATE_RADAR_EVENT") &&
                  Text("newLine.help.radar.create_event.text").Contains("Radar::createEvent"));
            Shot("triggers-12-help-radar-event");
            Check("the \"?\" is clicked again: closed", Invoke("newLine.help.radar.create_event"));
            Check("Message to all players is picked", Invoke("newLine.function.message.all"));
            Check("the line is typed", Fill("newLine.text", "message.all(\"Crisis in the strait\")", false));
            Check("Add is clicked", Invoke("newLine.add"));
            Wait("the action", () => Line("Deaths", "actions/0") != null, 10);
            var message = Line("Deaths", "actions/0");
            Check("the action is message.all, its help says where EA's DISPLAY_TEXT shows text",
                  message?.Text == "message.all(\"Crisis in the strait\")" &&
                  message?.Help.StartsWith("message.all: A message line on every player's screen", StringComparison.Ordinal) == true &&
                  message?.Help.Contains("DISPLAY_TEXT") == true);
            Check("the action line has a \"?\"", Find("trigger.help.actions/0") != null);
            Check("no errors", Ui(() => Editor.MapTriggers.ErrorTotal) == 0);

            // The run order: one list for the map. A trigger of another category is made (it runs last),
            // moved earlier past the triggers of the first category with Earlier, then later again; its
            // number in the tree and the detail follow; the "?" says what the order is; undone in one step.
            List<string> Order() => Ui(() => Editor.MapTriggers.Triggers.OrderBy(t => t.Position).Select(t => t.Name).ToList());
            Check("New Category… is clicked", Invoke("triggers.newCategory"));
            Check("the category name is typed", Fill("triggers.newCategoryName", "Tension"));
            Wait("the category", () => Editor.MapTriggers.Categories.Any(c => c.Name == "Tension"), 10);
            Check("New Trigger… is clicked", Invoke("triggers.newTrigger"));
            Check("the trigger name is typed", Fill("triggers.newTriggerName", "Calm"));
            Wait("Calm", () => Editor.MapTriggers.Triggers.Any(t => t.Name == "Calm"), 10);
            Wait("its details", () => Find("trigger.runOrder", 0.2) != null, 10);
            Check("its category is chosen in the pop-up", Choose("trigger.category", "Tension"));
            Wait("Calm in Tension", () => Editor.MapTriggers.Triggers.Any(t => t.Name == "Calm" && t.Category == "Tension"), 10);
            var total = Ui(() => Editor.MapTriggers.Triggers.Count);
            Check($"Calm (Tension) runs last: {string.Join(", ", Order())}", Order().LastOrDefault() == "Calm" && Trigger("Calm")?.Category == "Tension");
            Wait("the detail's run order", () => Text("trigger.runOrder") == $"Run order: {total} of {total}", 10);
            Check($"the detail says Run order: {total} of {total}", Text("trigger.runOrder") == $"Run order: {total} of {total}");
            for (var step = 1; step < total; step++)
            {
                var expected = total - 1 - step;
                Check($"Earlier is clicked ({step})", Invoke("trigger.runEarlier"));
                Wait("earlier", () => Editor.MapTriggers.Triggers.Any(t => t.Name == "Calm" && t.Position == expected), 10);
            }
            Check($"Calm runs first now, past the other category's triggers: {string.Join(", ", Order())}",
                  Order().FirstOrDefault() == "Calm" && Trigger("Calm")?.Category == "Tension");
            Wait("the detail's run order", () => Text("trigger.runOrder") == $"Run order: 1 of {total}", 10);
            Check($"the detail says Run order: 1 of {total}, Earlier is off",
                  Text("trigger.runOrder") == $"Run order: 1 of {total}" && Find("trigger.runEarlier") is { Current.IsEnabled: false });
            Shot("triggers-13-run-order");
            Check("Later is clicked", Invoke("trigger.runLater"));
            Wait("later", () => Editor.MapTriggers.Triggers.Any(t => t.Name == "Calm" && t.Position == 1), 10);
            Check($"Calm runs second: {string.Join(", ", Order())}", Order().ElementAtOrDefault(1) == "Calm");
            Check("the \"?\" of the run order is clicked", Invoke("trigger.help.run_order"));
            var runOrderHelp = Text("trigger.help.run_order.text");
            Check("it says the run order is one list for the map, categories do not change it",
                  runOrderHelp.Contains("one list for the whole map") && runOrderHelp.Contains("Categories are only folders"));
            Shot("triggers-14-help-run-order");
            Check("the \"?\" is clicked again: closed", Invoke("trigger.help.run_order"));
            var runUndo = Ui(() => Editor.MapEdit.UndoCount);
            Check("Edit > Undo is chosen", Invoke("menu.undo"));
            Wait("undone", () => Editor.MapTriggers.Triggers.Any(t => t.Name == "Calm" && t.Position == 0), 10);
            Check("undo put Calm first again (one step)", Trigger("Calm")?.Position == 0 && Ui(() => Editor.MapEdit.UndoCount) == runUndo - 1);
        }

        /// `--ui-check-map-properties`: Map > Map Properties… with real input (UI Automation), the same flow as
        /// macos/MapPropertiesCheck.swift: the dialog from the Map menu; the "?" of its terms; a label typed as
        /// the map's mapName (the list shows MISSING), "Add <label> to the map's strings…" and its text (the
        /// list shows the text); a second string added, clicked, changed and deleted; the delete undone and
        /// redone through the Edit menu; saved as an END map and opened again; the name removed (the list
        /// shows the file name).
        private void MapPropertiesScenario()
        {
            mainHandle = Ui(() => new WindowInteropHelper(window).Handle);
            Log($"END Editor --ui-check-map-properties on {Environment.MachineName}");
            Ui(() => window.WindowState = WindowState.Maximized);
            Wait("the game data is read", () => Editor.Status.State is "ready" or "error", 300);
            Check("the toolbar's Maps segment is clicked", Invoke("toolbar.mode.Maps"));
            Ui(() => Editor.OpenMap(request.Map));
            Wait("the map is ready", () => Editor.MapState == "ready" && Editor.MapProperties.Revision >= 0, 180);
            Check("the map is open, its properties in the store", Ui(() => Editor.MapState == "ready" && Editor.MapProperties.WorldInfo.Count > 0));
            MapNameInfo Name() => Ui(() => Editor.MapProperties.Name);
            List<string> Strings() => Ui(() => Editor.MapProperties.Strings.Select(s => $"{s.Label}={s.Text}").ToList());
            var original = Name();
            Log($"      as read: mapName {original.MapName}, the list shows {original.ListName} ({original.ListNameSource})");

            Check("Map > Map Properties… is chosen", Invoke("menu.mapProperties"));
            Check("the dialog shows the map's name in the list", Wait("the dialog", () => Find("properties.listName", 0.2) != null, 10)
                  && Text("properties.listName") == original.ListName);
            foreach (var term in new[] { "map_name", "list_name", "world_info", "map_str" })
                Check($"the \"?\" of {term} is there", Find("properties.help." + term) != null);
            Check("the \"?\" of mapName is clicked", Invoke("properties.help.map_name"));
            var nameHelp = Text("properties.help.map_name.text");
            Check("it says mapName is a label the map list looks up", nameHelp.Contains("MapCache::addMap") && nameHelp.Contains("label"));
            Shot("properties-1-help-map-name");
            Check("the \"?\" is clicked again: closed", Invoke("properties.help.map_name"));

            var undoStart = Ui(() => Editor.MapEdit.UndoCount);
            Check("MAP:UICheckName is typed as the map name", Fill("properties.mapName", "MAP:UICheckName"));
            Wait("the name", () => Editor.MapProperties.Name.MapName == "MAP:UICheckName", 10);
            Check("WorldInfo's mapName is MAP:UICheckName, purple, one undo step",
                  Name() is { MapName: "MAP:UICheckName", Purple: true } && Ui(() => Editor.MapEdit.UndoCount) == undoStart + 1);
            Wait("the dialog's list name", () => Text("properties.listName").StartsWith("MISSING: 'MAP:UICheckName'", StringComparison.Ordinal), 10);
            Check($"the list shows {Text("properties.listName")}: no string has the label",
                  Name().ListNameSource == "missing" && Text("properties.listName") == Name().ListName);
            Check("Add MAP:UICheckName to the map's strings… is clicked", Invoke("properties.addNameString"));
            Check("its text is typed", Fill("properties.stringText", "UI check map", false));
            Check("Add is clicked", Invoke("properties.stringSet"));
            Wait("the string", () => Editor.MapProperties.Strings.Any(s => s.Label == "MAP:UICheckName" && s.Text == "UI check map"), 10);
            Check("map.str has MAP:UICheckName = UI check map, used by the map name",
                  Ui(() => Editor.MapProperties.Strings.FirstOrDefault(s => s.Label == "MAP:UICheckName")) is { Text: "UI check map", UsedBy: "map name" });
            Wait("the dialog's list name", () => Text("properties.listName").StartsWith("UI check map", StringComparison.Ordinal), 10);
            Check($"the list shows {Text("properties.listName")}, from this map's strings",
                  Name().ListNameSource == "map.str" && Text("properties.listName") == Name().ListName);
            Shot("properties-2-name");

            Check("MAP:UICheckOther is typed as a label", Fill("properties.stringLabel", "MAP:UICheckOther", false));
            Check("its text is typed", Fill("properties.stringText", "Other", false));
            Check("Add is clicked", Invoke("properties.stringSet"));
            Wait("the second string", () => Editor.MapProperties.Strings.Count == 2, 10);
            Check($"map.str has two entries: {string.Join(", ", Strings())}",
                  Strings().SequenceEqual(["MAP:UICheckName=UI check map", "MAP:UICheckOther=Other"]));
            Check("its row is clicked", Invoke("properties.string.MAP:UICheckOther"));
            Check("the button says Change", Find("properties.stringSet") is { } setButton && setButton.Current.Name == "Change");
            Check("Other text is typed", Fill("properties.stringText", "Other text", false));
            Check("Change is clicked", Invoke("properties.stringSet"));
            Wait("the changed string", () => Editor.MapProperties.Strings.Any(s => s.Text == "Other text"), 10);
            Check("MAP:UICheckOther = Other text", Strings().Contains("MAP:UICheckOther=Other text"));
            var beforeDelete = Ui(() => Editor.MapEdit.UndoCount);
            Check("its Delete is clicked", Invoke("properties.string.delete.MAP:UICheckOther"));
            Wait("deleted", () => Editor.MapProperties.Strings.Count == 1, 10);
            Check("map.str has one entry again", Strings().SequenceEqual(["MAP:UICheckName=UI check map"]));
            Check("Edit > Undo is chosen", Invoke("menu.undo"));
            Wait("undone", () => Editor.MapProperties.Strings.Count == 2, 10);
            Check("the delete is undone (one step)", Strings().Contains("MAP:UICheckOther=Other text") && Ui(() => Editor.MapEdit.UndoCount) == beforeDelete);
            Check("Edit > Redo is chosen", Invoke("menu.redo"));
            Wait("redone", () => Editor.MapProperties.Strings.Count == 1, 10);
            Check("redone", Strings().SequenceEqual(["MAP:UICheckName=UI check map"]));
            Check("Done is clicked", Invoke("properties.done"));

            var saved = request.Search;
            if (File.Exists(saved)) File.Delete(saved);
            Ui(() => Editor.SaveMap(saved));
            Wait("saved", () => Editor.MapEdit.SavedPath == saved && !Editor.MapEdit.Edited, 30);
            Ui(() => Editor.OpenMap(saved));
            Wait("the saved map", () => Editor.MapState == "ready" && Editor.MapProperties.Name.MapName == "MAP:UICheckName", 120);
            Check($"opened again: mapName MAP:UICheckName, the list shows {Name().ListName}",
                  Name().MapName == "MAP:UICheckName" && Name().ListName.StartsWith("UI check map", StringComparison.Ordinal) &&
                  Strings().SequenceEqual(["MAP:UICheckName=UI check map"]));

            Check("Map > Map Properties… is chosen", Invoke("menu.mapProperties"));
            Check("Remove is clicked", Wait("the dialog", () => Find("properties.removeName", 0.2) != null, 10) && Invoke("properties.removeName"));
            Wait("no name", () => Editor.MapProperties.Name.MapName.Length == 0, 10);
            var fileName = Path.GetFileName(saved);
            Check($"no mapName: the list shows the file name {Name().ListName}",
                  Name() is { ListNameSource: "file", Purple: false } && Name().ListName.StartsWith(fileName, StringComparison.Ordinal));
            Wait("the dialog's list name", () => Text("properties.listName") == Name().ListName, 10);
            Check("the dialog shows it", Text("properties.listName") == Name().ListName);
            Shot("properties-3-file-name");
            Check("Done is clicked", Invoke("properties.done"));
        }

        private void ScriptsScenario()
        {
            mainHandle = Ui(() => new WindowInteropHelper(window).Handle);
            Log($"END Editor --ui-check-scripts on {Environment.MachineName}, GPU {Gpu.Shared.AdapterName}{(Gpu.Shared.Software ? " (WARP)" : "")}");
            Ui(() => window.WindowState = WindowState.Maximized);
            Wait("the game data is read", () => Editor.Status.State is "ready" or "error", 300);
            Check($"the game folder is open: {Ui(() => Editor.Status.Message)}", Ui(() => Editor.Status.State) == "ready");
            Check("the toolbar's Maps segment is clicked", Invoke("toolbar.mode.Maps"));

            void OpenMap(string path)
            {
                var name = Ui(() => Editor.Maps.FirstOrDefault(m => m.Path == path)?.Name ?? "");
                Check($"the map list's search is typed into ({name})", name.Length > 0 && Fill("maps.search", name, false));
                Check($"the map {name} is clicked in the map list", SelectItem("maps.list", name));
                Wait($"the map {name} is ready", () => Editor.MapState == "ready" && Editor.MapScene.Key.StartsWith(path + "#"), 180);
                Check($"the map {name} is open", Ui(() => Editor.MapState) == "ready");
            }
            AutomationElement? TreeItem(string name)
            {
                if (Find("scripts.tree") is not { } tree) return null;
                return tree.FindFirst(TreeScope.Descendants, new AndCondition(
                    new PropertyCondition(AutomationElement.ControlTypeProperty, ControlType.TreeItem),
                    new PropertyCondition(AutomationElement.NameProperty, name)));
            }
            bool Select(string name, string what, string detail)
            {
                var item = TreeItem(name);
                var selected = item != null && item.TryGetCurrentPattern(SelectionItemPattern.Pattern, out var select)
                               && Do(() => ((SelectionItemPattern)select).Select());
                Check($"{what} \"{name}\" is clicked in the tree", selected);
                if (!selected) return false;
                Wait("its details", () => window.MapsScreen.Scripts.IsVisible, 5);
                Settle(300);
                return Check($"the details show \"{detail}\"", Text("scripts.detail.name") == detail);
            }
            bool Expand(string name)
            {
                var item = TreeItem(name);
                var ok = item != null && item.TryGetCurrentPattern(ExpandCollapsePattern.Pattern, out var expand)
                         && Do(() => ((ExpandCollapsePattern)expand).Expand());
                Settle(300);
                return ok;
            }
            bool Shown(string text) => Find("scripts.detail", 1) is { } panel && FindByName(panel, text) != null;
            // Whether the tree item can be opened (an expander is shown only for an item with children).
            bool? Expandable(string name) =>
                TreeItem(name) is not { } item ? null
                : item.TryGetCurrentPattern(ExpandCollapsePattern.Pattern, out var expand)
                  && ((ExpandCollapsePattern)expand).Current.ExpandCollapseState != ExpandCollapseState.LeafNode;
            void CheckLines(ScriptNode script)
            {
                var detail = Ui(() => Editor.ScriptDetail(script.Id));
                var conditions = detail.Lines.Where(l => l.Section == "if").ToList();
                var actions = detail.Lines.Where(l => l.Section == "then").ToList();
                var falseActions = detail.Lines.Where(l => l.Section == "else").ToList();
                Check($"the store has its {conditions.Count} conditions in {conditions.Select(l => l.Clause).Distinct().Count()} OR blocks, " +
                      $"{actions.Count} actions, {falseActions.Count} false actions",
                      conditions.Count == script.ConditionCount && actions.Count == script.ActionCount && falseActions.Count == script.FalseActionCount);
                Check("If and Then are shown", Find("scripts.section.if", 1) != null && Find("scripts.section.then", 1) != null);
                Check("Else is shown when it has false actions", (Find("scripts.section.else", 1) != null) == (falseActions.Count > 0));
                var wrong = detail.Lines.Where(l => Text($"scripts.line.{l.Id}") != l.Text).Take(5).ToList();
                foreach (var line in wrong) Log($"     {line.Section} {line.Clause}.{line.Position}: shown \"{Text($"scripts.line.{line.Id}")}\", the store \"{line.Text}\"");
                Check($"each of its {detail.Lines.Count} sentences is shown as the store has it", wrong.Count == 0);
                var value = detail.Lines.SelectMany(l => l.Parts).FirstOrDefault(p => p.Value);
                Check($"a sentence's parameter is one of its parts ({value?.ParameterType ?? "none"}: \"{value?.Text}\")",
                      value != null || detail.Lines.Count == 0);
                if (detail.Hints.Count > 0)
                    Check($"its {detail.Hints.Count} hints are shown ({string.Join(", ", detail.Hints.Select(h => h.Topic))})",
                          detail.Hints.All(h => Shown(h.Text)));
            }

            // A campaign map: the player with the most scripts, a group, a script.
            OpenMap(request.Map);
            var scripts = Ui(() => Editor.MapScripts);
            Check($"the store has its scripts: {scripts.Nodes.Count(n => !n.IsGroup)} scripts, {scripts.Nodes.Count(n => n.IsGroup)} groups, " +
                  $"{scripts.Players.Count} players", scripts.Nodes.Any(n => !n.IsGroup));
            Check("the Scripts segment is clicked", Invoke("map.pane.scripts"));
            Check("the tree is shown", Wait("the tree", () => window.MapsScreen.Scripts.IsVisible, 10) && Find("scripts.tree") != null);
            Check("the map's hints are shown before anything is selected", scripts.Hints.All(h => Shown(h.Text)));
            var player = scripts.Players.OrderByDescending(p => p.ScriptCount).First();
            Check($"the player {player.Label} with scripts can be opened (an expander)", Expandable(player.Label) == true);
            if (Select(player.Label, "the player", player.Label))
            {
                Check($"its hint is shown: {player.Hint}", Shown(player.Hint));
                var count = Views.ScriptsPanel.CountText(player.ScriptCount, player.GroupCount);
                Check($"its count says \"{count}\"", Text("scripts.detail.count") == count);
            }
            Check("it is opened in the tree", Expand(player.Label));
            var mine = scripts.Nodes.Where(n => n.PlayerId == player.Id).ToList();
            var script = mine.FirstOrDefault(n => !n.IsGroup && n.GroupId == 0);
            if (mine.FirstOrDefault(n => n.IsGroup && n.ScriptCount > 0) is { } group && Select(group.Name, "its group", group.Name))
            {
                Check("the group is opened in the tree", Expand(group.Name));
                script = mine.First(n => n.GroupId == group.Id);
            }
            Shot("scripts-1-campaign-tree");
            if (script != null && Select(script.Name, "the script", script.Name))
            {
                CheckLines(script);
                Check("its WorldBuilder label is shown", Shown("WorldBuilder: " + script.Label));
                Shot("scripts-2-campaign-script");
            }

            // Search.
            var needle = request.Search.ToLowerInvariant();
            var found = scripts.Nodes.Where(n => !n.IsGroup && n.SearchText.Contains(needle, StringComparison.Ordinal)).ToList();
            Check($"\"{request.Search}\" is typed into the search field", Fill("scripts.search", request.Search, false));
            Settle(600);
            Check($"the tree says scripts found: {found.Count}", Text("scripts.found") == $"scripts found: {found.Count}");
            if (found.OrderByDescending(n => (n.OrCount, n.FalseActionCount)).FirstOrDefault() is { } hit &&
                Select(hit.Name, "the found script", hit.Name))
            {
                CheckLines(hit);
                Shot("scripts-3-campaign-search");
            }
            Check("the search field is cleared", Fill("scripts.search", "", false));

            // A multiplayer map.
            OpenMap(request.Multiplayer);
            var multiplayer = Ui(() => Editor.MapScripts);
            Wait("its scripts", () => window.MapsScreen.Scripts.IsVisible, 10);
            Settle(500);
            Check("the multiplayer hint is shown", multiplayer.Hints.Any(h => h.Topic == "multiplayer") && multiplayer.Hints.All(h => Shown(h.Text)));
            if (multiplayer.Players.FirstOrDefault(p => p.Role == "civilian") is { } civilian)
            {
                if (Select(civilian.Label, "the FactionCivilian player", civilian.Label))
                {
                    Check($"its role says what the game keeps: {civilian.Hint}", Shown(civilian.Hint));
                    Check("the tree marks it \"map rules\"", Find("scripts.tree") is { } tree && FindByName(tree, "map rules") != null);
                }
                Expand(civilian.Label);
                if (multiplayer.Nodes.FirstOrDefault(n => n.PlayerId == civilian.Id && !n.IsGroup && n.GroupId == 0) is { } first &&
                    Select(first.Name, "its script", first.Name))
                    CheckLines(first);
                Shot("scripts-4-multiplayer-civilian");
            }
            else
            {
                Check("the map has a FactionCivilian player", false);
            }
            if (multiplayer.Players.FirstOrDefault(p => p.Role == "skirmish") is { } template)
            {
                if (Select(template.Label, "an AI template player", template.Label)) Check($"its hint: {template.Hint}", Shown(template.Hint));
                Shot("scripts-5-multiplayer-ai-template");
            }

            // A map without scripts: it says so, nothing can be opened.
            OpenMap(request.Empty);
            var empty = Ui(() => Editor.MapScripts);
            Wait("its scripts", () => window.MapsScreen.Scripts.IsVisible, 10);
            Settle(500);
            Check($"the store has no scripts for it, {empty.Players.Count} players", empty.Nodes.Count == 0 && empty.Players.Count > 0);
            Check("it says \"This map has no scripts.\" above the tree", Text("scripts.empty") == "This map has no scripts.");
            if (empty.Hints.FirstOrDefault(h => h.Topic == "empty_play") is { } meaning)
                Check($"and what that means: {meaning.Text}", Text("scripts.empty.meaning") == meaning.Text);
            else
                Check("the store says what no scripts means in play", false);
            Check("no search field without scripts", Find("scripts.search", 1) == null);
            var arrows = empty.Players.Where(p => Expandable(p.Label) != false).Select(p => p.Label).ToList();
            if (arrows.Count > 0) Log($"     with an expander or not found: {string.Join(", ", arrows)}");
            Check($"none of its {empty.Players.Count} players can be opened (no expander)", arrows.Count == 0);
            Shot("scripts-6-empty-map");
            if (empty.Players.FirstOrDefault(p => p.Role == "skirmish") is { } aiTemplate &&
                Select(aiTemplate.Label, "an AI template player", aiTemplate.Label))
            {
                Check("its count says \"No scripts\"", Text("scripts.detail.count") == "No scripts");
                Check($"its hint: {aiTemplate.Hint}", Shown(aiTemplate.Hint));
                Shot("scripts-7-empty-ai-template");
            }
            if (empty.Players.FirstOrDefault(p => p.Role == "civilian") is { } emptyCivilian &&
                Select(emptyCivilian.Label, "the FactionCivilian player", emptyCivilian.Label))
            {
                Check($"its hint: {emptyCivilian.Hint}", Shown(emptyCivilian.Hint));
                Shot("scripts-8-empty-civilian");
            }
            Check("the Map segment is clicked: the map is shown again", Invoke("map.pane.map") && Ui(() => !window.MapsScreen.Scripts.IsVisible));
        }

        /// Runs a UI Automation pattern call and says it ran.
        /// `--ui-check-polygons`: the polygon triggers of the Maps mode with real input, like the macOS
        /// client's (macos/PolygonTriggersCheck.swift): the "Polygon triggers" checkbox (the layer, the list,
        /// a name label for each), the list searched and a row selected and framed, the "?" of the term, the
        /// Polygon Trigger tool's right clicks and a right click on the first point (a new one, purple),
        /// renamed in its field, a point dragged on the map, Ctrl+Z and Edit > Redo, Delete and undo, the
        /// checkbox off; the polygon tool picked with the layer off (all drawn, the checkbox stays off), another
        /// tool picked (none drawn), the layer on (drawn with any tool). Everything compared with the store;
        /// screenshots at each step.
        private void PolygonsScenario()
        {
            mainHandle = Ui(() => new WindowInteropHelper(window).Handle);
            Log($"END Editor --ui-check-polygons on {Environment.MachineName}, GPU {Gpu.Shared.AdapterName}{(Gpu.Shared.Software ? " (WARP)" : "")}");
            Ui(() => window.WindowState = WindowState.Maximized);
            Wait("the game data is read", () => Editor.Status.State is "ready" or "error", 300);
            Check($"the game folder is open: {Ui(() => Editor.Status.Message)}", Ui(() => Editor.Status.State) == "ready");
            Check("the toolbar's Maps segment is clicked", Invoke("toolbar.mode.Maps"));
            var mapName = Ui(() => Editor.Maps.FirstOrDefault(m => m.Path == request.Map)?.Name ?? "");
            Check($"the map list's search is typed into ({mapName})", mapName.Length > 0 && Fill("maps.search", mapName, false));
            Check($"the map {mapName} is clicked in the map list", SelectItem("maps.list", mapName));
            Wait("the map is ready", () => Editor.MapState == "ready" && Editor.MapScene.Key.StartsWith(request.Map + "#"), 180);
            mapHandle = Ui(() => window.MapsScreen.View.Host.Window);
            Wait("the map view's upload", () => Renderer.ShownSceneKey == Editor.MapScene.Key, 60);
            Settle(600);
            var stored = Ui(() => Editor.MapScene.PolygonTriggers.ToList());
            Log($"map {mapName}: {stored.Count} polygon triggers ({stored.Count(p => p.Kind == "area")} areas, " +
                $"{stored.Count(p => p.Kind != "area")} water/river)");
            if (!Check("the store has the map's polygon triggers with their points", stored.Count > 0 && stored.All(p => p.Points.Count >= 2)))
                return;
            Check("the layer is off at first, no name labels", !Ui(() => Editor.PolygonTriggerEditor.Shown) && Ui(() => Renderer.PolygonLabels.Count) == 0);

            // 1. The layer: the checkbox, the list, a name label for each one in view.
            Check("the \"Polygon triggers\" checkbox is clicked", Invoke("map.showPolygons"));
            Wait("the layer", () => Editor.PolygonTriggerEditor.Shown, 10);
            Check("the store says the layer is shown", Ui(() => Editor.PolygonTriggerEditor.Shown));
            Check($"the list of polygon triggers is shown with the count {stored.Count}", Find("polygons.list", 10) != null &&
                  Text("polygons.count") == stored.Count.ToString(CultureInfo.InvariantCulture));
            Ui(() => Renderer.Camera.Frame(Editor.MapScene, top: true));
            Settle(800);
            var size = ViewSize;
            var inView = stored.Count(p => Shown(new Vector3(p.Center.X, p.Center.Y, 0)) is { } v && v.X >= 0 && v.Y >= 0 && v.X < size.X && v.Y < size.Y);
            var labels = Ui(() => Renderer.PolygonLabels.Count);
            Check($"the map draws a name label for each of the {inView} in view ({labels} drawn)", labels >= inView && labels > 0);
            Shot("polygons-01-layer-on");

            // 2. The "?" of the term: the core's help.
            var help = Ui(() => Editor.PolygonTriggerTerms.GetValueOrDefault("polygon_trigger")?.Help ?? "");
            Check("the \"?\" of the layer has the core's help of polygon triggers",
                  help.Length > 0 && Find("polygon.help.layer") is { } mark && mark.Current.HelpText == help);
            Check("it is clicked: its pop-up shows the help", Invoke("polygon.help.layer") && Find("polygon.help.layer.text", 5)?.Current.Name == help);
            Key(mainHandle, 0x1B);

            // 3. Search and select: a row selected selects it on the map; Frame moves the camera to it.
            var target = stored.FirstOrDefault(p => p.Kind == "area") ?? stored[0];
            Check($"\"{target.Name}\" is typed into the list's search", Fill("polygons.search", target.Name, false));
            Settle(400);
            Check("its row is selected", SelectItem("polygons.list", target.Name.Length == 0 ? "(no name)" : target.Name));
            Wait("the selection", () => Editor.PolygonTriggerEditor.Selected == target.Id, 10);
            Check($"the store selected polygon trigger {target.Id}", Ui(() => Editor.PolygonTriggerEditor.Selected) == target.Id);
            Check("its name is in the name field", Find("polygons.name") is { } nameField &&
                  nameField.TryGetCurrentPattern(ValuePattern.Pattern, out var nameValue) && ((ValuePattern)nameValue).Current.Value == target.Name);
            Check($"its kind is shown: {target.KindTitle}", Text("polygons.kind") == target.KindTitle);
            Check("Frame is clicked", Invoke("polygons.frame"));
            Settle(500);
            var cameraTarget = Ui(() => Renderer.Camera.Target);
            Check("the camera looks at it", Vector2.Distance(new Vector2(cameraTarget.X, cameraTarget.Y), target.Center) < 1);
            Shot("polygons-02-selected-framed");
            Check("the search is cleared", Fill("polygons.search", "", false));

            // 4. The polygon tool: four right clicks, then the first point again.
            Ui(() => Renderer.Camera.Frame(Editor.MapScene, top: true));
            Settle(600);
            Check("the Polygon Trigger tool is chosen in the placement bar", Invoke("placement.tool.polygon"));
            Wait("the tool", () => Editor.MapEditor.Tool == "polygon", 10);
            Check("the store's tool is polygon", Ui(() => Editor.MapEditor.Tool) == "polygon");
            size = ViewSize;
            var middle = size / 2;
            Vector2[] corners = [middle + new Vector2(-90, -60), middle + new Vector2(90, -60), middle + new Vector2(110, 70), middle + new Vector2(-80, 60)];
            if (!Check("the four points are on the ground", corners.All(c => GroundAt(c) != null))) return;
            var countBefore = stored.Count;
            for (int n = 0; n < corners.Length; ++n)
            {
                RightClick(corners[n]);
                Wait($"point {n + 1}", () => Editor.PolygonTriggerEditor.Draft.Count == n + 1, 10);
            }
            Check("four right clicks: four points drawn (the store's map_polygon_draft)", Ui(() => Editor.PolygonTriggerEditor.Draft.Count) == 4);
            Shot("polygons-03-drawing");
            RightClick(corners[0] + new Vector2(2, 1));
            Wait("the new polygon trigger", () => Editor.MapScene.PolygonTriggers.Count == countBefore + 1, 10);
            var made = Ui(() => Editor.MapScene.PolygonTriggers.LastOrDefault());
            if (!Check("a right click on the first point made it", made != null && Ui(() => Editor.MapScene.PolygonTriggers.Count) == countBefore + 1) || made == null)
                return;
            Check($"it is \"{made.Name}\" with 4 points", made.Points.Count == 4 && made.Name == $"Area {made.Id}");
            Check("it is new, so purple, and selected", made.Added && made.Changed && Ui(() => Editor.PolygonTriggerEditor.Selected) == made.Id);
            var scene = Ui(() => Editor.MapScene);
            Check("its points are on the ground (whole units)", made.Points.All(p => MathF.Abs(p.Z - scene.GroundHeight(p.X, p.Y)) <= 1 && p.X == MathF.Round(p.X)));
            var undoAfterCreate = Ui(() => Editor.MapEdit.UndoCount);
            Shot("polygons-04-created");

            // 5. Renamed in its name field.
            Check("\"Strait\" is typed into its name field", Fill("polygons.name", "Strait"));
            Wait("the name", () => Editor.MapScene.PolygonTriggers.LastOrDefault()?.Name == "Strait", 10);
            Check("the store renamed it Strait, one undo step", Ui(() => Editor.MapScene.PolygonTriggers.LastOrDefault()?.Name) == "Strait" &&
                  Ui(() => Editor.MapEdit.UndoCount) == undoAfterCreate + 1);

            // 6. A point dragged on the map: one step when released, the point where the mouse went.
            Check("the Object tool is chosen again", Invoke("placement.tool.object"));
            Settle(300);
            if (Shown(made.Points[2]) is not { } corner) return;
            var end = corner + new Vector2(48, -24);
            Drag(corner, end);
            Wait("the moved point", () => Editor.MapScene.PolygonTriggers.LastOrDefault()?.Points[2] != made.Points[2], 10);
            var moved = Ui(() => Editor.MapScene.PolygonTriggers.LastOrDefault());
            var endGround = GroundAt(end);
            Check($"its point 2 is where the mouse let go ({moved?.Points[2]})", moved != null && endGround is { } g &&
                  Vector2.Distance(new Vector2(moved.Points[2].X, moved.Points[2].Y), new Vector2(g.X, g.Y)) < 8);
            Check("one undo step", Ui(() => Editor.MapEdit.UndoCount) == undoAfterCreate + 2);
            Shot("polygons-05-point-dragged");

            // 7. Ctrl+Z undoes the drag, Edit > Redo puts it back.
            Key(mapHandle, 'Z', 0x11);
            Wait("undo", () => Editor.MapScene.PolygonTriggers.LastOrDefault()?.Points[2] == made.Points[2], 10);
            Check("Ctrl+Z put point 2 back", Ui(() => Editor.MapScene.PolygonTriggers.LastOrDefault()?.Points[2]) == made.Points[2]);
            Check("Edit > Redo is chosen", Invoke("menu.redo"));
            Wait("redo", () => Editor.MapScene.PolygonTriggers.LastOrDefault()?.Points[2] == moved?.Points[2], 10);
            Check("and it moved again", Ui(() => Editor.MapScene.PolygonTriggers.LastOrDefault()?.Points[2]) == moved?.Points[2]);

            // 8. Deleted with its Delete button, then undone.
            Check("its Delete button is clicked", Invoke("polygons.delete"));
            Wait("deleted", () => Editor.MapScene.PolygonTriggers.Count == countBefore, 10);
            Check("the store deleted it", Ui(() => Editor.MapScene.PolygonTriggers.Count) == countBefore);
            Key(mapHandle, 'Z', 0x11);
            Wait("back", () => Editor.MapScene.PolygonTriggers.Count == countBefore + 1, 10);
            Check("Ctrl+Z brought Strait back, selected", Ui(() => Editor.MapScene.PolygonTriggers.LastOrDefault()?.Name) == "Strait" &&
                  Ui(() => Editor.PolygonTriggerEditor.Selected) == made.Id);
            Shot("polygons-06-strait");

            // 9. The layer off: the labels go, the selected one stays drawn.
            Check("the checkbox is clicked off", Invoke("map.showPolygons"));
            Wait("hidden", () => !Editor.PolygonTriggerEditor.Shown, 10);
            Settle(600);
            Check($"the store says hidden; only the selected one's label is left ({Ui(() => Renderer.PolygonLabels.Count)})",
                  !Ui(() => Editor.PolygonTriggerEditor.Shown) && Ui(() => Renderer.PolygonLabels.All(l => l.Id == made.Id)));

            // 10. The polygon tool draws them without turning the layer on; another tool draws none.
            Ui(() => Renderer.Camera.Frame(Editor.MapScene, top: true));
            Settle(600);
            size = ViewSize;
            inView = stored.Count(p => Shown(new Vector3(p.Center.X, p.Center.Y, 0)) is { } v && v.X >= 0 && v.Y >= 0 && v.X < size.X && v.Y < size.Y);
            Check("the Polygon Trigger tool is chosen with the layer off", Invoke("placement.tool.polygon"));
            Wait("drawn", () => Editor.MapEditor.Tool == "polygon" && Editor.PolygonTriggerEditor.Visible, 10);
            Settle(600);
            Check("the store says drawn, the layer still off",
                  Ui(() => Editor.PolygonTriggerEditor.Visible) && !Ui(() => Editor.PolygonTriggerEditor.Shown));
            Check($"the checkbox stays off ({Toggled("map.showPolygons")})", Toggled("map.showPolygons") == false);
            labels = Ui(() => Renderer.PolygonLabels.Count);
            Check($"the map draws a name label for each of the {inView} in view ({labels} drawn)", labels >= inView && labels > 0);
            Shot("polygons-07-tool-draws");
            Check("the Object tool is chosen", Invoke("placement.tool.object"));
            Wait("not drawn", () => Editor.MapEditor.Tool == "object" && !Editor.PolygonTriggerEditor.Visible, 10);
            Settle(600);
            Check("the store says not drawn, none selected",
                  !Ui(() => Editor.PolygonTriggerEditor.Visible) && Ui(() => Editor.PolygonTriggerEditor.Selected) == null);
            Check($"the map draws no polygon trigger ({Ui(() => Renderer.PolygonLabels.Count)} labels)", Ui(() => Renderer.PolygonLabels.Count) == 0);
            Shot("polygons-08-tool-left");
            Check("the checkbox is clicked on", Invoke("map.showPolygons"));
            Wait("the layer", () => Editor.PolygonTriggerEditor.Shown && Editor.PolygonTriggerEditor.Visible, 10);
            Check("the Waypoint tool is chosen", Invoke("placement.tool.waypoint"));
            Wait("the waypoint tool", () => Editor.MapEditor.Tool == "waypoint", 10);
            Settle(600);
            labels = Ui(() => Renderer.PolygonLabels.Count);
            Check($"with the layer on they are drawn with the Waypoint tool too ({labels} labels)",
                  Ui(() => Editor.PolygonTriggerEditor.Visible) && labels >= inView && labels > 0);
        }

        /// `--ui-check-new-map <zh> <base> <name> <out.txt>`: File > New Map… with real input, like the macOS
        /// --ui-check-new-map (NewMapCheck.swift): the dialog with the core's defaults and its "?" help; a name,
        /// size, border and base height typed, a texture and four start positions chosen; Create; the map made,
        /// saved into the Maps folder and shown in the Maps mode; start 1 dragged with the mouse (one undo step,
        /// Ctrl+Z puts it back); the dialog again with the same name offers Replace.
        private void NewMapScenario()
        {
            mainHandle = Ui(() => new WindowInteropHelper(window).Handle);
            Log($"END Editor --ui-check-new-map on {Environment.MachineName}, GPU {Gpu.Shared.AdapterName}{(Gpu.Shared.Software ? " (WARP)" : "")}");
            Ui(() =>
            {
                window.WindowState = WindowState.Maximized;
                window.SetMode("Objects");  // the new map must switch the window to the Maps mode
            });
            Wait("the game data is read", () => Editor.Status.State is "ready" or "error", 300);
            Check($"the game folder is open: {Ui(() => Editor.Status.Message)}", Ui(() => Editor.Status.State) == "ready");
            var name = request.SaveName;
            var target = Ui(() => Path.Combine(Editor.UserMapsFolder, name, name + ".endmap"));
            try { Directory.Delete(Path.GetDirectoryName(target)!, true); } catch (IOException) { } catch (UnauthorizedAccessException) { }
            string Value(string id) => Find(id, 2) is { } element && element.TryGetCurrentPattern(ValuePattern.Pattern, out var value)
                ? ((ValuePattern)value).Current.Value : "";

            // 1. The dialog from the File menu, with the core's defaults and its "?" help.
            Check("File > New Map… is chosen", Invoke("menu.newMap") && Find("newMap.name", 10) != null);
            var defaults = Ui(() => Editor.NewMapDefaults);
            Check($"it shows WorldBuilder's defaults: {Value("newMap.width")} × {Value("newMap.height")}, border {Value("newMap.border")}, " +
                  $"base height {Value("newMap.baseHeight")}",
                  Value("newMap.width") == "100" && Value("newMap.height") == "100" && Value("newMap.border") == "30" &&
                  Value("newMap.baseHeight") == "10" && defaults.Width == 100);
            Check($"the texture pop-up starts at the core's default {defaults.Texture}",
                  Find("newMap.texture") is { } textureBox && textureBox.TryGetCurrentPattern(SelectionPattern.Pattern, out var selection) &&
                  ((SelectionPattern)selection).Current.GetSelection().FirstOrDefault()?.Current.Name.StartsWith(defaults.Texture + " ") == true);
            foreach (var (id, term) in new[] { ("newMap.help.size", "size"), ("newMap.help.startPositions", "start_positions"),
                                               ("newMap.help.defaultWater", "default_water"), ("newMap.help.sides", "sides") })
            {
                var help = Ui(() => Editor.EditorTerms.GetValueOrDefault(term)?.Help ?? "");
                Check($"the \"?\" of {term} has the core's help", help.Length > 0 && Find(id) is { } mark && mark.Current.HelpText == help);
            }
            var sizeHelp = Ui(() => Editor.EditorTerms.GetValueOrDefault("size")?.Help ?? "");
            Check("the \"?\" of the size is clicked: its pop-up shows the help",
                  Invoke("newMap.help.size") && Find("newMap.help.size.text", 5)?.Current.Name == sizeHelp);
            Invoke("newMap.help.size");  // a second click closes it

            // 2. Typed and chosen; Create.
            Check($"the name {name} is typed", Fill("newMap.name", name, false));
            Check("120 is typed into the width", Fill("newMap.width", "120", false));
            Check("100 is typed into the height", Fill("newMap.height", "100", false));
            Check("20 is typed into the border", Fill("newMap.border", "20", false));
            Check("12.5 is typed into the base height", Fill("newMap.baseHeight", "12.5", false));
            var texture = Ui(() => Editor.TerrainTextures.Where(t => t.Available).Skip(1).FirstOrDefault());
            Check($"a second texture {texture?.Name} is chosen in the pop-up", texture != null && Choose("newMap.texture", texture.Label));
            Check("4 start positions are chosen in the pop-up", Choose("newMap.startPositions", "4"));
            Shot("newmap-01-dialog");
            Check("Create is clicked", Invoke("newMap.create"));
            Wait("the new map", () => Editor.MapState == "ready" && Editor.MapEdit.SavedPath == target, 120);
            Wait("the dialog to close", () => window.NewMapSheet == null, 10);
            Check($"the new map is made and opened, the dialog closed: {Ui(() => Editor.MapEditor.Note)}",
                  Ui(() => window.NewMapSheet == null && Editor.MapEdit.SavedPath == target && !Editor.MapEdit.Edited));
            Check($"saved in the game's Maps folder as {name}\\{name}.endmap", File.Exists(target) &&
                  File.ReadAllBytes(target).Take(15).SequenceEqual("SQLite format 3"u8.ToArray()));
            Wait("the scene", () => Editor.MapScene.Width == 160, 20);
            Check($"the map is 160 × 140 samples (120 × 100 cells, border 20) at 12.5: {Ui(() => Editor.MapScene.Width)} × " +
                  $"{Ui(() => Editor.MapScene.Height)}, {Ui(() => Editor.MapScene.GroundHeight(600, 500))}",
                  Ui(() => Editor.MapScene.Width == 160 && Editor.MapScene.Height == 140 && Math.Abs(Editor.MapScene.GroundHeight(600, 500) - 12.5f) < 0.01f));
            Check("the window switched to the Maps mode", Ui(() => window.Mode) == "Maps");
            mapHandle = Ui(() => window.MapsScreen.View.Host.Window);
            Wait("the map view's upload", () => Renderer.ShownSceneKey == Editor.MapScene.Key, 60);
            Settle(600);
            var starts = Ui(() => Editor.MapScene.Objects.Where(o => o.Start != 0).OrderBy(o => o.Start).ToList());
            Check($"four start waypoints Player_1..4_Start: {string.Join(",", starts.Select(s => s.Start))}",
                  starts.Select(s => s.Start).SequenceEqual([1, 2, 3, 4]));
            Check("the map's players: the skirmish sides and four start positions",
                  Ui(() => Editor.MapPlayers.Count(p => p.Start != 0) == 4 && Editor.MapPlayers.Any(p => p.Team == "teamPlyrCivilian")));
            Check($"its water: the Default Water at {defaults.WaterHeight}",
                  Ui(() => Editor.MapScene.PolygonTriggers.Any(p => p.Name == "Default Water" && p.Water)));
            Check($"the view draws its four start labels ({Ui(() => Renderer.StartLabels.Count)})", Ui(() => Renderer.StartLabels.Count) == 4);
            Shot("newmap-02-shown");

            // 3. Start 1 dragged with the mouse: clicked, then dragged; one undo step, Ctrl+Z puts it back.
            var first = starts[0];
            if (PointOn(first.Id) is { } on)
            {
                Click(on);
                Check("a click selected start 1", Selection.SequenceEqual([first.Id]));
                Settle(800);  // the inspector column opens: the view's size changes
                var again = PointOn(first.Id) ?? on;
                var undoBefore = Ui(() => Editor.MapEdit.UndoCount);
                Drag(again, again + new Vector2(64, 0));
                Wait("the move", () => Editor.MapEdit.UndoCount == undoBefore + 1, 5);
                var moved = Object(first.Id);
                Check($"the drag moved start 1 ({first.Position} -> {moved?.Position}), one undo step",
                      moved != null && Vector2.Distance(new Vector2(moved.Position.X, moved.Position.Y), new Vector2(first.Position.X, first.Position.Y)) > 5 &&
                      Ui(() => Editor.MapEdit.UndoCount) == undoBefore + 1);
                Key(mapHandle, 'Z', VK_CONTROL);
                Settle(600);
                Check("Ctrl+Z put it back", Object(first.Id) is { } back && Vector3.Distance(back.Position, first.Position) < 0.01f);
            }
            else
            {
                Check("start 1's waypoint is in view", false);
            }

            // 4. The same name again: the dialog offers Replace; Cancel.
            Check("Ctrl+N opened the dialog again", PostShortcut('N', VK_CONTROL) && Find("newMap.name", 10) != null);
            Check($"the name {name} is typed again", Fill("newMap.name", name, false));
            Check("it asks before it replaces the map (Replace)", Text("newMap.create") == "Replace" && Text("newMap.conflict").Length > 0);
            Check("its Cancel is clicked", Invoke("newMap.cancel"));
            Wait("the dialog to close", () => window.NewMapSheet == null, 10);
            Check("Cancel made nothing: the map is still the one made", Ui(() => window.NewMapSheet == null && Editor.MapEdit.SavedPath == target));
        }

        /// `--ui-check-water`: the water tool of the Maps mode with real input, like the macOS --ui-check-water
        /// (WaterCheck.swift): the Water tool chosen (the water areas drawn and listed, the layer off), its "?",
        /// the height typed (10 above the ground in the middle), four right clicks and the first point again
        /// (a water area at that height on every point), its Height field and Ctrl+Z, Fill and a right click
        /// (a traced water area), a click picking a water area, the Object tool (none drawn or selected).
        private void WaterScenario()
        {
            mainHandle = Ui(() => new WindowInteropHelper(window).Handle);
            Log($"END Editor --ui-check-water on {Environment.MachineName}, GPU {Gpu.Shared.AdapterName}{(Gpu.Shared.Software ? " (WARP)" : "")}");
            Ui(() => window.WindowState = WindowState.Maximized);
            Wait("the game data is read", () => Editor.Status.State is "ready" or "error", 300);
            Check($"the game folder is open: {Ui(() => Editor.Status.Message)}", Ui(() => Editor.Status.State) == "ready");
            Check("the toolbar's Maps segment is clicked", Invoke("toolbar.mode.Maps"));
            var mapName = Ui(() => Editor.Maps.FirstOrDefault(m => m.Path == request.Map)?.Name ?? "");
            Check($"the map list's search is typed into ({mapName})", mapName.Length > 0 && Fill("maps.search", mapName, false));
            Check($"the map {mapName} is clicked in the map list", SelectItem("maps.list", mapName));
            Wait("the map is ready", () => Editor.MapState == "ready" && Editor.MapScene.Key.StartsWith(request.Map + "#"), 180);
            mapHandle = Ui(() => window.MapsScreen.View.Host.Window);
            Wait("the map view's upload", () => Renderer.ShownSceneKey == Editor.MapScene.Key, 60);
            Settle(600);
            var stored = Ui(() => Editor.MapScene.PolygonTriggers.ToList());
            var waterBefore = stored.Where(p => p.Water).ToList();
            Log($"map {mapName}: {stored.Count} polygon triggers, {waterBefore.Count} water areas");

            // 1. The Water tool: the water areas drawn and listed, the polygon trigger layer stays off.
            Check("the Water tool is chosen in the placement bar", Invoke("placement.tool.water"));
            Wait("the tool", () => Editor.MapEditor.Tool == "water" && Editor.PolygonTriggerEditor.WaterVisible, 10);
            Check("the store's tool is water, its water areas drawn, the layer off",
                  Ui(() => Editor.MapEditor.Tool == "water" && Editor.PolygonTriggerEditor.WaterVisible &&
                           !Editor.PolygonTriggerEditor.Visible && !Editor.PolygonTriggerEditor.Shown));
            Check("the tool's mode is Area, its height WorldBuilder's 7",
                  Ui(() => Editor.PolygonTriggerEditor.WaterMode == "area" && Editor.PolygonTriggerEditor.WaterHeight == 7));
            Check($"the inspector lists the {waterBefore.Count} water areas", Find("polygons.list", 10) != null &&
                  Text("polygons.count") == waterBefore.Count.ToString(CultureInfo.InvariantCulture));
            HeightFieldFits("the maximized window");
            BarButtonsShown("the maximized window");
            // The smallest window (MainWindow's MinWidth, the inspector column shown): the tool's
            // options have a row of their own, so the field keeps its width.
            var (normalWidth, normalHeight) = Ui(() => (window.Width, window.Height));
            Ui(() =>
            {
                window.WindowState = WindowState.Normal;
                window.Width = window.MinWidth;
                window.Height = 700;
            });
            Settle(800);
            HeightFieldFits($"a window {Ui(() => window.ActualWidth):0} wide");
            BarButtonsShown($"a window {Ui(() => window.ActualWidth):0} wide");
            Shot("water-01-small-window");
            Ui(() =>
            {
                window.Width = normalWidth;
                window.Height = normalHeight;
                window.WindowState = WindowState.Maximized;
            });
            Settle(800);
            Ui(() => Renderer.Camera.Frame(Editor.MapScene, top: true));
            Settle(800);
            var size = ViewSize;
            var waterInView = waterBefore.Count(p => Shown(new Vector3(p.Center.X, p.Center.Y, 0)) is { } v && v.X >= 0 && v.Y >= 0 &&
                                                     v.X < size.X && v.Y < size.Y);
            var labels = Ui(() => Renderer.PolygonLabels.ToList());
            Check($"the map labels the {waterInView} water areas in view and no area ({labels.Count} labels)",
                  labels.Count >= waterInView && labels.All(l => waterBefore.Any(w => w.Id == l.Id)));
            Shot("water-01-tool");

            // 2. Its "?": the core's help.
            var help = Ui(() => Editor.PolygonTriggerTerms.GetValueOrDefault("water_tool")?.Help ?? "");
            Check("the \"?\" of the Water tool has the core's help", help.Length > 0 && Find("water.help.tool") is { } mark &&
                  mark.Current.HelpText == help);
            Check("it is clicked: its pop-up shows the help", Invoke("water.help.tool") && Find("water.help.tool.text", 5)?.Current.Name == help);
            Key(mainHandle, 0x1B);

            // 3. The height: 10 above the ground in the middle of the view.
            var middle = size / 2;
            if (GroundAt(middle) is not { } center)
            {
                Check("the middle of the view is on the ground", false);
                return;
            }
            var height = Math.Min(159, (int)MathF.Round(Ui(() => Editor.MapScene.GroundHeight(center.X, center.Y)) + 10));
            Check($"{height} is typed into the tool's height field", Fill("water.height", height.ToString(CultureInfo.InvariantCulture)));
            Wait("the height", () => Editor.PolygonTriggerEditor.WaterHeight == height, 10);
            Check($"the store's water tool height is {height}", Ui(() => Editor.PolygonTriggerEditor.WaterHeight) == height);

            // 4. Area: four right clicks, then the first point again.
            Vector2[] corners = [middle + new Vector2(-90, -60), middle + new Vector2(90, -60), middle + new Vector2(110, 70), middle + new Vector2(-80, 60)];
            if (!Check("the four points are on the ground", corners.All(c => GroundAt(c) != null))) return;
            var countBefore = stored.Count;
            var meshesBefore = Ui(() => Editor.MapScene.Water.Count);
            for (int n = 0; n < corners.Length; ++n)
            {
                RightClick(corners[n]);
                Wait($"point {n + 1}", () => Editor.PolygonTriggerEditor.Draft.Count == n + 1, 10);
            }
            Check("four right clicks: four points drawn (the store's map_polygon_draft)", Ui(() => Editor.PolygonTriggerEditor.Draft.Count) == 4);
            // The core's note is long now ("Point 4: right-click the next one…"): in a one-row bar it took the field's place.
            HeightFieldFits("drawing, with the core's note");
            Shot("water-02-drawing");
            RightClick(corners[0] + new Vector2(2, 1));
            Wait("the new water area", () => Editor.MapScene.PolygonTriggers.Count == countBefore + 1, 10);
            var made = Ui(() => Editor.MapScene.PolygonTriggers.LastOrDefault());
            if (!Check("a right click on the first point made it", made != null && Ui(() => Editor.MapScene.PolygonTriggers.Count) == countBefore + 1) ||
                made == null)
                return;
            Check($"it is \"{made.Name}\", a water area with 4 points", made.Points.Count == 4 && made.Name == $"Water Area {made.Id}" &&
                  made.Water && made.Kind == "water");
            Check($"every point is at the height {height}", made.Points.All(p => (int)p.Z == height));
            Check("it is new, so purple, and selected", made.Added && made.Changed && Ui(() => Editor.PolygonTriggerEditor.Selected) == made.Id);
            Wait("its water", () => Editor.MapScene.Water.Count == meshesBefore + 1, 10);
            Check($"its water is in the scene ({Ui(() => Editor.MapScene.Water.Count)} water meshes)",
                  Ui(() => Editor.MapScene.Water.Count) == meshesBefore + 1);
            Settle(600);
            Check("the map labels it", Ui(() => Renderer.PolygonLabels.Any(l => l.Id == made.Id)));
            var undoAfterCreate = Ui(() => Editor.MapEdit.UndoCount);
            Shot("water-03-area-made");

            // 5. Its Height field: every point; Ctrl+Z puts it back.
            Check($"its Height field shows {height}", Find("polygons.waterHeight", 10) is { } heightField &&
                  heightField.TryGetCurrentPattern(ValuePattern.Pattern, out var heightValue) &&
                  ((ValuePattern)heightValue).Current.Value == height.ToString(CultureInfo.InvariantCulture));
            var raised = Math.Min(159, height + 5);
            Check($"{raised} is typed into its Height field", Fill("polygons.waterHeight", raised.ToString(CultureInfo.InvariantCulture)));
            Wait("raised", () => Editor.MapScene.PolygonTriggers.LastOrDefault()?.Points.All(p => (int)p.Z == raised) == true, 10);
            Check($"the store has every point at {raised}, one undo step",
                  Ui(() => Editor.MapScene.PolygonTriggers.LastOrDefault()?.Points.All(p => (int)p.Z == raised)) == true &&
                  Ui(() => Editor.MapEdit.UndoCount) == undoAfterCreate + 1);
            Shot("water-04-height-raised");
            Key(mapHandle, 'Z', 0x11);
            Wait("undo", () => Editor.MapScene.PolygonTriggers.LastOrDefault()?.Points.All(p => (int)p.Z == height) == true, 10);
            Check($"Ctrl+Z put it back at {height}", Ui(() => Editor.MapScene.PolygonTriggers.LastOrDefault()?.Points.All(p => (int)p.Z == height)) == true);

            // 6. Fill: a right click in the middle traces a second water area at the height.
            Check("Fill is chosen", Invoke("water.mode.fill"));
            Wait("fill", () => Editor.PolygonTriggerEditor.WaterMode == "fill", 10);
            Check("the store's water mode is fill", Ui(() => Editor.PolygonTriggerEditor.WaterMode) == "fill");
            HeightFieldFits("Fill");
            var countFill = Ui(() => Editor.MapScene.PolygonTriggers.Count);
            RightClick(middle);
            Wait("the filled water area", () => Editor.MapScene.PolygonTriggers.Count == countFill + 1, 20);
            var filled = Ui(() => Editor.MapScene.PolygonTriggers.LastOrDefault());
            if (!Check($"a right click made a water area (note: {Ui(() => Editor.MapEditor.Note)})",
                       filled != null && Ui(() => Editor.MapScene.PolygonTriggers.Count) == countFill + 1) || filled == null)
                return;
            Check($"it traced \"{filled.Name}\", a water area of {filled.Points.Count} points",
                  filled.Water && filled.Points.Count >= 3 && filled.Name == $"Water Area {filled.Id}");
            Check($"every point at {height}", filled.Points.All(p => (int)p.Z == height));
            Check("selected", Ui(() => Editor.PolygonTriggerEditor.Selected) == filled.Id);
            Settle(600);
            Shot("water-05-filled");

            // 7. A click on the ground picks a water area there.
            Click(middle);
            Settle(600);
            var picked = Ui(() => Editor.MapScene.PolygonTriggers.FirstOrDefault(p => p.Id == Editor.PolygonTriggerEditor.Selected));
            Check($"a click in the middle selected a water area ({picked?.Name ?? "none"})", picked?.Water == true);

            // 8. Another tool: the outlines and the selection go, the water stays; no hint of the water tool left.
            Check("the Object tool is chosen", Invoke("placement.tool.object"));
            Wait("not drawn", () => Editor.MapEditor.Tool == "object" && !Editor.PolygonTriggerEditor.WaterVisible, 10);
            Settle(600);
            Check("the store says not drawn, none selected",
                  !Ui(() => Editor.PolygonTriggerEditor.WaterVisible) && Ui(() => Editor.PolygonTriggerEditor.Selected) == null);
            Check($"the map draws no outline ({Ui(() => Renderer.PolygonLabels.Count)} labels)", Ui(() => Renderer.PolygonLabels.Count) == 0);
            Check("the water of both is still in the scene", Ui(() => Editor.MapScene.Water.Count) == meshesBefore + 2);
            Check($"the water tool's hint is gone (note \"{Ui(() => Editor.MapEditor.Note)}\")", Ui(() => Editor.MapEditor.Note).Length == 0);
            Shot("water-06-tool-left");
        }

        /// `--ui-check-heights`: the height tools of the Maps mode with real input (terrain phase T2), like the macOS
        /// --ui-check-heights (HeightsCheck.swift): the Heights tool chosen (Raise, WorldBuilder's settings), its "?",
        /// the brush's width and the strength typed, a mouse stroke in the middle raises the ground under the
        /// press in one undo step and the view uploads only the chunks built again, Ctrl+Z puts it back, Plateau
        /// and Smooth strokes, a Ramp drag, three Ctrl+Z back to the ground as it was, the Object tool again.
        private void HeightsScenario()
        {
            mainHandle = Ui(() => new WindowInteropHelper(window).Handle);
            Log($"END Editor --ui-check-heights on {Environment.MachineName}, GPU {Gpu.Shared.AdapterName}{(Gpu.Shared.Software ? " (WARP)" : "")}");
            Ui(() => window.WindowState = WindowState.Maximized);
            Wait("the game data is read", () => Editor.Status.State is "ready" or "error", 300);
            Check($"the game folder is open: {Ui(() => Editor.Status.Message)}", Ui(() => Editor.Status.State) == "ready");
            Check("the toolbar's Maps segment is clicked", Invoke("toolbar.mode.Maps"));
            var mapName = Ui(() => Editor.Maps.FirstOrDefault(m => m.Path == request.Map)?.Name ?? "");
            Check($"the map list's search is typed into ({mapName})", mapName.Length > 0 && Fill("maps.search", mapName, false));
            Check($"the map {mapName} is clicked in the map list", SelectItem("maps.list", mapName));
            Wait("the map is ready", () => Editor.MapState == "ready" && Editor.MapScene.Key.StartsWith(request.Map + "#"), 180);
            mapHandle = Ui(() => window.MapsScreen.View.Host.Window);
            Wait("the map view's upload", () => Renderer.ShownSceneKey == Editor.MapScene.Key, 60);
            Settle(600);
            Log($"map {mapName}: {Ui(() => Editor.MapScene.Width)} x {Ui(() => Editor.MapScene.Height)} samples, " +
                $"{Ui(() => Editor.MapScene.Terrain.Count)} terrain chunks");

            // The store's height of the sample nearest a ground point (world units).
            float Sample(Vector2 point) => Ui(() =>
            {
                var scene = Editor.MapScene;
                var x = Math.Clamp((int)MathF.Round(point.X / 10 + scene.Border), 0, scene.Width - 1);
                var y = Math.Clamp((int)MathF.Round(point.Y / 10 + scene.Border), 0, scene.Height - 1);
                return scene.Heights[y * scene.Width + x] * 0.625f;
            });
            // A stroke with the mouse: the press, drags 80 ms apart (raise and lower apply at most every 60 ms), the release.
            void Stroke(IReadOnlyList<Vector2> points)
            {
                Post(mapHandle, 0x0200, 0, Pixel(points[0]));
                Post(mapHandle, 0x0201, 1, Pixel(points[0]));  // WM_LBUTTONDOWN
                Thread.Sleep(60);
                foreach (var point in points.Skip(1))
                {
                    Post(mapHandle, 0x0200, 1, Pixel(point));  // WM_MOUSEMOVE with the left button
                    Thread.Sleep(40);
                }
                Post(mapHandle, 0x0202, 0, Pixel(points[^1]));  // WM_LBUTTONUP
                Settle();
            }
            string FieldValue(string id) =>
                Find(id, 5) is { } field && field.TryGetCurrentPattern(ValuePattern.Pattern, out var value) ? ((ValuePattern)value).Current.Value : "";

            // 1. The Heights tool: Raise with WorldBuilder's settings.
            Check("the Heights tool is chosen in the placement bar", Invoke("placement.tool.heights"));
            Wait("the tool", () => Editor.MapEditor.Tool == "raise", 10);
            var heights = Ui(() => Editor.MapEditor.HeightSettings);
            Check("the store's tool is raise; the brush round, 30 wide, feather 30, strength 1.875 (WorldBuilder's 3, 3, 3)",
                  Ui(() => Editor.MapEditor.Tool) == "raise" && heights.BrushShape == "round" && heights.BrushWidth == 30 &&
                  heights.BrushFeather == 30 && heights.Strength == 1.875);
            Check("the bar shows Raise to Ramp, the brush's width and feather, the strength (30, 30, 1.875)",
                  new[] { "raise", "lower", "plateau", "smooth", "ramp" }.All(t => Find("heights.tool." + t, 5) != null) &&
                  FieldValue("heights.width") == "30" && FieldValue("heights.feather") == "30" && FieldValue("heights.strength") == "1.875");
            BarButtonsShown("the maximized window, Heights");

            // 2. Its "?": the core's help.
            var help = Ui(() => Editor.EditorTerms.GetValueOrDefault("raise")?.Help ?? "");
            Check("the \"?\" of Raise has the core's help", help.Length > 0 && Find("heights.help.tool") is { } mark &&
                  mark.Current.HelpText == help);
            var builds = Ui(() => window.MapsScreen.Bar.OptionBuilds);
            var clicked = Invoke("heights.help.tool");
            var shownHelp = Find("heights.help.tool.text", 5)?.Current.Name;
            Check($"it is clicked: its pop-up shows the help (the options built {Ui(() => window.MapsScreen.Bar.OptionBuilds) - builds} times meanwhile)",
                  clicked && shownHelp == help);
            Key(mainHandle, 0x1B);

            // 3. The brush: 60 wide, strength 5 (8 steps).
            Check("60 is typed into the brush's width", Fill("heights.width", "60"));
            Wait("the width", () => Editor.MapEditor.HeightSettings.BrushWidth == 60, 10);
            Check("5 is typed into the strength", Fill("heights.strength", "5"));
            Wait("the strength", () => Editor.MapEditor.HeightSettings.Strength == 5, 10);
            Check("the store's brush is 60 wide, the strength 5",
                  Ui(() => Editor.MapEditor.HeightSettings.BrushWidth == 60 && Editor.MapEditor.HeightSettings.Strength == 5));

            // 4. A stroke: the ground under the press rises, one undo step, only the chunks built again are uploaded.
            Ui(() => Renderer.Camera.Frame(Editor.MapScene, top: true));
            Settle(800);
            var middle = ViewSize / 2;
            var path = Enumerable.Range(0, 9).Select(n => middle + new Vector2(n * 12, 0)).ToList();
            if (GroundAt(middle) is not { } start || !path.All(p => GroundAt(p) != null))
            {
                Check("the stroke is on the ground", false);
                return;
            }
            var startXY = new Vector2(start.X, start.Y);
            var before = Sample(startXY);
            var undoBefore = Ui(() => Editor.MapEdit.UndoCount);
            var revisionBefore = Ui(() => Editor.MapScene.TerrainRevision);
            var uploadsBefore = Ui(() => Renderer.TerrainUploads);
            var objectsBefore = Ui(() => Editor.MapScene.Objects.ToDictionary(o => o.Id, o => o.Position.Z));
            Stroke(path);
            Wait("the stroke's step", () => Editor.MapEdit.UndoCount == undoBefore + 1, 10);
            Wait("the view", () => Renderer.TerrainUploads > uploadsBefore, 10);
            var after = Sample(startXY);
            Check($"the ground under the press rose from {before:0.###} to {after:0.###}", after > before);
            Check($"one undo step for the whole stroke ({Ui(() => Editor.MapEdit.UndoCount) - undoBefore})",
                  Ui(() => Editor.MapEdit.UndoCount) == undoBefore + 1);
            Check($"the note says what changed: {Ui(() => Editor.MapEditor.Note)}", Ui(() => Editor.MapEditor.Note).StartsWith("Raise: "));
            var rebuilt = Ui(() => Editor.MapScene.TerrainRevisions.Count(r => r > revisionBefore));
            var chunks = Ui(() => Editor.MapScene.Terrain.Count);
            Check($"the view took the chunks built again ({rebuilt} of {chunks}, {Ui(() => Renderer.TerrainUploads) - uploadsBefore} uploads)",
                  rebuilt > 0 && rebuilt < chunks);
            var moved = Ui(() => Editor.MapScene.Objects.Count(o => objectsBefore.TryGetValue(o.Id, out var z) && MathF.Abs(z - o.Position.Z) > 0.01f));
            Log($"     {moved} objects follow the ground");
            Check("the gesture is over", Ui(() => Editor.MapGesture.Kind).Length == 0);
            Shot("heights-01-raised");

            // 5. Ctrl+Z: the ground back.
            Key(mapHandle, 'Z', 0x11);
            Wait("undo", () => Editor.MapEdit.UndoCount == undoBefore, 10);
            Settle(300);
            Check($"Ctrl+Z put the ground back at {Sample(startXY):0.###}", Sample(startXY) == before);
            Check("the objects are back on the ground", Ui(() => Editor.MapScene.Objects.All(o =>
                !objectsBefore.TryGetValue(o.Id, out var z) || MathF.Abs(z - o.Position.Z) < 0.01f)));
            Shot("heights-02-undone");

            // 6. Plateau and Smooth: a stroke each, one step each.
            Check("Plateau is chosen", Invoke("heights.tool.plateau"));
            Wait("plateau", () => Editor.MapEditor.Tool == "plateau", 10);
            var target = MathF.Min(150, MathF.Round(before + 15));
            Settle(300);
            Check($"{target} is typed into the plateau's height", Fill("heights.target", target.ToString(CultureInfo.InvariantCulture)));
            // The core keeps whole steps of 0.625: the height typed, rounded.
            var stepped = MathF.Floor(target / 0.625f + 0.5f) * 0.625f;
            Wait("the target", () => Editor.MapEditor.HeightSettings.Target == stepped, 10);
            Check($"the store's plateau height is {stepped} ({target} rounded to a step)",
                  Ui(() => Editor.MapEditor.HeightSettings.Target) == stepped);
            Stroke(path);
            Wait("the plateau's step", () => Editor.MapEdit.UndoCount == undoBefore + 1, 10);
            Check($"the plateau pulled the ground to {stepped} ({Sample(startXY):0.###})", Sample(startXY) == stepped);
            Check("Smooth is chosen", Invoke("heights.tool.smooth"));
            Wait("smooth", () => Editor.MapEditor.Tool == "smooth", 10);
            var smoothPath = path.Select(p => p + new Vector2(0, 30)).ToList();
            Stroke(smoothPath.Concat(Enumerable.Reverse(smoothPath)).ToList());
            Wait("the smooth step", () => Editor.MapEdit.UndoCount == undoBefore + 2, 10);
            Check($"the smoothing is a step of its own: {Ui(() => Editor.MapEditor.Note)}",
                  Ui(() => Editor.MapEdit.UndoCount) == undoBefore + 2 && Ui(() => Editor.MapEditor.Note).StartsWith("Smooth"));
            Shot("heights-03-plateau-smooth");

            // 7. The ramp: dragged from the press to the release.
            Check("Ramp is chosen", Invoke("heights.tool.ramp"));
            Wait("ramp", () => Editor.MapEditor.Tool == "ramp", 10);
            Settle(300);
            Check("its width field shows 40 (WorldBuilder's 20 on each side)",
                  FieldValue("heights.rampWidth") == "40" && Ui(() => Editor.MapEditor.HeightSettings.RampWidth) == 40);
            var rampPath = Enumerable.Range(0, 11).Select(n => middle + new Vector2(-60 + n * 14, 60)).ToList();
            Post(mapHandle, 0x0200, 0, Pixel(rampPath[0]));
            Post(mapHandle, 0x0201, 1, Pixel(rampPath[0]));
            foreach (var point in rampPath.Skip(1)) Post(mapHandle, 0x0200, 1, Pixel(point));
            Wait("the ramp's band", () => Editor.MapEditor.HeightSettings.RampFrom != null, 5);
            Check("while dragging the store has the ramp's ends",
                  Ui(() => Editor.MapEditor.HeightSettings.RampFrom != null && Editor.MapGesture.Kind == "ramp"));
            Shot("heights-04-ramp-drag");
            Post(mapHandle, 0x0202, 0, Pixel(rampPath[^1]));
            Wait("the ramp's step", () => Editor.MapEdit.UndoCount == undoBefore + 3, 10);
            Check($"the release made the ramp, one step: {Ui(() => Editor.MapEditor.Note)}",
                  Ui(() => Editor.MapEdit.UndoCount) == undoBefore + 3 && Ui(() => Editor.MapEditor.Note).StartsWith("Ramp: "));
            for (var n = 0; n < 3; ++n) Key(mapHandle, 'Z', 0x11);
            Wait("all undone", () => Editor.MapEdit.UndoCount == undoBefore, 10);
            Settle(300);
            Check($"three Ctrl+Z: the ground at the press is {Sample(startXY):0.###} again", Sample(startXY) == before);

            // 8. The Object tool again.
            Check("the Object tool is chosen", Invoke("placement.tool.object"));
            Wait("object", () => Editor.MapEditor.Tool == "object", 10);
            Check("the store's tool is object", Ui(() => Editor.MapEditor.Tool) == "object");
        }

        /// The open map's texture cells as the store has them (map_terrain_data, map_terrain_classes): what the
        /// texture check reads back after each edit.
        private sealed record TextureCells(int Width, int Border, short[] Tiles, short[] Blends, List<(string Name, int First, int Count)> Classes)
        {
            /// The cell under a ground point (the cells are between the samples, 10 world units each).
            public int Cell(Vector2 point) =>
                ((int)MathF.Floor(point.Y / 10) + Border) * Width + (int)MathF.Floor(point.X / 10) + Border;

            /// The texture class of a cell's base tile ("" none): its tile index over 4 (a cell is a quarter of a tile)
            /// within a class's tiles.
            public string ClassAt(int cell)
            {
                if (cell < 0 || cell >= Tiles.Length) return "";
                var tile = Tiles[cell] >> 2;
                foreach (var (name, first, count) in Classes)
                    if (first >= 0 && tile >= first && tile < first + count) return name;
                return "";
            }

            /// Cells with a blend laid over them.
            public int Blended => Blends.Count(b => b != 0);
        }

        private static TextureCells ReadTextureCells()
        {
            using var connection = new SqliteConnection(new SqliteConnectionStringBuilder
            {
                DataSource = Native.DbPath, Mode = SqliteOpenMode.ReadOnly, Pooling = false
            }.ToString());
            connection.Open();
            using var command = connection.CreateCommand();
            static short[] Shorts(object value)
            {
                var bytes = value as byte[] ?? [];
                var result = new short[bytes.Length / 2];
                Buffer.BlockCopy(bytes, 0, result, 0, result.Length * 2);
                return result;
            }
            int width = 0, border = 0;
            command.CommandText = "SELECT width, border FROM map WHERE id = 1";
            using (var reader = command.ExecuteReader())
            {
                if (reader.Read())
                {
                    width = reader.GetInt32(0);
                    border = reader.GetInt32(1);
                }
            }
            short[] tiles = [], blends = [];
            command.CommandText = "SELECT tile_indexes, blend_tile_indexes FROM map_terrain_data WHERE id = 1";
            using (var reader = command.ExecuteReader())
            {
                if (reader.Read())
                {
                    tiles = Shorts(reader.GetValue(0));
                    blends = Shorts(reader.GetValue(1));
                }
            }
            var classes = new List<(string, int, int)>();
            command.CommandText = "SELECT name, first_tile, num_tiles FROM map_terrain_classes WHERE edge = 0 ORDER BY position";
            using (var reader = command.ExecuteReader())
            {
                while (reader.Read()) classes.Add((reader.GetString(0), reader.GetInt32(1), reader.GetInt32(2)));
            }
            return new TextureCells(width, border, tiles, blends, classes);
        }

        /// The open map's use of the engine's terrain texture as the store has it (map_texture_usage,
        /// map_texture_refusals): what the palette's line and its marks must show.
        private sealed record TextureUsageRows(int Percent, int Slots, string ClosestNote, Dictionary<string, string> Refusals);

        private static TextureUsageRows ReadTextureUsage()
        {
            using var connection = new SqliteConnection(new SqliteConnectionStringBuilder
            {
                DataSource = Native.DbPath, Mode = SqliteOpenMode.ReadOnly, Pooling = false
            }.ToString());
            connection.Open();
            using var command = connection.CreateCommand();
            int percent = -1, slots = -1;
            var note = "";
            command.CommandText = "SELECT atlas_percent, atlas_slots, closest_note FROM map_texture_usage WHERE id = 1";
            using (var reader = command.ExecuteReader())
            {
                if (reader.Read())
                {
                    percent = reader.GetInt32(0);
                    slots = reader.GetInt32(1);
                    note = reader.GetString(2);
                }
            }
            var refusals = new Dictionary<string, string>();
            command.CommandText = "SELECT name, note FROM map_texture_refusals ORDER BY id";
            using (var reader = command.ExecuteReader())
            {
                while (reader.Read()) refusals[reader.GetString(0)] = reader.GetString(1);
            }
            return new TextureUsageRows(percent, slots, note, refusals);
        }

        /// `--ui-check-textures`: the texture tools of the Maps mode with real input (terrain phase T3), like the macOS
        /// --ui-check-textures: the Textures tool chosen (Paint, the core's default texture), the "?" of the tool, of the
        /// palette's terms and of a texture; a texture the map does not use chosen in the palette, a paint stroke paints
        /// it under the press in one undo step, the core makes the terrain texture again and the view uploads it, the
        /// edges are blended; Ctrl+Z puts all back; the Eyedropper picks the texture under a click; Fill (one step) and
        /// Ctrl+Z; Blend; the Object tool again.
        private void TexturesScenario()
        {
            mainHandle = Ui(() => new WindowInteropHelper(window).Handle);
            Log($"END Editor --ui-check-textures on {Environment.MachineName}, GPU {Gpu.Shared.AdapterName}{(Gpu.Shared.Software ? " (WARP)" : "")}");
            Ui(() => window.WindowState = WindowState.Maximized);
            Wait("the game data is read", () => Editor.Status.State is "ready" or "error", 300);
            Check($"the game folder is open: {Ui(() => Editor.Status.Message)}", Ui(() => Editor.Status.State) == "ready");
            Check("the toolbar's Maps segment is clicked", Invoke("toolbar.mode.Maps"));
            var mapName = Ui(() => Editor.Maps.FirstOrDefault(m => m.Path == request.Map)?.Name ?? "");
            Check($"the map list's search is typed into ({mapName})", mapName.Length > 0 && Fill("maps.search", mapName, false));
            Check($"the map {mapName} is clicked in the map list", SelectItem("maps.list", mapName));
            Wait("the map is ready", () => Editor.MapState == "ready" && Editor.MapScene.Key.StartsWith(request.Map + "#"), 180);
            mapHandle = Ui(() => window.MapsScreen.View.Host.Window);
            Wait("the map view's upload", () => Renderer.ShownSceneKey == Editor.MapScene.Key, 60);
            Settle(600);
            var cells = ReadTextureCells();
            Log($"map {mapName}: {Ui(() => Editor.MapScene.Width)} x {Ui(() => Editor.MapScene.Height)} samples, texture classes " +
                string.Join(", ", cells.Classes.Select(c => c.Name)));

            // The palette's swatches: read by the core a slice per update after the game opened.
            // (The palette is read again once all of them are written: one with a swatch means all are there.)
            Wait("the swatches", () => Editor.TerrainTextures.Any(t => t.Thumbnail is { Length: > 0 }), 120);
            var textures = Ui(() => Editor.TerrainTextures);
            Check($"the palette has {textures.Count} Terrain.ini types, {textures.Count(t => t.Available)} with their TGA, " +
                  $"{textures.Count(t => t.Thumbnail is { Length: > 0 })} with a swatch",
                  textures.Count > 0 && textures.Where(t => t.Available).All(t => t.Thumbnail is { Length: 64 * 64 * 4 }));

            string FieldValue(string id) =>
                Find(id, 5) is { } field && field.TryGetCurrentPattern(ValuePattern.Pattern, out var value) ? ((ValuePattern)value).Current.Value : "";
            void Stroke(IReadOnlyList<Vector2> points)
            {
                Post(mapHandle, 0x0200, 0, Pixel(points[0]));
                Post(mapHandle, 0x0201, 1, Pixel(points[0]));  // WM_LBUTTONDOWN
                Thread.Sleep(60);
                foreach (var point in points.Skip(1))
                {
                    Post(mapHandle, 0x0200, 1, Pixel(point));  // WM_MOUSEMOVE with the left button
                    Thread.Sleep(40);
                }
                Post(mapHandle, 0x0202, 0, Pixel(points[^1]));  // WM_LBUTTONUP
                Settle();
            }
            bool HelpShown(string id, string help)
            {
                if (help.Length == 0 || Find(id) is not { } mark || mark.Current.HelpText != help) return false;
                var shown = Invoke(id) && Find(id + ".text", 5)?.Current.Name == help;
                Invoke(id);  // a second click closes it
                return shown;
            }
            string Term(string term) => Ui(() => Editor.EditorTerms.GetValueOrDefault("terrain/" + term)?.Help ?? "");
            bool PaletteOpen() => Ui(() => window.MapsScreen.Bar.Palette.Popup.IsOpen);
            bool Choose(string texture)
            {
                if (!PaletteOpen()) Invoke("textures.texture");
                Wait("the palette", PaletteOpen, 5);
                var chosen = Invoke("textures.palette." + texture);
                return Wait("the texture", () => Editor.MapEditor.Texture == texture, 10) && chosen;
            }

            // 1. The Textures tool: Paint with the core's default texture.
            Check("the Textures tool is chosen in the placement bar", Invoke("placement.tool.textures"));
            Wait("the tool", () => Editor.MapEditor.Tool == "paint", 10);
            var original = Ui(() => Editor.MapEditor.Texture);
            Check($"the store's tool is paint, its texture the core's default ({original})",
                  Ui(() => Editor.MapEditor.Tool) == "paint" && original.Length > 0);
            Check("the bar shows Paint, Fill, Eyedropper, Blend, the brush and the texture button",
                  new[] { "paint", "fill", "eyedropper", "blend" }.All(t => Find("textures.tool." + t, 5) != null) &&
                  Find("textures.brushShape.round", 5) != null && FieldValue("textures.width").Length > 0 &&
                  Find("textures.texture", 5)?.Current.Name == original);
            BarButtonsShown("the maximized window, Textures");
            Check("the \"?\" of Paint shows the core's help", HelpShown("textures.help.tool", Term("paint")));
            Check("the \"?\" of the texture shows the core's help", HelpShown("textures.help.texture", Term("texture")));

            // 2. The brush: 50 wide, 5 cells.
            Check("50 is typed into the brush's width", Fill("textures.width", "50"));
            Wait("the width", () => Editor.MapEditor.HeightSettings.BrushWidth == 50, 10);
            Settle(300);
            Check($"the store's brush is 50 wide, the bar says {Text("textures.cells")}",
                  Ui(() => Editor.MapEditor.HeightSettings.BrushWidth) == 50 && Text("textures.cells") == "5 cells");

            // 3. The palette: grouped by Class, the chosen one marked, the terms' and a texture's "?".
            Check("the texture button opens the palette", Invoke("textures.texture") && Wait("the palette", PaletteOpen, 5));
            Check($"{original} is marked chosen in it", Find("textures.palette." + original, 5)?.Current.ItemStatus == "chosen");
            foreach (var (id, term) in new[] { ("textures.help.class", "texture_class"), ("textures.help.restrictConstruction", "restrict_construction"),
                                               ("textures.help.blendEdges", "blend_edges"), ("textures.help.limits", "texture_limits") })
                Check($"the palette's \"?\" of {term} shows the core's help", HelpShown(id, Term(term)));
            // The terrain texture's line: the store's share of its area, its "?" the core's words (and the nearer limit's
            // when another is nearer); a texture the map could not take now is greyed with the reason in its "?".
            // UI Automation from this thread, never inside Wait (which runs on the UI thread).
            bool LineShows(string line)
            {
                var since = Stopwatch.StartNew();
                while (Text("textures.usage") != line)
                {
                    if (since.Elapsed.TotalSeconds > 5) return false;
                    Thread.Sleep(100);
                }
                return true;
            }
            var usage = ReadTextureUsage();
            var usageLine = $"Terrain texture: {usage.Percent}% used";
            Check($"the palette's line reads \"{usageLine}\" (map_texture_usage, {usage.Slots} slots)",
                  usage.Percent >= 0 && LineShows(usageLine));
            var usageHelp = Term("texture_usage");
            Check("the \"?\" of the line shows the core's help",
                  HelpShown("textures.help.usage", usage.ClosestNote.Length == 0 ? usageHelp : usageHelp + "\n\n" + usage.ClosestNote));
            Log($"      {usage.Refusals.Count} textures would not fit the map now");
            if (textures.FirstOrDefault(t => t.Paintable && t.Help.Length > 0 && usage.Refusals.ContainsKey(t.Name)) is { } refused)
                Check($"{refused.Name} is marked: its \"?\" says why it doesn't fit",
                      HelpShown("textures.palette." + refused.Name + ".help", refused.Help + "\n\n" + usage.Refusals[refused.Name]));
            var unusable = textures.Where(t => !t.Paintable).Take(3).ToList();
            foreach (var item in unusable)
                Check($"{item.Name} ({(item.Available ? "BlendEdges" : "no TGA")}) is disabled",
                      Find("textures.palette." + item.Name, 5) is { } tile && !tile.Current.IsEnabled);
            if (textures.FirstOrDefault(t => t.RestrictConstruction && t.Paintable) is { } restricted)
                Check($"{restricted.Name} has the RestrictConstruction mark", Find("textures.palette." + restricted.Name + ".restrict", 5) != null);
            var used = cells.Classes.Select(c => c.Name).ToHashSet(StringComparer.OrdinalIgnoreCase);
            var fresh = textures.FirstOrDefault(t => t.Paintable && t.Help.Length > 0 && !used.Contains(t.Name));
            if (fresh == null)
            {
                Check("a texture the map does not use is in the palette", false);
                return;
            }
            Check($"the \"?\" of {fresh.Name} in the palette shows its help", HelpShown("textures.palette." + fresh.Name + ".help", fresh.Help));
            Shot("textures-01-palette");
            Check($"{fresh.Name} (Class {fresh.TerrainClass}, not on the map) is chosen in the palette", Choose(fresh.Name));
            Check("the palette closed", !PaletteOpen());
            Check($"the texture button shows {fresh.Name}", Find("textures.texture", 5)?.Current.Name == fresh.Name);

            // 4. A paint stroke: the texture under the press, one undo step, the terrain texture made again and uploaded,
            //    the edges blended.
            Ui(() => Renderer.Camera.Frame(Editor.MapScene, top: true));
            Settle(800);
            var middle = ViewSize / 2;
            var path = Enumerable.Range(0, 9).Select(n => middle + new Vector2(n * 12, 0)).ToList();
            if (GroundAt(middle) is not { } start || !path.All(p => GroundAt(p) != null))
            {
                Check("the stroke is on the ground", false);
                return;
            }
            var startXY = new Vector2(start.X, start.Y);
            var cell = cells.Cell(startXY);
            var before = cells.ClassAt(cell);
            var undoBefore = Ui(() => Editor.MapEdit.UndoCount);
            var atlasBefore = Ui(() => Editor.MapEdit.AtlasRevision);
            var atlasUploads = Ui(() => Renderer.AtlasUploads);
            var terrainUploads = Ui(() => Renderer.TerrainUploads);
            Stroke(path);
            Wait("the stroke's step", () => Editor.MapEdit.UndoCount == undoBefore + 1, 10);
            Wait("the view's terrain texture", () => Renderer.AtlasUploads > atlasUploads, 10);
            var painted = ReadTextureCells();
            Check($"the cell under the press was {before}, now {painted.ClassAt(cell)}", painted.ClassAt(cell) == fresh.Name);
            Check($"one undo step for the whole stroke ({Ui(() => Editor.MapEdit.UndoCount) - undoBefore})",
                  Ui(() => Editor.MapEdit.UndoCount) == undoBefore + 1);
            Check($"the map has the texture class now ({painted.Classes.Count} classes, were {cells.Classes.Count})",
                  painted.Classes.Any(c => c.Name == fresh.Name));
            Check($"the core made the terrain texture again (atlas_revision {atlasBefore} to {Ui(() => Editor.MapEdit.AtlasRevision)}), " +
                  $"the view uploaded it ({Ui(() => Renderer.AtlasUploads) - atlasUploads}) and the chunks " +
                  $"({Ui(() => Renderer.TerrainUploads) - terrainUploads})",
                  Ui(() => Editor.MapEdit.AtlasRevision) > atlasBefore && Ui(() => Editor.MapScene.AtlasRevision) == Ui(() => Editor.MapEdit.AtlasRevision) &&
                  Ui(() => Renderer.AtlasUploads) > atlasUploads && Ui(() => Renderer.TerrainUploads) > terrainUploads);
            Check($"the edges are blended: {painted.Blended} blended cells, were {cells.Blended}", painted.Blended > cells.Blended);
            Check($"the note says what changed: {Ui(() => Editor.MapEditor.Note)}",
                  Ui(() => Editor.MapEditor.Note).Length > 0 && Ui(() => Editor.MapEditor.NoteKind) != "error");
            Check("the gesture is over", Ui(() => Editor.MapGesture.Kind).Length == 0);
            var brush = Ui(() => Renderer.OverlaySource?.Invoke().Brush);
            Check($"the brush is drawn on the ground: 5 cells across ({(brush is { } b ? $"{b.Radius * 2:0.#} wide, {(b.Square ? "square" : "round")}" : "none")})",
                  brush is { Radius: 25, Square: false });
            Wait("the line", () => ReadTextureUsage().Slots == usage.Slots + fresh.Tiles, 5);
            Check($"the terrain texture's share grew with {fresh.Name}: {usage.Slots} to {ReadTextureUsage().Slots} slots, " +
                  $"{Ui(() => Editor.TextureUsage.AtlasPercent)}% used",
                  ReadTextureUsage().Slots == usage.Slots + fresh.Tiles &&
                  Wait("the model", () => Editor.TextureUsage.AtlasPercent == ReadTextureUsage().Percent, 5));
            Shot("textures-02-painted");

            // 5. Ctrl+Z: the texture, the undo count and the terrain texture back.
            var atlasPainted = Ui(() => Editor.MapEdit.AtlasRevision);
            atlasUploads = Ui(() => Renderer.AtlasUploads);
            Key(mapHandle, 'Z', 0x11);
            Wait("undo", () => Editor.MapEdit.UndoCount == undoBefore, 10);
            Wait("the view's terrain texture", () => Renderer.AtlasUploads > atlasUploads, 10);
            var undone = ReadTextureCells();
            Check($"Ctrl+Z put {undone.ClassAt(cell)} back under the press", undone.ClassAt(cell) == before);
            Check($"the map's texture classes are as they were ({string.Join(", ", undone.Classes.Select(c => c.Name))})",
                  undone.Classes.Select(c => c.Name).SequenceEqual(cells.Classes.Select(c => c.Name)));
            Check($"the blends are as they were ({undone.Blended})", undone.Blended == cells.Blended);
            Check($"the terrain texture's share is back: {ReadTextureUsage().Slots} slots",
                  Wait("the line", () => ReadTextureUsage().Slots == usage.Slots && Editor.TextureUsage.AtlasPercent == usage.Percent, 5));
            Check($"the terrain texture was made again ({atlasPainted} to {Ui(() => Editor.MapEdit.AtlasRevision)}) and uploaded",
                  Ui(() => Editor.MapEdit.AtlasRevision) > atlasPainted && Ui(() => Renderer.AtlasUploads) > atlasUploads);
            Shot("textures-03-undone");

            // 6. The Eyedropper: the texture under a click becomes the one to paint with.
            Check("Eyedropper is chosen", Invoke("textures.tool.eyedropper"));
            Wait("eyedropper", () => Editor.MapEditor.Tool == "eyedropper", 10);
            var brushCell = Ui(() => Renderer.OverlaySource?.Invoke().Brush);
            Click(middle);
            Wait("the picked texture", () => Editor.MapEditor.Texture == before, 10);
            Check($"a click picked {Ui(() => Editor.MapEditor.Texture)}: {Ui(() => Editor.MapEditor.Note)}",
                  Ui(() => Editor.MapEditor.Texture) == before && Ui(() => Editor.MapEdit.UndoCount) == undoBefore);
            Check("the Eyedropper's cell is drawn (one cell, square)",
                  Ui(() => Renderer.OverlaySource?.Invoke().Brush) is { Radius: 5, Square: true } || brushCell is { Radius: 5, Square: true });

            // 7. Fill: the region under the click takes the texture, one step; Ctrl+Z.
            Check("Fill is chosen", Invoke("textures.tool.fill"));
            Wait("fill", () => Editor.MapEditor.Tool == "fill", 10);
            Check($"{fresh.Name} is chosen again in the palette", Choose(fresh.Name));
            Click(middle);
            Wait("the fill's step", () => Editor.MapEdit.UndoCount == undoBefore + 1, 10);
            var filled = ReadTextureCells();
            var region = filled.Tiles.Select((_, n) => n).Count(n => filled.ClassAt(n) == fresh.Name);
            Check($"Fill: the cell under the click is {filled.ClassAt(cell)}, {region} cells of it, one step: {Ui(() => Editor.MapEditor.Note)}",
                  filled.ClassAt(cell) == fresh.Name && region > 0 && Ui(() => Editor.MapEdit.UndoCount) == undoBefore + 1);
            Shot("textures-04-filled");
            Key(mapHandle, 'Z', 0x11);
            Wait("undo", () => Editor.MapEdit.UndoCount == undoBefore, 10);
            Settle(300);
            Check($"Ctrl+Z: {ReadTextureCells().ClassAt(cell)} under the click again", ReadTextureCells().ClassAt(cell) == before);

            // 8. Blend: the edges of the region under the click blended outward (a step when there is an edge to blend).
            Check("Blend is chosen", Invoke("textures.tool.blend"));
            Wait("blend", () => Editor.MapEditor.Tool == "blend", 10);
            var serial = Ui(() => Editor.MapEditor.NoteSerial);
            var blendsBefore = ReadTextureCells().Blended;
            Click(middle);
            Wait("the blend's note", () => Editor.MapEditor.NoteSerial != serial, 10);
            Settle(300);
            var steps = Ui(() => Editor.MapEdit.UndoCount) - undoBefore;
            var blendsAfter = ReadTextureCells().Blended;
            Check($"Blend answered: {Ui(() => Editor.MapEditor.Note)} ({steps} step, {blendsAfter - blendsBefore} more blended cells)",
                  Ui(() => Editor.MapEditor.Note).Length > 0 && steps is 0 or 1 && (steps == 0 || blendsAfter != blendsBefore));
            Shot("textures-05-blend");
            if (steps == 1)
            {
                Key(mapHandle, 'Z', 0x11);
                Wait("undo", () => Editor.MapEdit.UndoCount == undoBefore, 10);
                Settle(300);
                Check($"Ctrl+Z: the blends as they were ({ReadTextureCells().Blended})", ReadTextureCells().Blended == blendsBefore);
            }

            // 9. The tool kept: the Textures tool gives Blend again; the Object tool.
            Check("the Object tool is chosen", Invoke("placement.tool.object"));
            Wait("object", () => Editor.MapEditor.Tool == "object", 10);
            Check("the Textures tool again gives the texture tool used last (blend)",
                  Invoke("placement.tool.textures") && Wait("blend", () => Editor.MapEditor.Tool == "blend", 10));
            Check("the Object tool is chosen", Invoke("placement.tool.object"));
            Wait("object", () => Editor.MapEditor.Tool == "object", 10);
            Check("the store's tool is object", Ui(() => Editor.MapEditor.Tool) == "object");
        }

        /// The open map's passability as the store has it (map, map_terrain_data): the stored bits (rows of (width + 7) / 8
        /// bytes, what the game's pathfinder reads), their count, each cell's cliff info and the heights, what the
        /// passability check reads back after each edit.
        private sealed record PassabilityCells(int Width, int Height, int Border, byte[] Bits, long Stored, short[] CliffInfo,
                                               byte[] Heights, Vector4 PlayableArea)
        {
            /// The cell under a ground point (border included).
            public (int X, int Y) Cell(Vector2 point) => ((int)MathF.Floor(point.X / 10) + Border, (int)MathF.Floor(point.Y / 10) + Border);

            /// The middle of a cell on the ground (world units).
            public Vector2 Middle(int x, int y) => new((x - Border + 0.5f) * 10, (y - Border + 0.5f) * 10);

            /// The cell's stored bit (set: impassable).
            public bool Impassable(int x, int y) =>
                x >= 0 && y >= 0 && x < Width && y < Height && (Bits.ElementAtOrDefault(y * ((Width + 7) / 8) + (x >> 3)) & (1 << (x & 7))) != 0;

            public short CliffInfoAt(int x, int y) => x >= 0 && y >= 0 && x < Width && y < Height ? CliffInfo.ElementAtOrDefault(y * Width + x) : (short)0;

            /// The largest height step between the cell's corners (world units): the engine's rule makes a cell over
            /// 9.8 a cliff (PATHFIND_CLIFF_SLOPE_LIMIT_F).
            public float Step(int x, int y)
            {
                if (x < 0 || y < 0 || x + 1 >= Width || y + 1 >= Height || Heights.Length < Width * Height) return 0;
                float At(int i, int j) => Heights[j * Width + i] * 0.625f;
                var corners = new[] { At(x, y), At(x + 1, y), At(x, y + 1), At(x + 1, y + 1) };
                return corners.Max() - corners.Min();
            }

            /// Whether the cell is inside the playable area.
            public bool Playable(int x, int y)
            {
                var middle = Middle(x, y);
                return middle.X > PlayableArea.X && middle.Y > PlayableArea.Y && middle.X < PlayableArea.Z && middle.Y < PlayableArea.W;
            }
        }

        private static PassabilityCells ReadPassability()
        {
            using var connection = new SqliteConnection(new SqliteConnectionStringBuilder
            {
                DataSource = Native.DbPath, Mode = SqliteOpenMode.ReadOnly, Pooling = false
            }.ToString());
            connection.Open();
            using var command = connection.CreateCommand();
            static byte[] Bytes(object value) => value as byte[] ?? [];
            int width = 0, height = 0, border = 0;
            byte[] heights = [];
            var playable = Vector4.Zero;
            command.CommandText = "SELECT width, height, border, heights, playable_x0, playable_y0, playable_x1, playable_y1 FROM map WHERE id = 1";
            using (var reader = command.ExecuteReader())
            {
                if (reader.Read())
                {
                    width = reader.GetInt32(0);
                    height = reader.GetInt32(1);
                    border = reader.GetInt32(2);
                    heights = Bytes(reader.GetValue(3));
                    playable = new Vector4((float)reader.GetDouble(4), (float)reader.GetDouble(5), (float)reader.GetDouble(6), (float)reader.GetDouble(7));
                }
            }
            byte[] bits = [];
            short[] cliffInfo = [];
            long stored = 0;
            command.CommandText = "SELECT cell_cliff_state, stored_cliff_cells, cliff_info_indexes FROM map_terrain_data WHERE id = 1";
            using (var reader = command.ExecuteReader())
            {
                if (reader.Read())
                {
                    bits = Bytes(reader.GetValue(0));
                    stored = reader.GetInt64(1);
                    var infos = Bytes(reader.GetValue(2));
                    cliffInfo = new short[infos.Length / 2];
                    Buffer.BlockCopy(infos, 0, cliffInfo, 0, cliffInfo.Length * 2);
                }
            }
            return new PassabilityCells(width, height, border, bits, stored, cliffInfo, heights, playable);
        }

        /// The passability overlay's indices the store has for the terrain chunk (32 x 32 cells) holding a cell.
        private static long ChunkImpassableBytes(int x, int y)
        {
            using var connection = new SqliteConnection(new SqliteConnectionStringBuilder
            {
                DataSource = Native.DbPath, Mode = SqliteOpenMode.ReadOnly, Pooling = false
            }.ToString());
            connection.Open();
            using var command = connection.CreateCommand();
            command.CommandText = $"""
                                   SELECT length(impassable_indices) FROM map_terrain
                                   WHERE x <= {x} AND {x} < x + 32 AND y <= {y} AND {y} < y + 32
                                   """;
            return command.ExecuteScalar() is long length ? length : -1;
        }

        /// The share of an area's pixels that turned red between two frames of the map view (their red over green grew
        /// by more than 40: the passability overlay's translucent red over any ground).
        private static double Reddened(byte[] before, byte[] after, int width, int height, Vector2 at, int radius)
        {
            int red = 0, count = 0;
            for (var y = Math.Max((int)at.Y - radius, 0); y < Math.Min((int)at.Y + radius + 1, height); ++y)
            for (var x = Math.Max((int)at.X - radius, 0); x < Math.Min((int)at.X + radius + 1, width); ++x)
            {
                var i = (y * width + x) * 4;
                if (i + 2 >= Math.Min(before.Length, after.Length)) continue;
                ++count;
                if ((after[i + 2] - after[i + 1]) - (before[i + 2] - before[i + 1]) > 40) ++red;
            }
            return count == 0 ? 0 : red / (double)count;
        }

        /// `--ui-check-passability`: the Passability brush and the Cliff texture tool of the Maps mode with real input
        /// (terrain phase T5): both chosen by their controls in the Textures tool's row, every new "?" with the core's
        /// help; a stroke on flat ground makes the cells under it impassable in one undo step (the stored bits, their
        /// count, the chunk's overlay, the red drawn over the ground), Ctrl+Z puts the bits back byte for byte; Passable
        /// on a steep cell clears its bit, Ctrl+Z; the overlay switch with another tool; Cliff texture on a steep cell
        /// stretches it (its cliff info) in one step, Ctrl+Z; the Object tool again.
        private void PassabilityScenario()
        {
            mainHandle = Ui(() => new WindowInteropHelper(window).Handle);
            Log($"END Editor --ui-check-passability on {Environment.MachineName}, GPU {Gpu.Shared.AdapterName}{(Gpu.Shared.Software ? " (WARP)" : "")}");
            Ui(() => window.WindowState = WindowState.Maximized);
            Wait("the game data is read", () => Editor.Status.State is "ready" or "error", 300);
            Check($"the game folder is open: {Ui(() => Editor.Status.Message)}", Ui(() => Editor.Status.State) == "ready");
            Check("the toolbar's Maps segment is clicked", Invoke("toolbar.mode.Maps"));
            var mapName = Ui(() => Editor.Maps.FirstOrDefault(m => m.Path == request.Map)?.Name ?? "");
            Check($"the map list's search is typed into ({mapName})", mapName.Length > 0 && Fill("maps.search", mapName, false));
            Check($"the map {mapName} is clicked in the map list", SelectItem("maps.list", mapName));
            Wait("the map is ready", () => Editor.MapState == "ready" && Editor.MapScene.Key.StartsWith(request.Map + "#"), 180);
            mapHandle = Ui(() => window.MapsScreen.View.Host.Window);
            Wait("the map view's upload", () => Renderer.ShownSceneKey == Editor.MapScene.Key, 60);
            Settle(600);
            var cells = ReadPassability();
            Log($"map {mapName}: {cells.Width} x {cells.Height} samples, {cells.Stored} impassable cells stored, " +
                $"{cells.CliffInfo.Count(c => c != 0)} cells with a cliff info");

            string FieldValue(string id) =>
                Find(id, 5) is { } field && field.TryGetCurrentPattern(ValuePattern.Pattern, out var value) ? ((ValuePattern)value).Current.Value : "";
            void Stroke(IReadOnlyList<Vector2> points)
            {
                Post(mapHandle, 0x0200, 0, Pixel(points[0]));
                Post(mapHandle, 0x0201, 1, Pixel(points[0]));  // WM_LBUTTONDOWN
                Thread.Sleep(60);
                foreach (var point in points.Skip(1))
                {
                    Post(mapHandle, 0x0200, 1, Pixel(point));  // WM_MOUSEMOVE with the left button
                    Thread.Sleep(40);
                }
                Post(mapHandle, 0x0202, 0, Pixel(points[^1]));  // WM_LBUTTONUP
                Settle();
            }
            bool HelpShown(string id, string help)
            {
                if (help.Length == 0 || Find(id) is not { } mark || mark.Current.HelpText != help) return false;
                var shown = Invoke(id) && Find(id + ".text", 5)?.Current.Name == help;
                Invoke(id);  // a second click closes it
                return shown;
            }
            string Term(string term) => Ui(() => Editor.EditorTerms.GetValueOrDefault("terrain/" + term)?.Help ?? "");
            bool OverlayDrawn() => Ui(() => Renderer.OverlaySource?.Invoke().Passability ?? false);
            bool InView(Vector2 p)
            {
                var size = ViewSize;
                return p.X > 20 && p.Y > 20 && p.X < size.X - 20 && p.Y < size.Y - 20;
            }
            // The camera straight above a cell, close enough for a click to hit it (about 20 pixels a cell).
            Vector2? Above(PassabilityCells map, int x, int y)
            {
                var middle = map.Middle(x, y);
                Ui(() =>
                {
                    var camera = Renderer.Camera;
                    camera.Target = new Vector3(middle.X, middle.Y, Editor.MapScene.GroundHeight(middle.X, middle.Y));
                    camera.Yaw = -MathF.PI / 2;
                    camera.Pitch = 1.5f;
                    camera.Distance = 260;
                });
                Settle(600);
                if (Shown(new Vector3(middle.X, middle.Y, Ui(() => Editor.MapScene.GroundHeight(middle.X, middle.Y)))) is not { } point ||
                    !InView(point) || GroundAt(point) is not { } ground || map.Cell(new Vector2(ground.X, ground.Y)) != (x, y))
                    return null;
                return point;
            }
            // A steep cell inside the playable area whose neighbours are steep too (a click a pixel off stays on the
            // cliff): its stored bit set (the engine's rule made it impassable), and when asked without a cliff info.
            (int X, int Y)? SteepCell(PassabilityCells map, bool withoutCliffInfo)
            {
                (int, int)? best = null;
                var bestStep = 0f;
                for (var y = 1; y < map.Height - 2; ++y)
                for (var x = 1; x < map.Width - 2; ++x)
                {
                    var step = map.Step(x, y);
                    if (step <= 9.8f || step <= bestStep || !map.Impassable(x, y) || !map.Playable(x, y)) continue;
                    if (withoutCliffInfo && map.CliffInfoAt(x, y) != 0) continue;
                    var around = true;
                    for (var dy = -1; dy <= 1 && around; ++dy)
                    for (var dx = -1; dx <= 1 && around; ++dx)
                        around = map.Step(x + dx, y + dy) > 7.5f;
                    if (!around) continue;
                    best = (x, y);
                    bestStep = step;
                }
                return best;
            }

            // 1. The Textures tool, then its Passability: the brush with Impassable, the overlay drawn.
            Check("the Textures tool is chosen in the placement bar", Invoke("placement.tool.textures"));
            Wait("the tool", () => Editor.MapEditor.TextureTool, 10);
            Check("the bar shows Paint to Blend, Cliff texture and Passability",
                  new[] { "paint", "fill", "eyedropper", "blend", "cliff_texture", "passability" }.All(t => Find("textures.tool." + t, 5) != null));
            Check("Passability is chosen", Invoke("textures.tool.passability"));
            Wait("passability", () => Editor.MapEditor.Tool == "passability", 10);
            Settle(300);
            var state = Ui(() => Editor.MapEditor);
            Check($"the store's tool is passability, its mode {state.PassabilityMode}, the overlay drawn (passability_visible " +
                  $"{(state.PassabilityVisible ? 1 : 0)}) though not switched on (passability_shown {(state.PassabilityShown ? 1 : 0)})",
                  state.Tool == "passability" && state.PassabilityMode == "impassable" && state.PassabilityVisible && !state.PassabilityShown);
            Check("the bar shows Impassable (on) and Passable, the brush and its width, no texture button",
                  Toggled("passability.mode.impassable") == true && Toggled("passability.mode.passable") == false &&
                  Find("textures.brushShape.round", 5) != null && FieldValue("textures.width").Length > 0 && Find("textures.texture", 1) == null);
            Check("the overlay switch is off", Toggled("map.showPassability") == false);
            BarButtonsShown("the maximized window, Passability");
            Ui(() => Renderer.Camera.Frame(Editor.MapScene, top: true));
            Settle(800);
            Check($"the view draws the overlay: {Ui(() => Renderer.ImpassableIndicesDrawn) / 3} impassable triangles of " +
                  $"{Ui(() => Renderer.ImpassableIndices) / 3} uploaded", OverlayDrawn() &&
                  (cells.Stored == 0 || Ui(() => Renderer.ImpassableIndicesDrawn) > 0));

            // 2. Every new "?": the core's help.
            Check("the \"?\" of the Passability brush shows the core's help", HelpShown("textures.help.tool", Term("passability_brush")));
            Check("the \"?\" of Passable / Impassable shows the core's help", HelpShown("passability.help.mode", Term("passability_mode")));
            Check("the \"?\" of the passability bit shows the core's help", HelpShown("textures.help.passability", Term("passability")));
            Check("the \"?\" of the overlay switch shows the core's help", HelpShown("map.help.passabilityOverlay", Term("passability_overlay")));

            // 3. The brush: 50 wide, 5 cells.
            Check("50 is typed into the brush's width", Fill("textures.width", "50"));
            Wait("the width", () => Editor.MapEditor.HeightSettings.BrushWidth == 50, 10);
            Settle(300);
            Check($"the store's brush is 50 wide, the bar says {Text("textures.cells")}",
                  Ui(() => Editor.MapEditor.HeightSettings.BrushWidth) == 50 && Text("textures.cells") == "5 cells");

            // 4. A stroke on flat ground: the cells under it impassable, one undo step, the overlay red there.
            var size = ViewSize;
            List<Vector2>? path = null;
            for (var dy = 0; dy <= 300 && path == null; dy += 30)
            foreach (var sign in new[] { 1, -1 })
            for (var dx = -300; dx <= 300 && path == null; dx += 60)
            {
                var from = size / 2 + new Vector2(dx, sign * dy);
                var points = Enumerable.Range(0, 9).Select(n => from + new Vector2(n * 12, 0)).ToList();
                if (!points.All(InView)) continue;
                var grounds = points.Select(GroundAt).ToList();
                if (grounds.Any(g => g == null)) continue;
                // No stored bit and no steep cell within 4 cells of the stroke: flat, passable ground.
                var flat = grounds.All(g =>
                {
                    var (cx, cy) = cells.Cell(new Vector2(g!.Value.X, g.Value.Y));
                    for (var y = cy - 4; y <= cy + 4; ++y)
                    for (var x = cx - 4; x <= cx + 4; ++x)
                        if (!cells.Playable(x, y) || cells.Impassable(x, y) || cells.Step(x, y) > 5) return false;
                    return true;
                });
                if (flat) path = points;
            }
            if (path == null)
            {
                Check("flat ground for the stroke is found in the view", false);
                return;
            }
            var press = GroundAt(path[0])!.Value;
            var pressCell = cells.Cell(new Vector2(press.X, press.Y));
            var pathCells = path.Select(p => GroundAt(p)!.Value).Select(g => cells.Cell(new Vector2(g.X, g.Y))).Distinct().ToList();
            Log($"     the stroke: {path.Count} points from {path[0].X:0},{path[0].Y:0} in the view, cell {pressCell} first, {pathCells.Count} cells under it");
            var undoBefore = Ui(() => Editor.MapEdit.UndoCount);
            var uploads = Ui(() => Renderer.TerrainUploads);
            var indicesBefore = Ui(() => Renderer.ImpassableIndices);
            var frameBefore = Frame();
            Stroke(path);
            Wait("the stroke's step", () => Editor.MapEdit.UndoCount == undoBefore + 1, 10);
            Wait("the view", () => Renderer.TerrainUploads > uploads, 10);
            Settle(300);
            var painted = ReadPassability();
            Check($"the cells under the stroke are impassable ({pathCells.Count(c => painted.Impassable(c.X, c.Y))} of {pathCells.Count}, " +
                  "none was)", pathCells.All(c => painted.Impassable(c.X, c.Y)) && pathCells.All(c => !cells.Impassable(c.X, c.Y)));
            Check($"stored_cliff_cells grew from {cells.Stored} to {painted.Stored}", painted.Stored >= cells.Stored + pathCells.Count);
            Check($"one undo step for the whole stroke ({Ui(() => Editor.MapEdit.UndoCount) - undoBefore})",
                  Ui(() => Editor.MapEdit.UndoCount) == undoBefore + 1);
            Check($"the note says what changed: {Ui(() => Editor.MapEditor.Note)}",
                  Ui(() => Editor.MapEditor.Note).StartsWith("Passability brush: impassable") && Ui(() => Editor.MapEditor.NoteKind) != "error");
            Check("passability_visible is 1", Ui(() => Editor.MapEditor.PassabilityVisible));
            var chunkBytes = ChunkImpassableBytes(pressCell.X, pressCell.Y);
            Check($"the chunk under the press has its overlay ({chunkBytes / 12} impassable triangles)", chunkBytes > 0);
            Check($"the view uploaded the overlay ({indicesBefore / 3} to {Ui(() => Renderer.ImpassableIndices) / 3} triangles)",
                  Ui(() => Renderer.ImpassableIndices) > indicesBefore);
            Check("the gesture is over", Ui(() => Editor.MapGesture.Kind).Length == 0);
            var brush = Ui(() => Renderer.OverlaySource?.Invoke().Brush);
            Check($"the brush is drawn on the ground: 5 cells across ({(brush is { } b ? $"{b.Radius * 2:0.#} wide, {(b.Square ? "square" : "round")}" : "none")})",
                  brush is { Radius: 25, Square: false });
            var frameAfter = Frame();
            var middle = path[path.Count / 2];
            var reddened = Reddened(frameBefore.Pixels, frameAfter.Pixels, frameAfter.Width, frameAfter.Height, middle, 2);
            Check($"the stroke shows red in the view ({reddened:P0} of the pixels at its middle turned red)", reddened >= 0.5);
            Shot("passability-01-stroke");

            // 5. Ctrl+Z: the bits back byte for byte.
            uploads = Ui(() => Renderer.TerrainUploads);
            Key(mapHandle, 'Z', 0x11);
            Wait("undo", () => Editor.MapEdit.UndoCount == undoBefore, 10);
            Wait("the view", () => Renderer.TerrainUploads > uploads, 10);
            Settle(300);
            var undone = ReadPassability();
            Check($"Ctrl+Z put cell_cliff_state back byte for byte ({undone.Bits.Length} bytes) and stored_cliff_cells ({undone.Stored})",
                  undone.Bits.SequenceEqual(cells.Bits) && undone.Stored == cells.Stored);
            Check($"the undo count is back ({Ui(() => Editor.MapEdit.UndoCount)})", Ui(() => Editor.MapEdit.UndoCount) == undoBefore);
            var cleared = Reddened(frameBefore.Pixels, Frame().Pixels, frameAfter.Width, frameAfter.Height, middle, 2);
            Check($"the red is gone there ({cleared:P0})", cleared < 0.2);
            Shot("passability-02-undone");

            // 6. Passable on a steep cell: its bit cleared; Ctrl+Z.
            if (SteepCell(cells, false) is not { } steep)
            {
                Check("the map has a steep impassable cell in its playable area", false);
                return;
            }
            Log($"     a steep cell: {steep} (corners {cells.Step(steep.X, steep.Y):0.###} apart, cliff info {cells.CliffInfoAt(steep.X, steep.Y)})");
            Check("Passable is chosen", Invoke("passability.mode.passable"));
            Wait("passable", () => Editor.MapEditor.PassabilityMode == "passable", 10);
            Check("the store's mode is passable, the bar shows it on", Ui(() => Editor.MapEditor.PassabilityMode) == "passable" &&
                  Toggled("passability.mode.passable") == true);
            if (Above(cells, steep.X, steep.Y) is not { } steepPoint)
            {
                Check("the steep cell is under a point of the view", false);
                return;
            }
            Click(steepPoint);
            Wait("the click's step", () => Editor.MapEdit.UndoCount == undoBefore + 1, 10);
            var opened = ReadPassability();
            Check($"a click made the steep cell passable (its bit cleared; {cells.Stored - opened.Stored} cells): {Ui(() => Editor.MapEditor.Note)}",
                  !opened.Impassable(steep.X, steep.Y) && opened.Stored < cells.Stored && Ui(() => Editor.MapEdit.UndoCount) == undoBefore + 1);
            Shot("passability-03-passable");
            Key(mapHandle, 'Z', 0x11);
            Wait("undo", () => Editor.MapEdit.UndoCount == undoBefore, 10);
            Settle(300);
            var back = ReadPassability();
            Check("Ctrl+Z: the steep cell impassable again, cell_cliff_state byte for byte",
                  back.Impassable(steep.X, steep.Y) && back.Bits.SequenceEqual(cells.Bits) && Ui(() => Editor.MapEdit.UndoCount) == undoBefore);
            Check("Impassable is chosen again", Invoke("passability.mode.impassable") &&
                  Wait("impassable", () => Editor.MapEditor.PassabilityMode == "impassable", 10));

            // 7. The overlay switch with another tool.
            Check("the Object tool is chosen", Invoke("placement.tool.object"));
            Wait("object", () => Editor.MapEditor.Tool == "object", 10);
            Settle(300);
            Check($"with the Object tool the overlay is not drawn (passability_visible {(Ui(() => Editor.MapEditor.PassabilityVisible) ? 1 : 0)})",
                  !Ui(() => Editor.MapEditor.PassabilityVisible) && !OverlayDrawn());
            var hidden = Frame();
            Check("the overlay switch is clicked", Invoke("map.showPassability"));
            Wait("the overlay", () => Editor.MapEditor.PassabilityShown, 10);
            Settle(300);
            Check($"the store: passability_shown {(Ui(() => Editor.MapEditor.PassabilityShown) ? 1 : 0)}, passability_visible " +
                  $"{(Ui(() => Editor.MapEditor.PassabilityVisible) ? 1 : 0)}, the switch on",
                  Ui(() => Editor.MapEditor.PassabilityShown && Editor.MapEditor.PassabilityVisible) && Toggled("map.showPassability") == true);
            var shownFrame = Frame();
            var steepRed = Reddened(hidden.Pixels, shownFrame.Pixels, shownFrame.Width, shownFrame.Height, steepPoint, 4);
            Check($"the view draws it with the Object tool ({Ui(() => Renderer.ImpassableIndicesDrawn) / 3} triangles; the steep cell " +
                  $"{steepRed:P0} red)", OverlayDrawn() && Ui(() => Renderer.ImpassableIndicesDrawn) > 0 && steepRed >= 0.5);
            Shot("passability-04-overlay");
            Check("the overlay switch is clicked again", Invoke("map.showPassability"));
            Wait("no overlay", () => !Editor.MapEditor.PassabilityShown, 10);
            Settle(300);
            Check("the overlay is off: passability_shown 0, passability_visible 0, the switch off",
                  !Ui(() => Editor.MapEditor.PassabilityShown || Editor.MapEditor.PassabilityVisible) && Toggled("map.showPassability") == false &&
                  !OverlayDrawn());

            // 8. Cliff texture: a click on a steep cell stretches its texture (its cliff info), one step; Ctrl+Z.
            Check("the Textures tool again gives the Passability brush used last",
                  Invoke("placement.tool.textures") && Wait("passability", () => Editor.MapEditor.Tool == "passability", 10));
            Check("Cliff texture is chosen", Invoke("textures.tool.cliff_texture"));
            Wait("cliff texture", () => Editor.MapEditor.Tool == "cliff_texture", 10);
            Settle(300);
            Check("the store's tool is cliff_texture, no texture button, no overlay",
                  Ui(() => Editor.MapEditor.Tool) == "cliff_texture" && Find("textures.texture", 1) == null &&
                  !Ui(() => Editor.MapEditor.PassabilityVisible));
            Check("the \"?\" of Cliff texture shows the core's help", HelpShown("textures.help.tool", Term("cliff_texture")));
            Check("the \"?\" of the cliff info shows the core's help", HelpShown("textures.help.cliffInfo", Term("cliff_info")));
            if (SteepCell(cells, true) is not { } cliff)
            {
                Check("the map has a steep cell without a cliff info in its playable area", false);
                return;
            }
            Log($"     a cliff cell: {cliff} (corners {cells.Step(cliff.X, cliff.Y):0.###} apart, cliff info 0)");
            if (Above(cells, cliff.X, cliff.Y) is not { } cliffPoint)
            {
                Check("the cliff cell is under a point of the view", false);
                return;
            }
            var serial = Ui(() => Editor.MapEditor.NoteSerial);
            Click(cliffPoint);
            Wait("the cliff texture's note", () => Editor.MapEditor.NoteSerial != serial, 10);
            Wait("the cliff texture's step", () => Editor.MapEdit.UndoCount == undoBefore + 1, 10);
            var stretched = ReadPassability();
            var changedInfos = stretched.CliffInfo.Where((info, n) => n < cells.CliffInfo.Length && info != cells.CliffInfo[n]).Count();
            Check($"the click stretched the cliff: its cliff info {stretched.CliffInfoAt(cliff.X, cliff.Y)} ({changedInfos} cells changed), " +
                  $"one step: {Ui(() => Editor.MapEditor.Note)}",
                  stretched.CliffInfoAt(cliff.X, cliff.Y) != 0 && Ui(() => Editor.MapEdit.UndoCount) == undoBefore + 1 &&
                  Ui(() => Editor.MapEditor.NoteKind) != "error");
            var cliffBrush = Ui(() => Renderer.OverlaySource?.Invoke().Brush);
            Check("the Cliff texture's cell is drawn (one cell, square)", cliffBrush is { Radius: 5, Square: true });
            Shot("passability-05-cliff-texture");
            Key(mapHandle, 'Z', 0x11);
            Wait("undo", () => Editor.MapEdit.UndoCount == undoBefore, 10);
            Settle(300);
            var unstretched = ReadPassability();
            Check($"Ctrl+Z: the cliff infos as they were (the cell's {unstretched.CliffInfoAt(cliff.X, cliff.Y)}), the undo count back",
                  unstretched.CliffInfo.SequenceEqual(cells.CliffInfo) && Ui(() => Editor.MapEdit.UndoCount) == undoBefore);

            // 9. The Object tool again.
            Check("the Object tool is chosen", Invoke("placement.tool.object"));
            Wait("object", () => Editor.MapEditor.Tool == "object", 10);
            Check("the store's tool is object", Ui(() => Editor.MapEditor.Tool) == "object");
        }

        /// The Water tool's height field is shown whole and wide enough for the highest height,
        /// "159.375" (the field cut by the panels it is in, in device-independent pixels).
        private void HeightFieldFits(string where)
        {
            Settle(300);
            var (shown, needed) = Ui(() =>
            {
                if (Descendant(window, "water.height") is not System.Windows.Controls.TextBox box) return (0.0, double.PositiveInfinity);
                var text = new System.Windows.Media.FormattedText("159.375", CultureInfo.InvariantCulture, FlowDirection.LeftToRight,
                                                                  new System.Windows.Media.Typeface(box.FontFamily, box.FontStyle, box.FontWeight, box.FontStretch),
                                                                  box.FontSize, box.Foreground, System.Windows.Media.VisualTreeHelper.GetDpi(box).PixelsPerDip);
                // The text, the field's padding and border, and the 2 + 2 of the text view inside it.
                var needed = text.WidthIncludingTrailingWhitespace + box.Padding.Left + box.Padding.Right +
                             box.BorderThickness.Left + box.BorderThickness.Right + 4;
                return (ShownWidth(box), needed);
            });
            Check($"{where}: the tool's height field is shown {shown:0.#} wide, \"159.375\" needs {needed:0.#}", shown >= needed);
        }

        /// Every tool of the placement bar and its Undo, Redo and Save As are shown whole: not cut by the
        /// panels they are in nor by the window.
        private void BarButtonsShown(string where)
        {
            Settle(300);
            string[] ids = ["placement.tool.object", "placement.tool.waypoint", "placement.tool.road", "placement.tool.bridge",
                            "placement.tool.polygon", "placement.tool.water", "placement.tool.heights", "placement.tool.textures",
                            "placement.undo",
                            "placement.redo", "placement.saveAs"];
            foreach (var id in ids)
            {
                var (shown, whole) = Ui(() =>
                {
                    if (Descendant(window, id) is not { } element) return (Rect.Empty, Rect.Empty);
                    return (ShownRect(element), element.TransformToAncestor(window).TransformBounds(new Rect(element.RenderSize)));
                });
                var ok = !whole.IsEmpty && !shown.IsEmpty && whole.Width > 0 && shown.Width >= whole.Width - 0.5 &&
                         shown.Height >= whole.Height - 0.5;
                Check($"{where}: {id} is shown whole ({(shown.IsEmpty ? "0 x 0" : $"{shown.Width:0.#} x {shown.Height:0.#}")} of " +
                      $"{(whole.IsEmpty ? "none" : $"{whole.Width:0.#} x {whole.Height:0.#}")})", ok);
            }
            // The map's status at the right of the Models / Markers row stays clear of the checkboxes and the layer's "?".
            var (message, help) = Ui(() =>
            {
                Rect Bounds(string id) => Descendant(window, id) is { } element && element.IsVisible
                    ? element.TransformToAncestor(window).TransformBounds(new Rect(element.RenderSize)) : Rect.Empty;
                var text = Descendant(window, "map.message") is { } shownText ? ShownRect(shownText) : Rect.Empty;
                return (text, Bounds("polygon.help.layer"));
            });
            Check($"{where}: the map's status ({(message.IsEmpty ? "none" : $"x {message.Left:0} to {message.Right:0}")}) does not run over " +
                  $"the layer's \"?\" ({(help.IsEmpty ? "none" : $"x {help.Left:0} to {help.Right:0}")})",
                  message.IsEmpty || help.IsEmpty || !message.IntersectsWith(help));
        }

        /// The element of the window with that automation id (the WPF element, not its UI Automation peer).
        private static FrameworkElement? Descendant(System.Windows.Media.Visual parent, string id)
        {
            for (int n = 0; n < System.Windows.Media.VisualTreeHelper.GetChildrenCount(parent); ++n)
            {
                if (System.Windows.Media.VisualTreeHelper.GetChild(parent, n) is not System.Windows.Media.Visual child) continue;
                if (child is FrameworkElement element && System.Windows.Automation.AutomationProperties.GetAutomationId(element) == id)
                    return element;
                if (Descendant(child, id) is { } found) return found;
            }
            return null;
        }

        /// How wide an element is on screen: its box cut by the layout clip of every panel it is in (a
        /// panel given less room than it asked for keeps its size and is clipped) and by the window.
        private double ShownWidth(FrameworkElement element)
        {
            var shown = ShownRect(element);
            return shown.IsEmpty ? 0 : shown.Width;
        }

        /// The part of an element shown on screen, in the window's coordinates: its box cut by the layout
        /// clip of every panel it is in and by the window (empty when hidden).
        private Rect ShownRect(FrameworkElement element)
        {
            if (!element.IsVisible) return Rect.Empty;
            var shown = element.TransformToAncestor(window).TransformBounds(new Rect(element.RenderSize));
            for (System.Windows.DependencyObject? current = element; current is UIElement visual && !ReferenceEquals(visual, window);
                 current = System.Windows.Media.VisualTreeHelper.GetParent(current))
            {
                var toWindow = visual.TransformToAncestor(window);
                if (!ReferenceEquals(visual, element)) shown.Intersect(toWindow.TransformBounds(new Rect(visual.RenderSize)));
                if (visual is FrameworkElement framed && System.Windows.Controls.Primitives.LayoutInformation.GetLayoutClip(framed) is { } clip)
                    shown.Intersect(toWindow.TransformBounds(clip.Bounds));
                if (shown.IsEmpty) return Rect.Empty;
            }
            shown.Intersect(new Rect(window.RenderSize));
            return shown;
        }

        private static bool Do(Action action)
        {
            action();
            return true;
        }

        private bool SelectRow(string name)
        {
            Settle(300);
            return Ui(() => window.Objects.Selected?.Name) == name;
        }

        /// A Ctrl shortcut typed into the window (the focus is on the map view or a control of it).
        private bool PostShortcut(char key, params int[] modifiers)
        {
            Ui(() => window.Activate());
            Key(mapHandle, key, modifiers);
            Settle(300);
            return true;
        }

        private static bool processRuns(long pid)
        {
            try
            {
                using var process = Process.GetProcessById((int)pid);
                return !process.HasExited;
            }
            catch (ArgumentException)
            {
                return false;
            }
        }

        private static string ReadShared(string path)
        {
            if (path.Length == 0) return "";
            try
            {
                using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete);
                return new StreamReader(stream).ReadToEnd();
            }
            catch (IOException)
            {
                return "";
            }
        }
    }
}
