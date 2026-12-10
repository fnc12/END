using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using EndEditor.Core;

namespace EndEditor.Views;

/// The open map's END triggers, Warcraft III style (END-TRIGGERS-DESIGN.md 12.1, the same as
/// macos/Triggers.swift): the tree of categories and triggers on the left; the selected trigger on the
/// right, its events, conditions and actions as phrases with the arguments as links (a click opens the
/// argument dialog, nested ones too), lines dragged by their handle (≡) onto another row, turned off
/// and on, deleted; a text view with Apply and the errors at their line and column; the variables
/// dialog; the last test play's runtime errors (END-TRIGGERS-DESIGN.md 10.3): the failed triggers
/// marked in the tree, the failing line red with the error, a list of them that selects the trigger
/// and its line. Purple: what differs from its default. Every engine term (the object events, KindOf,
/// ObjectStatus, DeathType, the kill scored) has a "?" with the core's help. The core decides; this
/// panel draws the store.
public sealed class TriggersPanel : Grid
{
    public static readonly Brush Purple = new SolidColorBrush(Color.FromRgb(0x9E, 0x40, 0xD9));
    private static readonly Brush LinkBrush = new SolidColorBrush(Color.FromRgb(0x0A, 0x5F, 0xC8));
    private static readonly Brush DropBrush = new SolidColorBrush(Color.FromArgb(0x40, 0x0A, 0x5F, 0xC8));
    private static readonly Brush FocusBrush = new SolidColorBrush(Color.FromArgb(0x30, 0xE0, 0x20, 0x20));

    private readonly EditorModel editor;
    private readonly Window owner;
    private readonly TreeView tree;
    private readonly TextBlock counts;
    private readonly StackPanel runErrors;
    // The line a click on a test play error (or on the line) chose: marked and scrolled to.
    private string focusedLine = "";
    private readonly StackPanel detail;
    private string selected = "";
    private bool showText;
    private string draft = "";
    private string draftOf = "";
    private string draftMap = "";
    private long appliedSerial = -1;
    // A drag of a line by its handle: the line, and the rows it can be dropped on.
    private TriggerLineItem? dragging;
    private readonly List<(FrameworkElement Row, TriggerLineItem Line)> rows = [];
    private FrameworkElement? dropRow;

    public TriggersPanel(EditorModel editor, Window owner)
    {
        this.editor = editor;
        this.owner = owner;
        ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(300) });
        ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
        Background = SystemColors.WindowBrush;
        this.Id("triggers.panel");

        var left = new DockPanel { Margin = new Thickness(6) };
        var buttons = new WrapPanel();
        buttons.Children.Add(Ui.Button("New Category…", () => NameDialog("New category", "triggers.newCategoryName", null,
                                                                          (name, _) => editor.Send(CommandText.Of("triggers.category.add", name))),
                                       "triggers.newCategory"));
        buttons.Children.Add(Ui.Button("New Trigger…", () => NameDialog("New trigger", "triggers.newTriggerName",
                                                                         editor.MapTriggers.Categories.Select(c => c.Name).ToList(),
                                                                         (name, category) =>
                                                                         {
                                                                             selected = name;
                                                                             editor.Send(CommandText.Of("triggers.add", category, name));
                                                                         }),
                                       "triggers.newTrigger"));
        buttons.Children.Add(Ui.Button("Variables…", () => new VariablesDialog(editor, owner).Show(), "triggers.variables"));
        DockPanel.SetDock(buttons, Dock.Top);
        left.Children.Add(buttons);
        counts = Ui.Text("", 11, Ui.Secondary).Id("triggers.counts");
        counts.Margin = new Thickness(2, 4, 0, 4);
        DockPanel.SetDock(counts, Dock.Top);
        left.Children.Add(counts);
        runErrors = new StackPanel { Margin = new Thickness(2, 0, 0, 6) };
        DockPanel.SetDock(runErrors, Dock.Top);
        left.Children.Add(runErrors);
        tree = new TreeView().Id("triggers.tree");
        tree.SelectedItemChanged += (_, _) =>
        {
            if (tree.SelectedItem is TreeViewItem { Tag: string name } && name != selected)
            {
                selected = name;
                showText = false;
                focusedLine = "";
                FillDetail();
            }
        };
        left.Children.Add(tree);
        Children.Add(left);

        detail = new StackPanel { Margin = new Thickness(12) };
        var scroll = new ScrollViewer { Content = detail, VerticalScrollBarVisibility = ScrollBarVisibility.Auto };
        SetColumn(scroll, 1);
        Children.Add(new Border { BorderBrush = SystemColors.ActiveBorderBrush, BorderThickness = new Thickness(1, 0, 0, 0) });
        Children.Add(scroll);
        PreviewMouseMove += (_, e) => DragMove(e);
        PreviewMouseLeftButtonUp += (_, e) => DragEnd(e);
    }

    public static string Quoted(string text) => "\"" + text.Replace("\\", "\\\\").Replace("\"", "\\\"") + "\"";

    private Window? nameWindow;  // one name dialog at a time

    private TriggerItem? Selected => editor.MapTriggers.Triggers.FirstOrDefault(t => t.Name == selected);

    public void Refresh()
    {
        var triggers = editor.MapTriggers;
        counts.Text = $"triggers: {triggers.Triggers.Count}, variables: {triggers.Variables.Count}, errors: {triggers.ErrorTotal}";
        counts.Foreground = triggers.ErrorTotal > 0 ? Ui.ErrorBrush : Ui.Secondary;
        FillRunErrors(triggers);
        tree.Items.Clear();
        foreach (var trigger in triggers.Triggers.Where(t => t.Category.Length == 0)) tree.Items.Add(TreeRow(trigger));
        foreach (var category in triggers.Categories)
        {
            var folder = new TreeViewItem
            {
                Header = new TextBlock { Text = "📁 " + category.Name, Foreground = category.Purple ? Purple : SystemColors.ControlTextBrush },
                IsExpanded = true,
            }.Id("triggers.category." + category.Name);
            var menu = new ContextMenu();
            var delete = new MenuItem { Header = "Delete Category" };
            delete.Click += (_, _) => editor.Send(CommandText.Of("triggers.category.delete", category.Name));
            menu.Items.Add(delete);
            folder.ContextMenu = menu;
            foreach (var trigger in triggers.Triggers.Where(t => t.Category == category.Name)) folder.Items.Add(TreeRow(trigger));
            tree.Items.Add(folder);
        }
        FillDetail();
    }

    /// The last test play's runtime errors, red, one row each; a click selects the trigger and its line
    /// (a start value's error opens the variables).
    private void FillRunErrors(MapTriggers triggers)
    {
        runErrors.Children.Clear();
        if (triggers.RunErrors.Count == 0) return;
        var count = triggers.RunErrors.Count;
        runErrors.Children.Add(Ui.Text($"Last test play: {count} runtime error{(count == 1 ? "" : "s")}", 11, Ui.ErrorBrush, FontWeights.SemiBold)
                                   .Id("triggers.runErrors"));
        var list = new StackPanel();
        for (var index = 0; index < count; index++)
        {
            var runError = triggers.RunErrors[index];
            var subject = runError.Subject.Length == 0 ? "Start values" : runError.Subject;
            var entry = new Button
            {
                Content = new TextBlock { Text = $"{subject}, {runError.LinePath}, frame {runError.Frame}: {runError.Message}",
                                          TextWrapping = TextWrapping.Wrap, FontSize = 11 },
                Foreground = Ui.ErrorBrush, Background = Brushes.Transparent, BorderThickness = new Thickness(0),
                HorizontalContentAlignment = HorizontalAlignment.Left, Padding = new Thickness(0, 1, 0, 1), Cursor = Cursors.Hand,
                ToolTip = runError.TriggerId == 0 && runError.TriggerName.Length > 0
                    ? $"This map has no trigger {runError.TriggerName} any more" : "Show the line",
            }.Id("triggers.runError." + index);
            AutomationProperties.SetName(entry, $"{subject}, {runError.LinePath}: {runError.Message}");
            entry.Click += (_, _) => ChooseRunError(runError);
            list.Children.Add(entry);
        }
        runErrors.Children.Add(new ScrollViewer { Content = list, MaxHeight = 120, VerticalScrollBarVisibility = ScrollBarVisibility.Auto });
    }

    private void ChooseRunError(TriggerRunErrorItem runError)
    {
        if (runError.TriggerName.Length == 0)
        {
            new VariablesDialog(editor, owner).Show();
            return;
        }
        if (runError.TriggerId == 0) return;
        selected = runError.TriggerName;
        showText = false;
        focusedLine = runError.LinePath;
        Refresh();
    }

    private TreeViewItem TreeRow(TriggerItem trigger)
    {
        // Its place in the run order (one list for the map; categories do not change it).
        var header = Ui.Row(Ui.Text($"{trigger.Position + 1}. ", 11, Ui.Secondary).Tip($"Runs {trigger.Position + 1} in the map's run order"),
                            new TextBlock { Text = "⚡ " + trigger.Name, Foreground = trigger.Purple ? Purple : SystemColors.ControlTextBrush,
                                            TextDecorations = trigger.Enabled ? null : TextDecorations.Strikethrough });
        if (trigger.ErrorCount > 0) header.Children.Add(Ui.Text($"  errors: {trigger.ErrorCount}", 11, Ui.ErrorBrush));
        if (trigger.Failed) header.Children.Add(Ui.Text("  ⚠ failed in test play", 11, Ui.ErrorBrush).Id("triggers.failed." + trigger.Name));
        var item = new TreeViewItem { Header = header, Tag = trigger.Name, IsSelected = trigger.Name == selected }
            .Id("triggers.tree." + trigger.Name);
        AutomationProperties.SetName(item, trigger.Name);
        return item;
    }

    private void FillDetail()
    {
        detail.Children.Clear();
        rows.Clear();
        if (Selected is not { } trigger)
        {
            detail.Children.Add(Ui.Text(editor.MapTriggers.Triggers.Count == 0 ? "This map has no triggers yet: New Trigger… adds one."
                                                                              : "Choose a trigger", 13, Ui.Secondary));
            return;
        }
        var name = Ui.CommitField(trigger.Name, fresh =>
        {
            if (fresh.Length == 0 || fresh == trigger.Name) return;
            selected = fresh;
            editor.Send(CommandText.Of("triggers.rename", trigger.Name, fresh));
        }, "trigger.name", 300);
        name.FontSize = 15;
        name.Foreground = trigger.Purple ? Purple : SystemColors.ControlTextBrush;
        var categories = new List<(string, string)> { ("(none)", "") };
        categories.AddRange(editor.MapTriggers.Categories.Select(c => (c.Name, c.Name)));
        var category = Ui.Choice(categories, trigger.Category, c => editor.Send(CommandText.Of("triggers.move", trigger.Name, c, "1000000")),
                                 "trigger.category", 180);
        detail.Children.Add(Ui.Row(name, Ui.Text("  Category ", 12, Ui.Secondary), category,
                                   Ui.Button("Delete", () => editor.Send(CommandText.Of("triggers.delete", trigger.Name)), "trigger.delete")));
        var enabled = Ui.Check("Enabled", trigger.Enabled,
                               on => editor.Send(CommandText.Of("triggers.flags", trigger.Name, on ? "1" : "0", trigger.InitiallyOn ? "1" : "0")),
                               "trigger.enabled");
        var initially = Ui.Check("Initially on", trigger.InitiallyOn,
                                 on => editor.Send(CommandText.Of("triggers.flags", trigger.Name, trigger.Enabled ? "1" : "0", on ? "1" : "0")),
                                 "trigger.initiallyOn");
        var view = Ui.Segments([("Lines", "lines"), ("Text", "text")], showText ? "text" : "lines", value =>
        {
            showText = value == "text";
            FillDetail();
        }, "trigger.view");
        var count = editor.MapTriggers.Triggers.Count;
        var earlier = Ui.Button("Earlier", () => editor.Send(CommandText.Of("triggers.run_order", trigger.Name, (trigger.Position - 1).ToString())),
                                "trigger.runEarlier");
        earlier.IsEnabled = trigger.Position > 0;
        var later = Ui.Button("Later", () => editor.Send(CommandText.Of("triggers.run_order", trigger.Name, (trigger.Position + 1).ToString())),
                              "trigger.runLater");
        later.IsEnabled = trigger.Position + 1 < count;
        var runOrderHelp = editor.EditorTerms.TryGetValue("run_order", out var term) ? term.Help : "";
        detail.Children.Add(Ui.Row(Ui.Text($"Run order: {trigger.Position + 1} of {count}").Id("trigger.runOrder"), earlier, later,
                                   Ui.HelpMark(runOrderHelp, "trigger.help.run_order")));
        detail.Children.Add(Ui.Row(enabled, initially, new Border { Width = 30 }, view));
        var comment = Ui.CommitField(trigger.Comment.Replace("\n", " / "), text =>
            editor.Send(CommandText.Of("triggers.comment", trigger.Name, text.Replace(" / ", "\n"))), "trigger.comment");
        detail.Children.Add(Ui.Field("Comment", comment, 80));
        if (showText) FillText(trigger);
        else FillLines(trigger);
    }

    private void FillLines(TriggerItem trigger)
    {
        foreach (var line in editor.MapTriggers.Lines.Where(l => l.TriggerId == trigger.Id))
        {
            var indent = new Thickness(line.Depth * 22 + (line.IsHeader ? 0 : 12), line.Kind == "section" ? 8 : 1, 0, 1);
            FrameworkElement row;
            if (line.IsHeader)
            {
                // A TextBlock is in the UI Automation tree (a panel is not): the header's id is on its title.
                var title = Ui.Text(line.Phrase, line.Kind == "section" ? 14 : 12, null, FontWeights.SemiBold)
                    .Id($"trigger.header.{line.Path}.{line.Kind}");
                var add = Ui.Button("+", () => new NewLineDialog(editor, owner, trigger.Name, line.Section, line.AddPath, null).Show(),
                                    "trigger.add." + line.AddPath);
                row = Ui.Row(title, add);
                if (line.Kind == "section")
                {
                    var icon = ColorEmoji.Of(TriggerSectionIcon.Of(line.Section), 16);
                    icon.Margin = new Thickness(0, 0, 6, 0);
                    ((StackPanel)row).Children.Insert(0, icon);
                }
            }
            else
            {
                var handle = new TextBlock { Text = "≡ ", FontSize = 14, Foreground = Ui.Secondary, Cursor = Cursors.SizeAll }
                    .Id("trigger.handle." + line.Path);
                handle.MouseLeftButtonDown += (_, e) =>
                {
                    dragging = line;
                    CaptureMouse();
                    e.Handled = true;
                };
                var phrase = new WrapPanel { VerticalAlignment = VerticalAlignment.Center };
                foreach (var part in line.Parts)
                {
                    // Red: the checker has an error on it, or the last test play failed there.
                    var color = line.Error.Length > 0 || line.RunError.Length > 0 ? Ui.ErrorBrush : (Brush?)null;
                    if (part.Path.Length == 0 || !line.Enabled)
                    {
                        phrase.Children.Add(new TextBlock { Text = part.Text, Foreground = color ?? SystemColors.ControlTextBrush, FontSize = 13 });
                        continue;
                    }
                    var link = new Button
                    {
                        Content = new TextBlock { Text = part.Text, TextDecorations = TextDecorations.Underline, FontSize = 13 },
                        Foreground = color ?? LinkBrush, Background = Brushes.Transparent, BorderThickness = new Thickness(0),
                        Padding = new Thickness(0), Cursor = Cursors.Hand, ToolTip = $"{part.ValueType}: {part.TextForm}",
                    }.Id("trigger.arg." + part.Path);
                    AutomationProperties.SetName(link, part.Text);
                    var chosen = part;
                    link.Click += (_, _) => new ArgumentDialog(editor, owner, trigger.Name, chosen).Show();
                    phrase.Children.Add(link);
                }
                var stack = new StackPanel();
                var top = Ui.Row(handle, phrase);
                if (line.Help.Length > 0) top.Children.Add(Ui.HelpMark(line.Help, "trigger.help." + line.Path));
                stack.Children.Add(top);
                if (line.Error.Length > 0) stack.Children.Add(Ui.Text("    " + line.Error, 11, Ui.ErrorBrush));
                if (line.RunError.Length > 0)
                    stack.Children.Add(Ui.Text("    ⚠ Test play: " + line.RunError, 11, Ui.ErrorBrush).Id("trigger.runError." + line.Path));
                stack.Opacity = line.Enabled ? 1 : 0.45;
                var path = line.Path;
                stack.MouseLeftButtonDown += (_, _) =>
                {
                    focusedLine = path;
                    MarkFocused();
                };
                var menu = new ContextMenu();
                AddMenu(menu, "Edit Line…", () => new NewLineDialog(editor, owner, trigger.Name, line.Section, line.Path, line).Show());
                if ((line.Kind != "if" && line.Kind != "comment") || !line.Enabled)
                    AddMenu(menu, line.Enabled ? "Turn Off" : "Turn On",
                            () => editor.Send(CommandText.Of("triggers.line.enable", trigger.Name, line.Path, line.Enabled ? "0" : "1")));
                AddMenu(menu, "Delete", () => editor.Send(CommandText.Of("triggers.line.delete", trigger.Name, line.Path)));
                stack.ContextMenu = menu;
                row = stack.Id("trigger.line." + line.Path);
                AutomationProperties.SetName(row, line.Phrase);
            }
            var frame = new Border { Child = row, Margin = indent, Background = Brushes.Transparent };
            rows.Add((frame, line));
            detail.Children.Add(frame);
        }
        MarkFocused();
        if (rows.FirstOrDefault(r => !r.Line.IsHeader && r.Line.Path == focusedLine).Row is { } focused)
            focused.Loaded += (_, _) => focused.BringIntoView();
    }

    /// The focused line's row has a light red background.
    private void MarkFocused()
    {
        foreach (var (row, line) in rows)
            if (row is Border border && row != dropRow)
                border.Background = !line.IsHeader && focusedLine.Length > 0 && line.Path == focusedLine ? FocusBrush : Brushes.Transparent;
    }

    private static void AddMenu(ContextMenu menu, string title, Action action)
    {
        var item = new MenuItem { Header = title };
        item.Click += (_, _) => action();
        menu.Items.Add(item);
    }

    private FrameworkElement? RowAt(MouseEventArgs e) =>
        rows.FirstOrDefault(r => r.Line.Id != dragging?.Id && r.Row.IsVisible && new Rect(r.Row.RenderSize)
                                     .Contains(e.GetPosition(r.Row))).Row;

    private void DragMove(MouseEventArgs e)
    {
        if (dragging == null) return;
        var row = RowAt(e);
        if (row == dropRow) return;
        dropRow = row;
        MarkFocused();
        if (dropRow is Border now) now.Background = DropBrush;
    }

    /// The line goes after the row it is dropped on (onto a header: to the start of its list).
    private void DragEnd(MouseButtonEventArgs e)
    {
        if (dragging is not { } line) return;
        var row = RowAt(e);
        dragging = null;
        dropRow = null;
        MarkFocused();
        ReleaseMouseCapture();
        var target = rows.FirstOrDefault(r => r.Row == row).Line;
        if (target != null && Selected is { } trigger)
            editor.Send(CommandText.Of("triggers.line.move", trigger.Name, line.Path, target.DropPath));
    }

    private void FillText(TriggerItem trigger)
    {
        // A map opened (again) starts from the trigger's text, without the last Apply's answer.
        if (draftMap != editor.MapScene.Key)
        {
            draftMap = editor.MapScene.Key;
            draftOf = "";
            appliedSerial = -1;
        }
        if (draftOf != trigger.Name + "\n" + trigger.Text)
        {
            draft = trigger.Text;
            draftOf = trigger.Name + "\n" + trigger.Text;
        }
        var box = new TriggerCodeEditor(draft) { MinHeight = 260, MaxHeight = 640 }.Id("trigger.text");
        box.TextChanged += (_, _) => draft = box.Text;
        detail.Children.Add(box);
        var errors = new List<(int Line, int Column, string Message)>();
        var apply = editor.MapTriggers.Apply;
        if (apply.Serial == appliedSerial && !apply.Ok && apply.TriggerName == trigger.Name)
            errors.Add((apply.Line, apply.Column, apply.Message));
        if (draft == trigger.Text)
        {
            errors.AddRange(editor.MapTriggers.Errors.Where(error => error.TriggerId == trigger.Id).Select(error => (error.Line, error.Column, error.Message)));
            errors.AddRange(editor.MapTriggers.RunErrors.Where(error => error.TriggerId == trigger.Id)
                                .Select(error => (error.Line, error.Column, "test play: " + error.Message)));
        }
        detail.Children.Add(Ui.Row(Ui.Button("Apply", () =>
        {
            appliedSerial = editor.MapTriggers.Apply.Serial + 1;
            editor.Send(CommandText.Of("triggers.set_text", trigger.Name, box.Text));
        }, "trigger.apply"), Ui.Button("Revert", () =>
        {
            draft = trigger.Text;
            FillDetail();
        }), Ui.Text($"   errors: {errors.Count}", 12, errors.Count > 0 ? Ui.ErrorBrush : Ui.Secondary).Id("trigger.textErrors")));
        var lines = draft.Split('\n');
        foreach (var (line, column, message) in errors)
        {
            var shown = line >= 1 && line <= lines.Length ? lines[line - 1].TrimEnd('\r') : "";
            var block = new StackPanel();
            block.Children.Add(Ui.Text($"line {line}, column {column}: {message}", 12, Ui.ErrorBrush).Id("trigger.textError"));
            block.Children.Add(new TextBlock { Text = shown, FontFamily = new FontFamily("Consolas"), FontSize = 12 });
            block.Children.Add(new TextBlock { Text = new string(' ', Math.Max(0, column - 1)) + "^", FontFamily = new FontFamily("Consolas"),
                                               FontSize = 12, Foreground = Ui.ErrorBrush });
            AutomationProperties.SetName(block, $"line {line}, column {column}: {message}");
            detail.Children.Add(block);
        }
    }

    /// A name (and a category for a trigger).
    private void NameDialog(string title, string id, List<string>? categories, Action<string, string> done)
    {
        nameWindow?.Close();
        var window = new Window
        {
            Title = title, Owner = owner, SizeToContent = SizeToContent.WidthAndHeight, ResizeMode = ResizeMode.NoResize,
            WindowStartupLocation = WindowStartupLocation.CenterOwner,
        };
        var panel = new StackPanel { Margin = new Thickness(14), Width = 340 };
        var box = new TextBox { Margin = new Thickness(0, 4, 0, 8) }.Id(id);
        AutomationProperties.SetName(box, id);
        panel.Children.Add(Ui.Text(title, 13, null, FontWeights.SemiBold));
        panel.Children.Add(box);
        var category = categories?.FirstOrDefault() ?? "";
        if (categories != null)
        {
            var choices = new List<(string, string)> { ("(none)", "") };
            choices.AddRange(categories.Select(c => (c, c)));
            panel.Children.Add(Ui.Field("Category", Ui.Choice(choices, category, c => category = c, "triggers.newTriggerCategory"), 80));
        }
        void Finish()
        {
            if (box.Text.Length == 0) return;
            done(box.Text, category);
            window.Close();
        }
        // A dialog's own buttons: Enter is Add, Esc is Cancel, wherever the focus is in it.
        var add = Ui.Button("Add", Finish, "triggers.nameAdd");
        add.IsDefault = true;
        var cancel = Ui.Button("Cancel", window.Close);
        cancel.IsCancel = true;
        var row = Ui.Row(cancel, add);
        row.HorizontalAlignment = HorizontalAlignment.Right;
        panel.Children.Add(row);
        window.Content = panel;
        window.Closed += (_, _) =>
        {
            if (nameWindow == window) nameWindow = null;
        };
        nameWindow = window;
        window.Show();
        box.Focus();
    }
}

/// A new line (or a line written again): a function of the table with its default arguments, a set
/// or an if, or the line typed as text.
public sealed class NewLineDialog : Window
{
    public NewLineDialog(EditorModel editor, Window owner, string triggerName, string section, string path, TriggerLineItem? line)
    {
        Title = line == null ? $"New line in {section}" : $"Line {path}";
        Owner = owner;
        SizeToContent = SizeToContent.Height;
        Width = 540;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        var panel = new StackPanel { Margin = new Thickness(14) };
        var text = new TextBox { Text = line?.Text ?? "", FontFamily = new FontFamily("Consolas"), Margin = new Thickness(0, 6, 0, 6) }
            .Id("newLine.text");
        AutomationProperties.SetName(text, "The line as text");
        var functions = editor.MapTriggers.Functions.Where(function => section switch
        {
            "events" => function.Kind == "event",
            "conditions" => function.Kind == "call" && function.ReturnType == "boolean",
            _ => function.Kind == "action",
        });
        var list = new StackPanel();
        foreach (var function in functions)
        {
            var button = new Button
            {
                Content = $"{function.Category}: {function.Name}", HorizontalContentAlignment = HorizontalAlignment.Left,
                Background = Brushes.Transparent, BorderThickness = new Thickness(0), ToolTip = function.Hint,
            }.Id("newLine.function." + function.FunctionId);
            var chosen = function;
            button.Click += (_, _) => text.Text = chosen.DefaultText;
            if (function.Help.Length > 0)
                list.Children.Add(Ui.Row(button, Ui.HelpMark(function.Help, "newLine.help." + function.FunctionId)));
            else
                list.Children.Add(button);
        }
        panel.Children.Add(Ui.Text(Title, 13, null, FontWeights.SemiBold));
        panel.Children.Add(new ScrollViewer { Content = list, Height = 200, VerticalScrollBarVisibility = ScrollBarVisibility.Auto });
        if (section == "actions")
        {
            var variable = editor.MapTriggers.Variables.FirstOrDefault()?.Name ?? "Variable";
            panel.Children.Add(Ui.Row(Ui.Button("Set Variable", () => text.Text = $"set {variable} = 0", "newLine.set"),
                                      Ui.Button("If / Then / Else", () => text.Text = "if true", "newLine.if"),
                                      Ui.Button("Comment", () => text.Text = "// ")));
        }
        if (section == "conditions") panel.Children.Add(Ui.Button("Comparison", () => text.Text = "0 == 0", "newLine.comparison"));
        panel.Children.Add(text);
        var row = Ui.Row(Ui.Button("Cancel", Close, "newLine.cancel"), Ui.Button(line == null ? "Add" : "Change", () =>
        {
            if (text.Text.Length == 0) return;
            editor.Send(CommandText.Of(line == null ? "triggers.line.add" : "triggers.line.set", triggerName, path, text.Text));
            Close();
        }, "newLine.add"));
        row.HorizontalAlignment = HorizontalAlignment.Right;
        panel.Children.Add(row);
        Content = panel;
    }
}

/// An argument (WC3's parameter window): a preset of its type, a variable, a function returning the
/// type, a value, for integers arithmetic, or the expression as text.
public sealed class ArgumentDialog : Window
{
    private readonly TextBox text;

    public ArgumentDialog(EditorModel editor, Window owner, string triggerName, TriggerPartItem part)
    {
        Title = "Argument: " + (part.ValueType.Length == 0 ? "any type" : part.ValueType);
        Owner = owner;
        SizeToContent = SizeToContent.Height;
        Width = 500;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        var type = part.ValueType;
        var panel = new StackPanel { Margin = new Thickness(14) };
        var heading = Ui.Row(Ui.Text(Title, 13, null, FontWeights.SemiBold));
        if (part.Help.Length > 0) heading.Children.Add(Ui.HelpMark(part.Help, "argument.help"));
        panel.Children.Add(heading);
        panel.Children.Add(Ui.Text(part.TextForm, 12, Ui.Secondary));
        text = new TextBox { Text = part.TextForm, FontFamily = new FontFamily("Consolas"), Margin = new Thickness(0, 6, 0, 6) }.Id("argument.text");
        AutomationProperties.SetName(text, "The argument as text");
        var body = new StackPanel();
        var kinds = part.Slot == "variable"
            ? new List<(string, string)> { ("Variable", "Variable"), ("Text", "Text") }
            : new List<(string, string)> { ("Preset", "Preset"), ("Variable", "Variable"), ("Function", "Function"), ("Value", "Value") };
        if (part.Slot != "variable" && type == "integer") kinds.Add(("Arithmetic", "Arithmetic"));
        if (part.Slot != "variable") kinds.Add(("Text", "Text"));
        StackPanel? segments = null;
        void ShowKind(string kind)
        {
            if (segments != null) Ui.Select(segments, kind);
            body.Children.Clear();
            Button Choice(string label, string value, string id)
            {
                var button = new Button { Content = label, HorizontalContentAlignment = HorizontalAlignment.Left, Background = Brushes.Transparent,
                                          BorderThickness = new Thickness(0) }.Id(id);
                button.Click += (_, _) => text.Text = value;
                return button;
            }
            switch (kind)
            {
                case "Preset":
                    foreach (var preset in editor.MapTriggers.Presets.Where(p => p.ValueType == type))
                        body.Children.Add(Choice(preset.Label, preset.TextForm, "argument.preset." + preset.Label));
                    break;
                case "Variable":
                    foreach (var variable in editor.MapTriggers.Variables.Where(v => type.Length == 0 || v.Type == type))
                        body.Children.Add(Choice(variable.Name, variable.Name, "argument.variable." + variable.Name));
                    foreach (var predefined in editor.MapTriggers.Predefined.Where(v => type.Length == 0 || v.ValueType == type))
                        body.Children.Add(Choice($"{predefined.DisplayName} of {predefined.Label}", predefined.Reference,
                                                 "argument.variable." + predefined.Reference));
                    break;
                case "Function":
                    foreach (var function in editor.MapTriggers.Functions.Where(f => f.Kind == "call" && (type.Length == 0 || f.ReturnType == type)))
                    {
                        var choice = Choice($"{function.Category}: {function.Name}", function.DefaultText, "argument.function." + function.FunctionId);
                        body.Children.Add(function.Help.Length == 0
                                              ? choice
                                              : Ui.Row(choice, Ui.HelpMark(function.Help, "argument.functionHelp." + function.FunctionId)));
                    }
                    break;
                case "Value":
                    var value = new TextBox { Margin = new Thickness(0, 4, 0, 4) }.Id("argument.value");
                    AutomationProperties.SetName(value, "Value");
                    value.TextChanged += (_, _) => text.Text = type == "text" ? TriggersPanel.Quoted(value.Text) : value.Text;
                    body.Children.Add(value);
                    break;
                case "Arithmetic":
                    var left = new TextBox { Text = "0", Width = 150 }.Id("argument.left");
                    var right = new TextBox { Text = "0", Width = 150 }.Id("argument.right");
                    var operation = "+";
                    void Compose() => text.Text = $"({left.Text}) {operation} ({right.Text})";
                    left.TextChanged += (_, _) => Compose();
                    right.TextChanged += (_, _) => Compose();
                    body.Children.Add(Ui.Row(left, Ui.Choice(new[] { "+", "-", "*", "/", "%", "&+", "&-", "&*" }.Select(o => (o, o)), "+", o =>
                    {
                        operation = o;
                        Compose();
                    }, "argument.operator", 70), right));
                    break;
            }
        }
        segments = Ui.Segments(kinds, part.Slot == "variable" ? "Variable" : "Text", ShowKind, "argument.kind");
        panel.Children.Add(segments);
        panel.Children.Add(new ScrollViewer { Content = body, MaxHeight = 220, VerticalScrollBarVisibility = ScrollBarVisibility.Auto });
        panel.Children.Add(text);
        var row = Ui.Row(Ui.Button("Cancel", Close), Ui.Button("OK", () =>
        {
            if (text.Text.Length == 0) return;
            editor.Send(CommandText.Of("triggers.arg.set", triggerName, part.Path, text.Text));
            Close();
        }, "argument.ok"));
        row.HorizontalAlignment = HorizontalAlignment.Right;
        panel.Children.Add(row);
        Content = panel;
        ShowKind(part.Slot == "variable" ? "Variable" : "Text");
    }
}

/// The map's variables and the predefined variables with their keys, the game's value and this map's
/// start value; purple where it differs from its default. Refreshed while it is open.
public sealed class VariablesDialog : Window
{
    private readonly EditorModel editor;
    private readonly StackPanel panel = new() { Margin = new Thickness(14) };
    private string name = "", type = "integer", initial = "0";

    public VariablesDialog(EditorModel editor, Window owner)
    {
        this.editor = editor;
        Title = "Variables";
        Owner = owner;
        Width = 680;
        Height = 620;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        Content = new ScrollViewer { Content = panel, VerticalScrollBarVisibility = ScrollBarVisibility.Auto };
        editor.Changed += OnChanged;
        Closed += (_, _) => editor.Changed -= OnChanged;
        Fill();
    }

    private void OnChanged(Changes changes)
    {
        if (changes.HasFlag(Changes.Triggers)) Fill();
    }

    private void Fill()
    {
        panel.Children.Clear();
        var triggers = editor.MapTriggers;
        panel.Children.Add(Ui.Header("Variables"));
        panel.Children.Add(Ui.Text($"variables: {triggers.Variables.Count}", 11, Ui.Secondary).Id("variables.count"));
        foreach (var variable in triggers.Variables)
        {
            panel.Children.Add(Ui.Row(Ui.Text(variable.Name, 12, variable.Purple ? TriggersPanel.Purple : null).Id("variables.row." + variable.Name),
                                      Ui.Text("  " + variable.Type + "  = " + variable.InitialValue + "  ", 12, Ui.Secondary),
                                      Ui.Button("Delete", () => editor.Send(CommandText.Of("triggers.variable.delete", variable.Name)),
                                                "variables.delete." + variable.Name)));
            if (variable.Error.Length > 0) panel.Children.Add(Ui.Text(variable.Error, 11, Ui.ErrorBrush));
        }
        var nameBox = new TextBox { Text = name, Width = 160 }.Id("variables.name");
        AutomationProperties.SetName(nameBox, "New variable");
        nameBox.TextChanged += (_, _) => name = nameBox.Text;
        var initialBox = new TextBox { Text = initial, Width = 110 }.Id("variables.initial");
        initialBox.TextChanged += (_, _) => initial = initialBox.Text;
        var types = new[] { "integer", "boolean", "player", "object", "object_type", "area", "text", "trigger" }.Select(t => (t, t));
        panel.Children.Add(Ui.Row(nameBox, Ui.Choice(types, type, t => type = t, "variables.type", 110), initialBox,
                                  Ui.Button("Add", () =>
                                  {
                                      if (name.Length == 0) return;
                                      editor.Send(CommandText.Of("triggers.variable.add", name, type, initial));
                                      name = "";
                                  }, "variables.add")));
        panel.Children.Add(Ui.Header("Predefined variables"));
        panel.Children.Add(Ui.Text("A start value other than the game's is purple; the game's value stores nothing.", 11, Ui.Secondary));
        foreach (var item in triggers.Predefined)
        {
            var label = Ui.Text($"{item.DisplayName} of {item.Label}", 12, item.Purple ? TriggersPanel.Purple : null).Id("predefined." + item.Label);
            label.Width = 300;
            label.ToolTip = item.Reference;
            AutomationProperties.SetItemStatus(label, item.Purple ? "purple" : "plain");
            var value = Ui.CommitField(item.InitialValue, fresh => editor.Send(fresh.Length == 0
                                                                                  ? CommandText.Of("triggers.initial.clear", item.Reference)
                                                                                  : CommandText.Of("triggers.initial.set", item.Reference, fresh)),
                                       "predefined.value." + item.Label, 100);
            value.Foreground = item.Purple ? TriggersPanel.Purple : SystemColors.ControlTextBrush;
            panel.Children.Add(Ui.Row(label, Ui.Text($"game: {(item.DefaultValue.Length == 0 ? "?" : item.DefaultValue)}  ", 12, Ui.Secondary), value,
                                      Ui.Text("  " + item.Error, 11, Ui.ErrorBrush)));
        }
        var done = Ui.Button("Done", Close, "variables.done");
        done.HorizontalAlignment = HorizontalAlignment.Right;
        panel.Children.Add(done);
    }
}
