using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Documents;
using System.Windows.Media;
using EndEditor.Core;

namespace EndEditor.Views;

/// What the scripts tree has selected: a player, or a group or script (map_scripts id).
public sealed record ScriptSelection(bool Player, long Id);

/// The open map's scripts, read-only, as WorldBuilder's script dialog shows them: the SidesList's
/// players, their script groups and scripts on the left; the selection's details on the right, a
/// script's conditions ("If": OR blocks of AND-ed conditions), actions ("Then") and false actions
/// ("Else") as the sentences of their templates with the parameters' values highlighted. The core
/// wrote all of it into the store; this panel only shows it (the same as macos/Scripts.swift).
public sealed class ScriptsPanel : Grid
{
    private readonly EditorModel editor;
    public readonly TextBox Search;
    public readonly TreeView Tree;
    private readonly TextBlock found;
    private readonly StackPanel detail;
    private readonly StackPanel emptyText;
    private readonly Border empty;
    private MapScripts shownScripts = new();
    private static readonly Brush ValueBrush = new SolidColorBrush(Color.FromRgb(0x0A, 0x5F, 0xC8));
    private static readonly Brush ValueBack = new SolidColorBrush(Color.FromArgb(0x18, 0x0A, 0x5F, 0xC8));
    private static readonly Brush HintBack = new SolidColorBrush(Color.FromArgb(0x14, 0x0A, 0x5F, 0xC8));
    private static readonly Brush OrBrush = new SolidColorBrush(Color.FromRgb(0x8E, 0x44, 0xAD));
    private static readonly Brush SearchBack = new SolidColorBrush(Color.FromArgb(0x60, 0xFF, 0xE0, 0x00));

    public ScriptsPanel(EditorModel editor)
    {
        this.editor = editor;
        ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(380), MinWidth = 240 });
        ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
        ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star), MinWidth = 360 });
        Background = SystemColors.WindowBrush;

        var left = new DockPanel { Margin = new Thickness(6) };
        // A map without scripts: "This map has no scripts." and what that means in play, where the
        // search field would be (nothing to search).
        emptyText = new StackPanel();
        empty = new Border { Child = emptyText, Background = HintBack, Padding = new Thickness(10, 8, 10, 8),
                             Margin = new Thickness(0, 0, 0, 4), CornerRadius = new CornerRadius(6),
                             Visibility = Visibility.Collapsed };
        DockPanel.SetDock(empty, Dock.Top);
        left.Children.Add(empty);
        Search = new TextBox { Margin = new Thickness(0, 0, 0, 4) }.Id("scripts.search");
        AutomationProperties.SetName(Search, "Search scripts: names, comments, conditions, actions");
        Search.ToolTip = "Search scripts: names, comments, conditions, actions";
        Search.TextChanged += (_, _) => FillTree();
        DockPanel.SetDock(Search, Dock.Top);
        left.Children.Add(Search);
        found = Ui.Text("", 11, Ui.Secondary).Id("scripts.found");
        found.Margin = new Thickness(2, 0, 0, 4);
        DockPanel.SetDock(found, Dock.Top);
        left.Children.Add(found);
        Tree = new TreeView().Id("scripts.tree");
        Tree.SelectedItemChanged += (_, _) => ShowSelection();
        left.Children.Add(Tree);
        Children.Add(left);
        var splitter = new GridSplitter { Width = 4, HorizontalAlignment = HorizontalAlignment.Stretch, Background = Brushes.Transparent };
        SetColumn(splitter, 1);
        Children.Add(splitter);
        detail = new StackPanel { Margin = new Thickness(16) };
        var scroll = new ScrollViewer { Content = detail, VerticalScrollBarVisibility = ScrollBarVisibility.Auto }.Id("scripts.detail");
        SetColumn(scroll, 2);
        Children.Add(scroll);
    }

    private string Needle => Search.Text.Trim().ToLowerInvariant();

    /// After a read: a new map's scripts rebuild the tree.
    public void Refresh(Changes changes)
    {
        if (!changes.HasFlag(Changes.Map) || ReferenceEquals(shownScripts, editor.MapScripts)) return;
        shownScripts = editor.MapScripts;
        emptyText.Children.Clear();
        foreach (var hint in shownScripts.Hints.Where(h => h.IsEmptyMap))
        {
            var headline = hint.Topic == "empty";
            var text = new TextBlock { Text = hint.Text, TextWrapping = TextWrapping.Wrap, FontSize = headline ? 16 : 12,
                                       FontWeight = headline ? FontWeights.SemiBold : FontWeights.Normal,
                                       Foreground = headline ? SystemColors.ControlTextBrush : Ui.Secondary,
                                       ToolTip = hint.Source.Length > 0 ? "In the game's code: " + hint.Source : null };
            AutomationProperties.SetName(text, hint.Text);
            // A Border is not in the UI Automation tree: the texts carry the ids.
            emptyText.Children.Add(text.Id(headline ? "scripts.empty" : "scripts.empty.meaning"));
        }
        empty.Visibility = shownScripts.IsEmpty ? Visibility.Visible : Visibility.Collapsed;
        // Without scripts there is nothing to search.
        if (shownScripts.IsEmpty) Search.Text = "";
        Search.Visibility = shownScripts.IsEmpty ? Visibility.Collapsed : Visibility.Visible;
        FillTree();
    }

    private void FillTree()
    {
        var scripts = shownScripts;
        var needle = Needle;
        var hits = needle.Length == 0 ? null : scripts.Nodes.Where(n => !n.IsGroup && n.SearchText.Contains(needle, StringComparison.Ordinal)).ToList();
        var shown = hits == null ? scripts.Nodes
            : scripts.Nodes.Where(n => hits.Contains(n) || (n.IsGroup && hits.Any(h => h.GroupId == n.Id))).ToList();
        found.Text = hits == null ? "" : $"{hits.Count} scripts found";
        found.Visibility = hits == null ? Visibility.Collapsed : Visibility.Visible;
        Tree.Items.Clear();
        foreach (var player in scripts.Players)
        {
            var mine = shown.Where(n => n.PlayerId == player.Id).ToList();
            if (hits != null && mine.Count == 0) continue;
            var item = Item(PlayerHeader(player), player.Label, new ScriptSelection(true, player.Id), player.Hint);
            item.IsExpanded = hits != null;
            foreach (var node in mine.Where(n => n.GroupId == 0))
            {
                var child = Item(NodeHeader(node), node.Name, new ScriptSelection(false, node.Id), node.Label);
                if (node.IsGroup)
                {
                    child.IsExpanded = hits != null;
                    foreach (var script in mine.Where(n => n.GroupId == node.Id))
                        child.Items.Add(Item(NodeHeader(script), script.Name, new ScriptSelection(false, script.Id), script.Label));
                }
                item.Items.Add(child);
            }
            Tree.Items.Add(item);
        }
        ShowSelection();
    }

    private static TreeViewItem Item(UIElement header, string name, ScriptSelection tag, string tip)
    {
        var item = new TreeViewItem { Header = header, Tag = tag, ToolTip = tip.Length > 0 ? tip : null };
        AutomationProperties.SetName(item, name.Length == 0 ? "(no name)" : name);
        return item;
    }

    private static UIElement PlayerHeader(ScriptPlayer player)
    {
        var parts = new List<string>();
        if (player.Faction.Length > 0) parts.Add(player.Faction);
        parts.Add(player.ScriptCount == 0 ? "no scripts" : $"{player.ScriptCount} scripts");
        if (player.GroupCount > 0) parts.Add($"{player.GroupCount} groups");
        var text = new StackPanel();
        text.Children.Add(Ui.Text(player.Label, 12, null, FontWeights.SemiBold));
        text.Children.Add(Ui.Text(string.Join(" · ", parts), 10, player.HasNothing ? Ui.Tertiary : Ui.Secondary));
        var row = Ui.Row(text);
        var role = RoleTitle(player.Role);
        if (role.Length > 0) row.Children.Add(Badge(role, Ui.Secondary));
        if (player.ProblemCount > 0) row.Children.Add(Badge($"⚠ {player.ProblemCount}", Ui.Warning));
        return row;
    }

    public static string RoleTitle(string role) => role switch
    {
        "neutral" => "neutral",
        "civilian" => "map rules",
        "skirmish" => "AI template",
        "unused" => "not used in MP",
        _ => "",
    };

    private static Border Badge(string text, Brush brush) => new()
    {
        Child = Ui.Text(text, 10, brush), Margin = new Thickness(6, 0, 0, 0), Padding = new Thickness(5, 0, 5, 0),
        CornerRadius = new CornerRadius(6), Background = new SolidColorBrush(Color.FromArgb(0x22, 0x80, 0x80, 0x80)),
        VerticalAlignment = VerticalAlignment.Center,
    };

    private static UIElement NodeHeader(ScriptNode node)
    {
        var name = Ui.Text((node.IsGroup ? "📁 " : "") + (node.Name.Length == 0 ? "(no name)" : node.Name), 12,
                           node.Active ? null : Ui.Tertiary);
        if (!node.Active) name.TextDecorations = TextDecorations.Strikethrough;
        var row = Ui.Row(name);
        if (node.Subroutine) row.Children.Add(Badge("S", Ui.Secondary).Tip("Subroutine: runs only when called"));
        if (node.IsGroup)
        {
            row.Children.Add(Badge($"{node.ScriptCount}", Ui.Secondary));
        }
        else
        {
            if (node.OneShot) row.Children.Add(Badge("D", Ui.Secondary).Tip("Deactivate upon success"));
            if (!(node.Easy && node.Normal && node.Hard))
                row.Children.Add(Badge((node.Easy ? "E" : "") + (node.Normal ? "N" : "") + (node.Hard ? "H" : ""), Ui.Secondary)
                                     .Tip("Runs only at these difficulties"));
            if (node.DelaySeconds > 0) row.Children.Add(Badge($"{node.DelaySeconds}s", Ui.Secondary).Tip($"Evaluated every {node.DelaySeconds} seconds"));
        }
        if (node.ProblemCount > 0) row.Children.Add(Badge($"⚠ {node.ProblemCount}", Ui.Warning));
        return row;
    }

    private void ShowSelection()
    {
        detail.Children.Clear();
        var scripts = shownScripts;
        switch ((Tree.SelectedItem as TreeViewItem)?.Tag)
        {
            case ScriptSelection { Player: true } p when scripts.Players.FirstOrDefault(x => x.Id == p.Id) is { } player:
                ShowPlayer(player);
                break;
            case ScriptSelection { Player: false } n when scripts.Nodes.FirstOrDefault(x => x.Id == n.Id) is { } node:
                var lines = editor.ScriptDetail(node.Id);
                if (node.IsGroup) ShowGroup(node, scripts.Nodes.Where(x => x.GroupId == node.Id).ToList(), lines.Hints);
                else ShowScript(node, lines);
                break;
            default:
                var count = scripts.Nodes.Count(n => !n.IsGroup);
                Add(Title("Scripts"));
                Add(Wrapped(scripts.IsEmpty ? "Select a player to see what the game does with it."
                            : $"{count} scripts in {scripts.Nodes.Count(n => n.IsGroup)} groups of " +
                              $"{scripts.Players.Count(p => p.ScriptCount > 0)} of {scripts.Players.Count} players. " +
                              "Select a player, a group or a script.", Ui.Secondary));
                AddHints(scripts.Hints);
                break;
        }
    }

    private void Add(UIElement element) => detail.Children.Add(element);

    private static TextBlock Title(string text) =>
        new TextBlock { Text = text, FontSize = 18, FontWeight = FontWeights.SemiBold, Margin = new Thickness(0, 0, 0, 4), TextWrapping = TextWrapping.Wrap }
            .Id("scripts.detail.name");

    private static TextBlock Wrapped(string text, Brush? brush = null, double size = 12)
    {
        var block = new TextBlock { Text = text, TextWrapping = TextWrapping.Wrap, FontSize = size, Margin = new Thickness(0, 2, 0, 2) };
        if (brush != null) block.Foreground = brush;
        return block;
    }

    private void AddHints(IEnumerable<ScriptHint> hints)
    {
        var list = hints.Where(h => h.Text.Length > 0 && !h.IsEmptyMap).ToList();
        if (list.Count == 0) return;
        var panel = new StackPanel();
        foreach (var hint in list)
        {
            var text = Wrapped((hint.Topic == "problem" ? "⚠ " : "ⓘ ") + hint.Text);
            AutomationProperties.SetName(text, hint.Text);
            if (hint.Source.Length > 0) text.ToolTip = "In the game's code: " + hint.Source;
            panel.Children.Add(text);
        }
        Add(new Border { Child = panel, Background = HintBack, CornerRadius = new CornerRadius(6), Padding = new Thickness(10),
                         Margin = new Thickness(0, 6, 0, 6) }.Id("scripts.hints"));
    }

    private static Border Chip(string text) => new()
    {
        Child = Ui.Text(text, 11), Margin = new Thickness(0, 0, 6, 0), Padding = new Thickness(6, 1, 6, 1),
        CornerRadius = new CornerRadius(4), Background = new SolidColorBrush(Color.FromArgb(0x22, 0x80, 0x80, 0x80)),
    };

    /// "No scripts", "3 scripts", "12 scripts, 2 groups" (the same as macOS's scriptCountText).
    public static string CountText(int scripts, int groups)
    {
        if (scripts == 0 && groups == 0) return "No scripts";
        var count = scripts == 1 ? "1 script" : $"{scripts} scripts";
        return groups == 0 ? count : count + ", " + (groups == 1 ? "1 group" : $"{groups} groups");
    }

    private void ShowPlayer(ScriptPlayer player)
    {
        Add(Title(player.Label));
        Add(Ui.Field("Name in the file", Ui.Text(player.Name.Length == 0 ? "\"\"" : player.Name)));
        Add(Ui.Field("Display name", Ui.Text(player.DisplayName)));
        Add(Ui.Field("Faction", Ui.Text(player.Faction.Length == 0 ? "—"
                                        : player.Faction + (player.FactionSide.Length == 0 ? "" : $" (side {player.FactionSide})"))));
        Add(Ui.Field("Human", Ui.Text(player.Human ? "yes" : "no")));
        Add(Ui.Field("Scripts", Ui.Text(CountText(player.ScriptCount, player.GroupCount)).Id("scripts.detail.count")));
        AddHints([new ScriptHint(player.Role, player.Hint, player.HintSource)]);
    }

    private void ShowGroup(ScriptNode group, List<ScriptNode> scripts, List<ScriptHint> hints)
    {
        Add(Title(group.Name));
        Add(Wrapped("WorldBuilder: " + group.Label, Ui.Secondary, 11));
        var flags = new WrapPanel();
        flags.Children.Add(Chip(group.Active ? "Active" : "Inactive"));
        if (group.Subroutine) flags.Children.Add(Chip("Subroutine"));
        flags.Children.Add(Ui.Text($"{scripts.Count} scripts", 12, Ui.Secondary));
        Add(flags);
        if (group.Problem.Length > 0) Add(Wrapped(group.Problem, Ui.Warning));
        AddHints(hints);
        foreach (var script in scripts) Add(NodeHeader(script));
    }

    private void ShowScript(ScriptNode script, ScriptDetail lines)
    {
        Add(Title(script.Name.Length == 0 ? "(no name)" : script.Name));
        var label = Wrapped("WorldBuilder: " + script.Label, Ui.Secondary, 11);
        AutomationProperties.SetName(label, "WorldBuilder: " + script.Label);
        Add(label);
        if (script.Comment.Length > 0) Add(Wrapped(script.Comment).Id("scripts.detail.comment"));
        var flags = new WrapPanel { Margin = new Thickness(0, 4, 0, 4) }.Id("scripts.detail.flags");
        flags.Children.Add(Chip(script.Active ? "Active" : "Inactive"));
        if (script.Subroutine) flags.Children.Add(Chip("Subroutine"));
        if (script.OneShot) flags.Children.Add(Chip("Deactivate upon success"));
        flags.Children.Add(Chip($"Easy {(script.Easy ? "✓" : "–")}  Normal {(script.Normal ? "✓" : "–")}  Hard {(script.Hard ? "✓" : "–")}"));
        flags.Children.Add(Chip(script.DelaySeconds > 0 ? $"Evaluate every {script.DelaySeconds} s" : "Evaluate every frame"));
        Add(flags);
        if (script.Problem.Length > 0) Add(Wrapped("⚠ " + script.Problem, Ui.Warning));
        AddHints(lines.Hints);

        Section("If", script.ConditionComment, "if");
        var conditions = lines.Lines.Where(l => l.Section == "if").ToList();
        if (conditions.Count == 0) Add(Indented(Wrapped("No conditions", Ui.Secondary)));
        var blocks = conditions.Select(l => l.Clause).Distinct().OrderBy(c => c).ToList();
        for (var i = 0; i < blocks.Count; ++i)
        {
            if (i > 0) Add(Indented(new TextBlock { Text = "OR", FontWeight = FontWeights.Bold, FontSize = 11, Foreground = OrBrush }));
            var block = new StackPanel();
            var first = true;
            foreach (var line in conditions.Where(l => l.Clause == blocks[i]))
            {
                block.Children.Add(Line(line, first ? null : "AND"));
                first = false;
            }
            Add(new Border { Child = block, BorderBrush = OrBrush, BorderThickness = new Thickness(1), CornerRadius = new CornerRadius(6),
                             Padding = new Thickness(8), Margin = new Thickness(16, 2, 0, 2) }.Id($"scripts.or.{i}"));
        }
        Section("Then", script.ActionComment, "then");
        var actions = lines.Lines.Where(l => l.Section == "then").ToList();
        if (actions.Count == 0) Add(Indented(Wrapped("No actions", Ui.Secondary)));
        foreach (var line in actions) Add(Indented(Line(line, null)));
        var falseActions = lines.Lines.Where(l => l.Section == "else").ToList();
        if (falseActions.Count > 0)
        {
            Section("Else", "", "else");
            foreach (var line in falseActions) Add(Indented(Line(line, null)));
        }
    }

    private static FrameworkElement Indented(FrameworkElement element)
    {
        element.Margin = new Thickness(16, element.Margin.Top, element.Margin.Right, element.Margin.Bottom);
        return element;
    }

    private void Section(string title, string comment, string id)
    {
        Add(new TextBlock { Text = title, FontWeight = FontWeights.SemiBold, FontSize = 14, Margin = new Thickness(0, 10, 0, 2) }
                .Id("scripts.section." + id));
        if (comment.Length > 0) Add(Wrapped(comment, Ui.Secondary));
    }

    /// A condition or an action: its sentence with the values highlighted, its template, a note
    /// when the game reads it otherwise than it looks.
    private FrameworkElement Line(ScriptLine line, string? joiner)
    {
        var needle = Needle;
        var sentence = new TextBlock { TextWrapping = TextWrapping.Wrap, FontSize = 13 }.Id($"scripts.line.{line.Id}");
        foreach (var part in line.Parts)
        {
            var run = new Run(part.Text);
            if (part.Value)
            {
                run.Foreground = ValueBrush;
                run.FontWeight = FontWeights.SemiBold;
                run.Background = ValueBack;
            }
            if (needle.Length > 0 && part.Text.Contains(needle, StringComparison.OrdinalIgnoreCase)) run.Background = SearchBack;
            sentence.Inlines.Add(run);
        }
        AutomationProperties.SetName(sentence, line.Text);
        var text = new StackPanel();
        text.Children.Add(sentence);
        text.Children.Add(Ui.Text(line.TemplateName.Length == 0 ? line.InternalName : line.TemplateName + "  ·  " + line.InternalName,
                                  10, Ui.Tertiary));
        if (line.Note.Length > 0)
        {
            var fine = line.Status is "known" or "matched_by_name";
            text.Children.Add(Wrapped((fine ? "ⓘ " : "⚠ ") + line.Note, fine ? Ui.Secondary : Ui.Warning, 11));
        }
        var row = new DockPanel { Margin = new Thickness(0, 2, 0, 4) };
        if (joiner != null)
        {
            var and = new TextBlock { Text = joiner, FontWeight = FontWeights.Bold, FontSize = 11, Foreground = OrBrush, Width = 34,
                                      Margin = new Thickness(0, 2, 4, 0) };
            DockPanel.SetDock(and, Dock.Left);
            row.Children.Add(and);
        }
        row.Children.Add(text);
        return row;
    }
}
