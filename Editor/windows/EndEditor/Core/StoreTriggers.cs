namespace EndEditor.Core;

/// The open map's END triggers as the core wrote them into the store (map_trigger_categories,
/// map_triggers, map_trigger_lines, map_trigger_parts, map_trigger_errors, map_trigger_run_errors, map_trigger_variables,
/// map_predefined_variables, map_trigger_presets, map_trigger_apply, trigger_functions): what the
/// Triggers pane shows (the same as macos/Triggers.swift).
public sealed record TriggerCategoryItem(string Name, int TriggerCount, bool Purple);

public sealed record TriggerItem(long Id, int Position, string Name, string Category, bool Enabled, bool InitiallyOn,
                                 string Comment, string Text, int ErrorCount, bool Purple, bool Failed);

/// Help: the "?" of the part's type when it is an engine term (kind_of, object_status, death_type), "" otherwise.
public sealed record TriggerPartItem(string Text, string Path, string ValueType, string Slot, string TextForm, int Depth, string Help);

public sealed record TriggerLineItem(long Id, long TriggerId, string Section, string Kind, string Path, string DropPath,
                                     string AddPath, int Depth, bool Enabled, string Text, string Phrase, string Error,
                                     string RunError, string Help, List<TriggerPartItem> Parts)
{
    public bool IsHeader => Kind is "section" or "then" or "else";
}

public sealed record TriggerErrorItem(long TriggerId, string Subject, string LinePath, int Line, int Column, string Message);

/// A runtime error of the last test play (END-TRIGGERS-DESIGN.md 10.3): TriggerId and LineId 0 when the
/// map has no such trigger or line (a start value's error, or one edited away since).
public sealed record TriggerRunErrorItem(long TriggerId, long LineId, string TriggerName, string Subject, string LinePath, int Line,
                                         int Column, long Frame, string Kind, string Message);

public sealed record TriggerVariableItem(string Name, string Type, string InitialValue, string Error, bool Purple);

public sealed record PredefinedVariableItem(string Name, string DisplayName, string Reference, string Label, string ValueType,
                                            string DefaultValue, string InitialValue, string Error, bool Purple);

/// Help: the "?" of an engine term (the object events, KindOf, ObjectStatus, DeathType, the kill scored), "" none.
public sealed record TriggerFunctionItem(string FunctionId, string Kind, string Category, string Name, string Phrase, string Hint,
                                         string ParameterTypes, string ReturnType, string DefaultText, string Help);

public sealed record TriggerPresetItem(string ValueType, string Label, string TextForm);

public sealed record TriggerApplyItem(long Serial, string TriggerName, bool Ok, int Line, int Column, string Message);

public sealed class MapTriggers
{
    public long Revision = -1;
    public int ErrorTotal;
    public List<TriggerCategoryItem> Categories = [];
    public List<TriggerItem> Triggers = [];
    public List<TriggerLineItem> Lines = [];
    public List<TriggerErrorItem> Errors = [];
    public List<TriggerRunErrorItem> RunErrors = [];
    public List<TriggerVariableItem> Variables = [];
    public List<PredefinedVariableItem> Predefined = [];
    public List<TriggerPresetItem> Presets = [];
    public List<TriggerFunctionItem> Functions = [];
    public TriggerApplyItem Apply = new(0, "", true, 0, 0, "");
}

public sealed partial class StoreReader
{
    /// The map row's trigger revision and the last Apply's serial: what says the tables changed.
    public (long Revision, long Serial) TriggerMarks()
    {
        long revision = -1, serial = 0;
        Rows("SELECT trigger_revision FROM map WHERE id = 1", r => revision = r.GetInt64(0));
        Rows("SELECT serial FROM map_trigger_apply WHERE id = 1", r => serial = r.GetInt64(0));
        return (revision, serial);
    }

    public MapTriggers MapTriggers()
    {
        var result = new MapTriggers { Revision = TriggerMarks().Revision };
        Rows("SELECT trigger_errors FROM map WHERE id = 1", r => result.ErrorTotal = r.GetInt32(0));
        Rows("SELECT name, trigger_count, purple FROM map_trigger_categories ORDER BY position",
             r => result.Categories.Add(new TriggerCategoryItem(Text(r, 0), r.GetInt32(1), r.GetInt32(2) != 0)));
        Rows("""
             SELECT id, position, name, category, enabled, initially_on, comment, text, error_count, purple, failed
             FROM map_triggers ORDER BY position
             """,
             r => result.Triggers.Add(new TriggerItem(r.GetInt64(0), r.GetInt32(1), Text(r, 2), Text(r, 3), r.GetInt32(4) != 0,
                                                      r.GetInt32(5) != 0, Text(r, 6), Text(r, 7), r.GetInt32(8), r.GetInt32(9) != 0,
                                                      r.GetInt32(10) != 0)));
        var index = new Dictionary<long, TriggerLineItem>();
        Rows("""
             SELECT id, trigger_id, section, kind, path, drop_path, add_path, depth, enabled, text, phrase, error, run_error, help
             FROM map_trigger_lines ORDER BY trigger_id, position
             """, r =>
        {
            var line = new TriggerLineItem(r.GetInt64(0), r.GetInt64(1), Text(r, 2), Text(r, 3), Text(r, 4), Text(r, 5), Text(r, 6),
                                           r.GetInt32(7), r.GetInt32(8) != 0, Text(r, 9), Text(r, 10), Text(r, 11), Text(r, 12), Text(r, 13), []);
            index[line.Id] = line;
            result.Lines.Add(line);
        });
        Rows("SELECT line_id, text, path, value_type, slot, text_form, depth, help FROM map_trigger_parts ORDER BY line_id, position", r =>
        {
            if (index.TryGetValue(r.GetInt64(0), out var line))
                line.Parts.Add(new TriggerPartItem(Text(r, 1), Text(r, 2), Text(r, 3), Text(r, 4), Text(r, 5), r.GetInt32(6), Text(r, 7)));
        });
        Rows("SELECT trigger_id, subject, line_path, line, column, message FROM map_trigger_errors ORDER BY id",
             r => result.Errors.Add(new TriggerErrorItem(r.GetInt64(0), Text(r, 1), Text(r, 2), r.GetInt32(3), r.GetInt32(4), Text(r, 5))));
        Rows("""
             SELECT trigger_id, line_id, trigger_name, subject, line_path, line, column, frame, kind, message
             FROM map_trigger_run_errors ORDER BY id
             """,
             r => result.RunErrors.Add(new TriggerRunErrorItem(r.GetInt64(0), r.GetInt64(1), Text(r, 2), Text(r, 3), Text(r, 4), r.GetInt32(5),
                                                               r.GetInt32(6), r.GetInt64(7), Text(r, 8), Text(r, 9))));
        Rows("SELECT name, type, initial_value, error, purple FROM map_trigger_variables ORDER BY position",
             r => result.Variables.Add(new TriggerVariableItem(Text(r, 0), Text(r, 1), Text(r, 2), Text(r, 3), r.GetInt32(4) != 0)));
        Rows("""
             SELECT name, display_name, reference, label, value_type, default_value, initial_value, error, purple
             FROM map_predefined_variables ORDER BY id
             """,
             r => result.Predefined.Add(new PredefinedVariableItem(Text(r, 0), Text(r, 1), Text(r, 2), Text(r, 3), Text(r, 4), Text(r, 5),
                                                                   Text(r, 6), Text(r, 7), r.GetInt32(8) != 0)));
        Rows("SELECT value_type, label, text_form FROM map_trigger_presets ORDER BY id",
             r => result.Presets.Add(new TriggerPresetItem(Text(r, 0), Text(r, 1), Text(r, 2))));
        Rows("""
             SELECT function_id, kind, category, name, phrase, hint, parameter_types, return_type, default_text, help
             FROM trigger_functions ORDER BY id
             """,
             r => result.Functions.Add(new TriggerFunctionItem(Text(r, 0), Text(r, 1), Text(r, 2), Text(r, 3), Text(r, 4), Text(r, 5),
                                                               Text(r, 6), Text(r, 7), Text(r, 8), Text(r, 9))));
        Rows("SELECT serial, trigger_name, ok, line, column, message FROM map_trigger_apply WHERE id = 1",
             r => result.Apply = new TriggerApplyItem(r.GetInt64(0), Text(r, 1), r.GetInt32(2) != 0, r.GetInt32(3), r.GetInt32(4), Text(r, 5)));
        return result;
    }
}
