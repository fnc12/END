using System.Globalization;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Media;
using EndEditor.Core;
using EndEditor.Themes;

namespace EndEditor.Views;

/// The Objects mode's "This map" section for the selected object: what the open map makes of it
/// (its map.ini, README "Map objects"). Every change is a mapobj.* command; the store's objects row,
/// command_sets, layer_weapons and layer_notes say what it is now. The client decides nothing.
public static class MapObjectPanel
{
    /// What this map changes (Warcraft III's object editor shows a changed value in purple): the map's
    /// objects in the table, changed fields' labels and values, the slots it fills.
    public static readonly Brush Purple = Theme.Brush(Palette.MapPurple);
    /// The layer badge's background, under white text in both themes.
    private static readonly Brush BadgeBack = Frozen(new SolidColorBrush(Color.FromRgb(0x9E, 0x52, 0xF2)));
    private static readonly Brush SlotBrush = new SolidColorBrush(Color.FromRgb(0x2B, 0x2F, 0x36));

    public static Brush BadgeBrush(string layer) => BadgeBack;

    private static Brush Frozen(Brush brush)
    {
        brush.Freeze();
        return brush;
    }

    /// A field of the details; its label and value purple when this map changes it.
    private static Grid Changed(string label, UIElement content, bool changed)
    {
        var field = Ui.Field(label, content);
        if (!changed) return field;
        if (field.Children[0] is TextBlock text) text.Foreground = Purple;
        if (content is Control control) control.Foreground = Purple;
        return field;
    }

    /// A game object's values as the game has them, read-only (with or without a map open): to see
    /// what an object is, e.g. ChinaCommandCenter's command set, before changing it for a map.
    private static void GameValues(StackPanel panel, EditorModel editor, ObjectItem item, Window? window)
    {
        panel.Children.Add(Ui.Header("Game values"));
        string N(double value) => Invariant(value);
        void Value(string label, string value, string id) => panel.Children.Add(Ui.Field(label, Ui.Text(value).Id(id)));
        Value("Name in game", item.DisplayText.Length > 0 ? item.DisplayText.Replace("&", "") : "—", "game.displayName");
        Value("Scale", N(item.Scale), "game.scale");
        Value("Color tint", item.Tint == System.Numerics.Vector3.One ? "none" : $"R {N(item.Tint.X)}  G {N(item.Tint.Y)}  B {N(item.Tint.Z)}", "game.tint");
        Value("Build cost", item.BuildCost.ToString(CultureInfo.InvariantCulture), "game.buildCost");
        Value("Build time (s)", N(item.BuildTime), "game.buildTime");
        Value("Health", N(item.MaxHealth), "game.maxHealth");
        Value("Armor", item.Armor.Length > 0 ? item.Armor : "—", "game.armor");
        panel.Children.Add(Ui.Header("Weapons"));
        string[] slots = ["PRIMARY", "SECONDARY", "TERTIARY"];
        var any = false;
        for (int i = 0; i < 3; ++i)
        {
            var weapon = item.Weapons[i];
            if (weapon.Length == 0) continue;
            any = true;
            var damage = item.Damages[i];
            Value(slots[i], weapon + (damage >= 0 ? $"   damage {N(damage)}" : ""), "game.weapon." + slots[i]);
        }
        if (!any) panel.Children.Add(Ui.Text("No weapons", 11, Ui.Secondary));
        panel.Children.Add(Ui.Header($"Command set  {item.CommandSet}"));
        panel.Children.Add(CommandGrid(editor, item, window, readOnly: true));
        panel.Children.Add(Wrapped(Ui.Text("As the game has it. Copy to This Map or Edit for This Map to change it for a map.", 11, Ui.Secondary)));
    }

    private static string Invariant(double value) => value.ToString("0.###", CultureInfo.InvariantCulture);

    private static bool TryNumber(string text, out double value) =>
        double.TryParse(text.Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out value);

    /// Builds the section into `panel`; `window` owns the dialogs.
    public static void Build(StackPanel panel, EditorModel editor, ObjectItem item, Window? window)
    {
        panel.Children.Add(Ui.Header("This map"));
        if (!editor.CanEditMap)
        {
            panel.Children.Add(Wrapped(Ui.Text("Open a map in the Maps mode to give it objects of its own", 12, Ui.Secondary)));
            GameValues(panel, editor, item, window);
            return;
        }
        var name = item.Name;
        void Send(string command) => editor.Send(command);
        panel.Children.Add(UndoRow(editor));
        if (item.Layer.Length == 0)
        {
            panel.Children.Add(Wrapped(Ui.Text($"{item.Name} is the game's. A copy is a new object of {editor.MapScene.Name} only; " +
                                               "Edit for This Map changes the game's object on this map.", 11, Ui.Secondary)));
            panel.Children.Add(Ui.Row(
                Ui.Button("Copy to This Map…", () =>
                {
                    if (NamePrompt.Ask(window, "Copy to This Map", $"A new object of this map, made from {name}:", name + "Copy") is { } copy)
                        Send(CommandText.Of("mapobj.copy", name, copy));
                }, "mapobj.copy"),
                Ui.Button("Edit for This Map", () => Send(CommandText.Of("mapobj.override", name)), "mapobj.override")));
            GameValues(panel, editor, item, window);
            return;
        }

        var badge = new Border
        {
            Background = BadgeBrush(item.Layer), CornerRadius = new CornerRadius(3), Padding = new Thickness(6, 1, 6, 1),
            // The text carries the id: a Border is not in the UI Automation tree.
            Child = Ui.Text(item.LayerLabel, 11, Brushes.White).Id("mapobj.badge"), Margin = new Thickness(0, 0, 8, 0),
        };
        var kindText = item.Layer switch
        {
            "copy" => $"a new object of this map, made from {item.Parent}",
            "override" => "the game's object, changed on this map",
            _ => "an object only this map's map.ini defines",
        };
        panel.Children.Add(Ui.Row(badge, Ui.Text(kindText, 11, Ui.Secondary)));

        panel.Children.Add(Changed("Name in game", Ui.CommitField(item.DisplayText, text => Send(CommandText.Of("mapobj.set", name, "display_name", text)), "mapobj.displayName"),
                                   item.Changed("display_name")));
        panel.Children.Add(Changed("Scale", NumberField(Invariant(item.Scale), v => Send(CommandText.Of("mapobj.set", name, "scale", Invariant(v))), "mapobj.scale"),
                                   item.Changed("scale")));
        panel.Children.Add(Changed("Color tint", TintEditor(editor, item), item.Changed("tint")));
        panel.Children.Add(Changed("Build cost", NumberField(item.BuildCost.ToString(CultureInfo.InvariantCulture),
                                                             v => Send(CommandText.Of("mapobj.set", name, "build_cost", ((int)Math.Round(v)).ToString(CultureInfo.InvariantCulture))), "mapobj.buildCost"),
                                   item.Changed("build_cost")));
        panel.Children.Add(Changed("Build time (s)", NumberField(Invariant(item.BuildTime), v => Send(CommandText.Of("mapobj.set", name, "build_time", Invariant(v))), "mapobj.buildTime"),
                                   item.Changed("build_time")));
        panel.Children.Add(Changed("Health", NumberField(Invariant(item.MaxHealth), v => Send(CommandText.Of("mapobj.set", name, "max_health", Invariant(v))), "mapobj.maxHealth"),
                                   item.Changed("max_health")));
        panel.Children.Add(Changed("Armor", Ui.Choice(editor.Armors.Select(a => (a, a)), item.Armor,
                                                      armor => Send(CommandText.Of("mapobj.set", name, "armor", armor)), "mapobj.armor"),
                                   item.Changed("armor")));

        panel.Children.Add(Ui.Header("Weapons"));
        var weapons = editor.LayerWeapons.Where(w => w.Object == name).ToList();
        if (weapons.Count == 0) panel.Children.Add(Ui.Text("No weapons", 11, Ui.Secondary));
        foreach (var weapon in weapons)
        {
            var label = Ui.Text(weapon.Weapon + (weapon.MapWeapon ? "  (this map's copy)" : ""), 11, weapon.MapWeapon ? Purple : null);
            label.Width = 230;
            var damage = NumberField(weapon.HasDamage ? Invariant(weapon.Damage) : "", v => Send(CommandText.Of("mapobj.damage", name, weapon.Slot, Invariant(v))),
                                     "mapobj.damage." + weapon.Slot, 70);
            damage.ToolTip = "PrimaryDamage; changing it makes the map's own copy of the weapon";
            if (weapon.MapWeapon) damage.Foreground = Purple;
            panel.Children.Add(Ui.Field(weapon.Slot, Ui.Row(label, Ui.Text("Damage", 11, Ui.Secondary), damage), 80));
        }

        var setHeader = Ui.Header($"Command set  {item.CommandSet}");
        if (item.Changed("command_set")) setHeader.Foreground = Purple;
        panel.Children.Add(setHeader);
        panel.Children.Add(CommandGrid(editor, item, window));
        // "+": a button into the next free slot (1-12, then 13-14; the core says when the set is full).
        var addMenu = new ContextMenu().Id("mapobj.add.menu");
        MenuItem AddItem(string header, string id, Action click)
        {
            var entry = new MenuItem { Header = header }.Id(id);
            entry.Click += (_, _) => click();
            addMenu.Items.Add(entry);
            return entry;
        }
        AddItem("Build Unit…", "mapobj.add.build", () =>
        {
            if (ObjectPicker.Ask(window, editor, $"What {name} builds (into the next free slot)") is { } unit)
                editor.Send(CommandText.Of("mapobj.train", name, unit));
        });
        AddItem("Ability from Another Object…", "mapobj.add.ability", () =>
        {
            if (AbilityPicker.Ask(window, editor, name) is var (source, button))
                editor.Send(CommandText.Of("mapobj.ability", name, source, button));
        });
        AddItem("Command Button…", "mapobj.add.button", () =>
        {
            if (ButtonPicker.Ask(window, editor, $"A command button for the next free slot of {name}") is { } button)
                editor.Send(CommandText.Of("mapobj.add", name, button));
        });
        var add = Ui.Button("+ Add Button", () => { }, "mapobj.add").Tip("A button into the next free slot of the command set");
        add.ContextMenu = addMenu;
        add.Click += (_, _) =>
        {
            addMenu.PlacementTarget = add;
            addMenu.IsOpen = true;
        };
        var addNote = Ui.Text(editor.MapEditor.NoteKind == "error" ? editor.MapEditor.Note : "", 11, Ui.ErrorBrush).Id("mapobj.add.note");
        addNote.TextWrapping = TextWrapping.Wrap;
        panel.Children.Add(Ui.Row(add, addNote));
        var slots = editor.Slots(item);
        var extra = Enumerable.Range(15, 4).Where(s => slots[s - 1] != null).Select(s => $"{s}: {editor.Button(slots[s - 1])?.Label ?? slots[s - 1]}").ToList();
        if (extra.Count > 0)
            panel.Children.Add(Wrapped(Ui.Text("Not shown in the game (slots 15–18): " + string.Join(", ", extra), 11, Ui.Warning)));

        panel.Children.Add(Ui.Row(item.Layer == "override"
            ? Ui.Button("Revert to Game", () => Send(CommandText.Of("mapobj.revert", name)), "mapobj.revert")
            : Ui.Button("Delete from Map", () => Send(CommandText.Of("mapobj.delete", name)), "mapobj.delete")));

        foreach (var note in editor.LayerNotes.Where(n => n.Object == name))
            panel.Children.Add(NoteText(note));
    }

    /// Undo and Redo of the map's one history (placed objects and the map's objects, map.undo /
    /// map.redo, like Edit > Undo and Ctrl+Z): here too, because a field just typed keeps Ctrl+Z
    /// for its own text.
    private static StackPanel UndoRow(EditorModel editor)
    {
        var undo = Ui.Button("↶ Undo", editor.Undo, "mapobj.undo").Tip("Undo the last edit of the map (Ctrl+Z)");
        var redo = Ui.Button("↷ Redo", editor.Redo, "mapobj.redo").Tip("Redo (Ctrl+Y)");
        undo.IsEnabled = editor.MapEdit.UndoCount > 0;
        redo.IsEnabled = editor.MapEdit.RedoCount > 0;
        return Ui.Row(undo, redo);
    }

    /// The map's map.ini as it will be written, with the notes about the file.
    public static Expander FileView(EditorModel editor)
    {
        var content = new StackPanel();
        foreach (var note in editor.LayerNotes.Where(n => n.Object.Length == 0)) content.Children.Add(NoteText(note));
        content.Children.Add(new TextBox
        {
            Text = editor.Layer.IniText.Length == 0 ? "(no map.ini: the map has no objects of its own)" : editor.Layer.IniText,
            IsReadOnly = true, FontFamily = new FontFamily("Consolas"), FontSize = 11, TextWrapping = TextWrapping.NoWrap,
            HorizontalScrollBarVisibility = ScrollBarVisibility.Auto, MaxHeight = 320, VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
        }.Id("mapobj.iniText"));
        var counts = editor.Layer.ErrorCount + editor.Layer.WarningCount > 0
            ? $"  ({editor.Layer.ErrorCount} errors, {editor.Layer.WarningCount} warnings)" : "";
        return new Expander { Header = "map.ini" + counts, Content = content, Margin = new Thickness(0, 10, 0, 0) }.Id("mapobj.file");
    }

    private static TextBlock NoteText(LayerNote note)
    {
        var text = Ui.Text(note.Text, 11, note.Level == "error" ? Ui.ErrorBrush : Ui.Warning);
        text.TextWrapping = TextWrapping.Wrap;
        text.TextTrimming = TextTrimming.None;
        return text;
    }

    private static TextBlock Wrapped(TextBlock text)
    {
        text.TextWrapping = TextWrapping.Wrap;
        text.TextTrimming = TextTrimming.None;
        return text;
    }

    /// A number field: sends on Enter or when it loses the keyboard, if it is a number and changed.
    private static TextBox NumberField(string value, Action<double> commit, string id, double width = 90)
    {
        var box = new TextBox { Text = value, Width = width, Margin = new Thickness(2), HorizontalAlignment = HorizontalAlignment.Left }.Id(id);
        AutomationProperties.SetName(box, id);
        void Commit()
        {
            if (box.Text != value && TryNumber(box.Text, out var number))
            {
                value = box.Text;
                commit(number);
            }
        }
        box.KeyDown += (_, e) =>
        {
            if (e.Key != Key.Enter) return;
            Commit();
            e.Handled = true;
        };
        box.LostKeyboardFocus += (_, _) => Commit();
        return box;
    }

    /// R, G, B multipliers (0..2 sliders and fields) and a swatch of the result on a mid gray.
    private static StackPanel TintEditor(EditorModel editor, ObjectItem item)
    {
        var tint = new[] { item.Tint.X, item.Tint.Y, item.Tint.Z };
        var swatch = new Border { Width = 28, Height = 18, BorderBrush = Brushes.Gray, BorderThickness = new Thickness(1), Margin = new Thickness(4, 0, 0, 0) }
            .Id("mapobj.tint.swatch");
        void Paint() => swatch.Background = new SolidColorBrush(Color.FromRgb(
            (byte)Math.Clamp(tint[0] * 160, 0, 255), (byte)Math.Clamp(tint[1] * 160, 0, 255), (byte)Math.Clamp(tint[2] * 160, 0, 255)));
        Paint();
        void Send() => editor.Send(CommandText.Of("mapobj.tint", item.Name, FormattableString.Invariant($"{tint[0]:0.###}"),
                                            FormattableString.Invariant($"{tint[1]:0.###}"), FormattableString.Invariant($"{tint[2]:0.###}")));
        var rows = new StackPanel();
        string[] names = ["R", "G", "B"];
        for (int i = 0; i < 3; ++i)
        {
            var channel = i;
            var slider = new Slider { Minimum = 0, Maximum = 2, Value = tint[i], Width = 150, SmallChange = 0.05, LargeChange = 0.1,
                                      IsSnapToTickEnabled = true, TickFrequency = 0.05, VerticalAlignment = VerticalAlignment.Center }
                .Id("mapobj.tint." + names[i]);
            AutomationProperties.SetName(slider, "Tint " + names[i]);
            var field = NumberField(Invariant(tint[i]), v =>
            {
                tint[channel] = (float)Math.Clamp(v, 0, 10);
                Send();
            }, "mapobj.tint." + names[i] + ".value", 54);
            slider.ValueChanged += (_, _) =>
            {
                field.Text = Invariant(slider.Value);
                tint[channel] = (float)slider.Value;
                Paint();
            };
            // Sent when the user lets go (a drag would be a command per pixel).
            slider.PreviewMouseUp += (_, _) => Send();
            slider.KeyUp += (_, _) => Send();
            rows.Children.Add(Ui.Row(Ui.Text(names[i], 11, Ui.Secondary), slider, field));
        }
        return Ui.Row(rows, swatch, Ui.Button("None", () =>
        {
            tint = [1, 1, 1];
            Send();
        }, "mapobj.tint.none"));
    }

    /// Slots 1–14 as the game's control bar has them: two rows of seven.
    private static UniformGrid CommandGrid(EditorModel editor, ObjectItem item, Window? window, bool readOnly = false)
    {
        var grid = new UniformGrid { Rows = 2, Columns = 7, Margin = new Thickness(0, 2, 0, 4), HorizontalAlignment = HorizontalAlignment.Left }
            .Id("mapobj.slots");
        var slots = editor.Slots(item);
        for (int slot = 1; slot <= 14; ++slot)
        {
            var number = slot;
            var button = editor.Button(slots[slot - 1]);
            var text = button?.Label ?? slots[slot - 1] ?? "";
            var cell = new Button
            {
                Width = 58, Height = 46, Margin = new Thickness(1), Padding = new Thickness(2),
                Background = text.Length > 0 ? SlotBrush : Brushes.Transparent, Foreground = Brushes.White,
                BorderBrush = Brushes.DimGray,
                Content = new TextBlock
                {
                    Text = text.Length > 0 ? text : number.ToString(CultureInfo.InvariantCulture), FontSize = 9.5,
                    TextWrapping = TextWrapping.Wrap, TextAlignment = TextAlignment.Center,
                    Foreground = text.Length > 0 ? Brushes.White : Brushes.Gray,
                },
                ToolTip = text.Length > 0 ? $"{number}: {slots[number - 1]}" + (button != null ? $" ({button.Command})" : "") : $"Slot {number} is empty",
            }.Id($"mapobj.slot.{slot}");
            AutomationProperties.SetName(cell, $"Slot {slot}");
            if (item.SlotChanged(number))
            {
                cell.BorderBrush = Purple;
                cell.BorderThickness = new Thickness(2);
                cell.Background = new SolidColorBrush(Color.FromRgb(0x3A, 0x22, 0x5A));
            }
            if (!readOnly)
            {
                var menu = SlotMenu(editor, item, number, slots[number - 1] != null, window);
                cell.ContextMenu = menu;
                cell.Click += (_, _) =>
                {
                    menu.PlacementTarget = cell;
                    menu.IsOpen = true;
                };
            }
            grid.Children.Add(cell);
        }
        return grid;
    }

    private static ContextMenu SlotMenu(EditorModel editor, ObjectItem item, int slot, bool filled, Window? window)
    {
        var name = item.Name;
        var menu = new ContextMenu().Id($"mapobj.slot.{slot}.menu");
        MenuItem Item(string header, string id, Action click, bool enabled = true)
        {
            var entry = new MenuItem { Header = header, IsEnabled = enabled }.Id(id);
            entry.Click += (_, _) => click();
            menu.Items.Add(entry);
            return entry;
        }
        Item("Ability from Another Object…", "mapobj.slot.ability", () =>
        {
            if (AbilityPicker.Ask(window, editor, name) is var (source, button))
                editor.Send(CommandText.Of("mapobj.ability", name, source, button, slot.ToString(CultureInfo.InvariantCulture)));
        });
        Item("Build Unit…", "mapobj.slot.build", () =>
        {
            if (ObjectPicker.Ask(window, editor, $"What {name} builds in slot {slot}") is { } unit)
                editor.Send(CommandText.Of("mapobj.build", name, unit, slot.ToString(CultureInfo.InvariantCulture)));
        });
        menu.Items.Add(new Separator());
        Item("Move Left", "mapobj.slot.left", () => editor.Send(CommandText.Of("mapobj.swap", name, $"{slot}", $"{slot - 1}")), slot > 1);
        Item("Move Right", "mapobj.slot.right", () => editor.Send(CommandText.Of("mapobj.swap", name, $"{slot}", $"{slot + 1}")), slot < 14);
        Item("Empty Slot", "mapobj.slot.empty", () => editor.Send(CommandText.Of("mapobj.button", name, $"{slot}")), filled);
        return menu;
    }
}

/// Asks for a text (the name of a copy).
public sealed class NamePrompt : Window
{
    public readonly TextBox Box;
    private bool accepted;

    private NamePrompt(Window? owner, string title, string question, string value)
    {
        Owner = owner;
        Title = title;
        SizeToContent = SizeToContent.WidthAndHeight;
        ResizeMode = ResizeMode.NoResize;
        WindowStartupLocation = owner != null ? WindowStartupLocation.CenterOwner : WindowStartupLocation.CenterScreen;
        ShowInTaskbar = false;
        this.Id("mapobj.namePrompt");
        var panel = new StackPanel { Margin = new Thickness(16), Width = 380 };
        panel.Children.Add(Ui.Text(question));
        Box = new TextBox { Text = value, Margin = new Thickness(0, 6, 0, 10) }.Id("mapobj.namePrompt.name");
        AutomationProperties.SetName(Box, "Name");
        panel.Children.Add(Box);
        var ok = Ui.Button("Copy", () =>
        {
            accepted = true;
            Close();
        }, "mapobj.namePrompt.ok");
        ok.IsDefault = true;
        var cancel = Ui.Button("Cancel", Close, "mapobj.namePrompt.cancel");
        cancel.IsCancel = true;
        var buttons = Ui.Row(cancel, ok);
        buttons.HorizontalAlignment = HorizontalAlignment.Right;
        panel.Children.Add(buttons);
        Content = panel;
        Loaded += (_, _) =>
        {
            Box.Focus();
            Box.SelectAll();
        };
    }

    public static string? Ask(Window? owner, string title, string question, string value)
    {
        var prompt = new NamePrompt(owner, title, question, value);
        prompt.ShowDialog();
        var text = prompt.Box.Text.Trim();
        return prompt.accepted && text.Length > 0 ? text : null;
    }
}

/// Picks an object of the game or the map (searchable).
public sealed class ObjectPicker : Window
{
    private readonly TextBox search;
    public readonly ListBox List;
    private readonly EditorModel editor;
    private bool accepted;

    internal ObjectPicker(Window? owner, EditorModel editor, string title, Action<ObjectItem?>? selected = null, UIElement? side = null)
    {
        this.editor = editor;
        Owner = owner;
        Title = title;
        Width = side == null ? 420 : 760;
        Height = 520;
        WindowStartupLocation = owner != null ? WindowStartupLocation.CenterOwner : WindowStartupLocation.CenterScreen;
        ShowInTaskbar = false;
        this.Id("mapobj.picker");
        var root = new DockPanel { Margin = new Thickness(10) };
        var buttons = Ui.Row(Ui.Button("Cancel", Close, "mapobj.picker.cancel"), Ui.Button("Choose", Accept, "mapobj.picker.ok"));
        buttons.HorizontalAlignment = HorizontalAlignment.Right;
        DockPanel.SetDock(buttons, Dock.Bottom);
        root.Children.Add(buttons);
        if (side != null)
        {
            DockPanel.SetDock(side, Dock.Right);
            root.Children.Add(side);
        }
        search = new TextBox { Margin = new Thickness(0, 0, 0, 6) }.Id("mapobj.picker.search");
        AutomationProperties.SetName(search, "Search objects");
        search.TextChanged += (_, _) => Fill();
        DockPanel.SetDock(search, Dock.Top);
        root.Children.Add(search);
        List = new ListBox().Id("mapobj.picker.list");
        List.MouseDoubleClick += (_, _) => Accept();
        List.SelectionChanged += (_, _) => selected?.Invoke(List.SelectedItem is ListBoxItem { Tag: ObjectItem item } ? item : null);
        root.Children.Add(List);
        Content = root;
        Fill();
        Loaded += (_, _) => search.Focus();
    }

    private void Fill()
    {
        var text = search.Text.Trim();
        List.Items.Clear();
        foreach (var item in editor.Objects.Where(o => text.Length == 0 || o.Name.Contains(text, StringComparison.OrdinalIgnoreCase) ||
                                                       o.DisplayText.Contains(text, StringComparison.OrdinalIgnoreCase)).Take(400))
        {
            var label = item.DisplayText.Length > 0 ? $"{item.Name}  —  {item.DisplayText}" : item.Name;
            if (item.Layer.Length > 0) label += $"  [{item.LayerLabel}]";
            List.Items.Add(new ListBoxItem { Content = label, Tag = item }.Id("mapobj.picker." + item.Name));
        }
    }

    private bool CanAccept => List.SelectedItem != null;

    private void Accept()
    {
        if (!CanAccept) return;
        accepted = true;
        Close();
    }

    public string? Chosen => accepted && List.SelectedItem is ListBoxItem { Tag: ObjectItem item } ? item.Name : null;

    public static string? Ask(Window? owner, EditorModel editor, string title)
    {
        var picker = new ObjectPicker(owner, editor, title);
        picker.ShowDialog();
        return picker.Chosen;
    }
}

/// Picks another object, then one of the buttons of its command set (an ability to copy).
public static class AbilityPicker
{
    public static (string Source, string Button)? Ask(Window? owner, EditorModel editor, string target)
    {
        var buttons = new ListBox { Width = 320, Margin = new Thickness(8, 0, 0, 0) }.Id("mapobj.ability.buttons");
        ObjectPicker? picker = null;
        picker = new ObjectPicker(owner, editor, $"An ability for {target}: an object, then one of its buttons", item =>
        {
            buttons.Items.Clear();
            if (item == null) return;
            var slots = editor.Slots(item);
            for (int slot = 0; slot < 18; ++slot)
            {
                if (slots[slot] is not { } name) continue;
                var button = editor.Button(name);
                buttons.Items.Add(new ListBoxItem
                {
                    Content = $"{slot + 1}: {button?.Label ?? name}  ({button?.Command ?? "?"})", Tag = name,
                }.Id("mapobj.ability.button." + name));
            }
        }, buttons);
        picker.ShowDialog();
        if (picker.Chosen is { } source && buttons.SelectedItem is ListBoxItem { Tag: string button }) return (source, button);
        return null;
    }
}

/// Picks any command button of the game or the open map (searchable): "+ Command Button…".
public sealed class ButtonPicker : Window
{
    private readonly TextBox search;
    public readonly ListBox List;
    private readonly EditorModel editor;
    private bool accepted;

    private ButtonPicker(Window? owner, EditorModel editor, string title)
    {
        this.editor = editor;
        Owner = owner;
        Title = title;
        Width = 560;
        Height = 520;
        WindowStartupLocation = owner != null ? WindowStartupLocation.CenterOwner : WindowStartupLocation.CenterScreen;
        ShowInTaskbar = false;
        this.Id("mapobj.buttonPicker");
        var root = new DockPanel { Margin = new Thickness(10) };
        var buttons = Ui.Row(Ui.Button("Cancel", Close, "mapobj.buttonPicker.cancel"), Ui.Button("Choose", Accept, "mapobj.buttonPicker.ok"));
        buttons.HorizontalAlignment = HorizontalAlignment.Right;
        DockPanel.SetDock(buttons, Dock.Bottom);
        root.Children.Add(buttons);
        search = new TextBox { Margin = new Thickness(0, 0, 0, 6) }.Id("mapobj.buttonPicker.search");
        AutomationProperties.SetName(search, "Search command buttons");
        search.TextChanged += (_, _) => Fill();
        DockPanel.SetDock(search, Dock.Top);
        root.Children.Add(search);
        List = new ListBox().Id("mapobj.buttonPicker.list");
        List.MouseDoubleClick += (_, _) => Accept();
        root.Children.Add(List);
        Content = root;
        Fill();
        Loaded += (_, _) => search.Focus();
    }

    private void Fill()
    {
        var text = search.Text.Trim();
        List.Items.Clear();
        foreach (var button in editor.Buttons.Values.Where(b => text.Length == 0 || b.Name.Contains(text, StringComparison.OrdinalIgnoreCase) ||
                                                               b.Text.Contains(text, StringComparison.OrdinalIgnoreCase))
                     .OrderBy(b => b.Name, StringComparer.Ordinal).Take(500))
        {
            var label = button.Label == button.Name ? $"{button.Name}  ({button.Command})" : $"{button.Name}  —  {button.Label}  ({button.Command})";
            List.Items.Add(new ListBoxItem { Content = label, Tag = button.Name }.Id("mapobj.buttonPicker." + button.Name));
        }
    }

    private void Accept()
    {
        if (List.SelectedItem == null) return;
        accepted = true;
        Close();
    }

    public static string? Ask(Window? owner, EditorModel editor, string title)
    {
        var picker = new ButtonPicker(owner, editor, title);
        picker.ShowDialog();
        return picker.accepted && picker.List.SelectedItem is ListBoxItem { Tag: string name } ? name : null;
    }
}
