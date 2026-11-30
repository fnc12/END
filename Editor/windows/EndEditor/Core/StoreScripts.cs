namespace EndEditor.Core;

/// The open map's scripts as the core wrote them into the store (map_script_players, map_scripts,
/// map_script_lines, map_script_parts, map_script_hints): what the Scripts pane shows, read-only.
public sealed record ScriptPlayer(long Id, int Side, string Name, string Label, string DisplayName, string Faction,
                                  string FactionSide, bool Human, int GroupCount, int ScriptCount, int ProblemCount,
                                  string Role, string Hint, string HintSource)
{
    public bool HasNothing => ScriptCount == 0 && GroupCount == 0;
}

/// A script group (Kind "group") or a script.
public sealed record ScriptNode(long Id, long PlayerId, long GroupId, string Kind, int Position, string Name, string Label,
                                string Comment, string ConditionComment, string ActionComment, bool Active, bool OneShot,
                                bool Easy, bool Normal, bool Hard, bool Subroutine, int DelaySeconds, int ConditionCount,
                                int OrCount, int ActionCount, int FalseActionCount, int ScriptCount, int ProblemCount,
                                string Problem, string SearchText)
{
    public bool IsGroup => Kind == "group";
}

/// A hint in plain words; Source says where the engine does it (a tooltip).
public sealed record ScriptHint(string Topic, string Text, string Source = "")
{
    /// "This map has no scripts." and what that means in play: the banner above the tree.
    public bool IsEmptyMap => Topic is "empty" or "empty_play";
}

public sealed class MapScripts
{
    public List<ScriptPlayer> Players = [];
    public List<ScriptNode> Nodes = [];
    public List<ScriptHint> Hints = [];  // about the whole map
    public bool IsEmpty => Hints.Any(h => h.Topic == "empty");
}

public sealed record ScriptPart(string Text, bool Value, string ParameterType, string Raw);

public sealed record ScriptLine(long Id, string Section, int Clause, int Position, int Type, string InternalName,
                                string TemplateName, string Status, string Note, string Text, List<ScriptPart> Parts);

public sealed class ScriptDetail
{
    public List<ScriptLine> Lines = [];
    public List<ScriptHint> Hints = [];
}

public sealed partial class StoreReader
{
    public MapScripts MapScripts()
    {
        var result = new MapScripts();
        Rows("""
             SELECT id, side, name, label, display_name, faction, faction_side, human, group_count, script_count,
                    problem_count, role, hint, hint_source FROM map_script_players ORDER BY id
             """,
             r => result.Players.Add(new ScriptPlayer(r.GetInt64(0), r.GetInt32(1), Text(r, 2), Text(r, 3), Text(r, 4), Text(r, 5),
                                                      Text(r, 6), r.GetInt32(7) != 0, r.GetInt32(8), r.GetInt32(9),
                                                      r.GetInt32(10), Text(r, 11), Text(r, 12), Text(r, 13))));
        Rows("""
             SELECT id, player_id, group_id, kind, position, name, label, comment, condition_comment, action_comment,
                    active, one_shot, easy, normal, hard, subroutine, delay_seconds, condition_count, or_count,
                    action_count, false_action_count, script_count, problem_count, problem, search_text
             FROM map_scripts ORDER BY player_id, group_id, position
             """,
             r => result.Nodes.Add(new ScriptNode(r.GetInt64(0), r.GetInt64(1), r.GetInt64(2), Text(r, 3), r.GetInt32(4),
                                                  Text(r, 5), Text(r, 6), Text(r, 7), Text(r, 8), Text(r, 9),
                                                  r.GetInt32(10) != 0, r.GetInt32(11) != 0, r.GetInt32(12) != 0,
                                                  r.GetInt32(13) != 0, r.GetInt32(14) != 0, r.GetInt32(15) != 0,
                                                  r.GetInt32(16), r.GetInt32(17), r.GetInt32(18), r.GetInt32(19),
                                                  r.GetInt32(20), r.GetInt32(21), r.GetInt32(22), Text(r, 23), Text(r, 24))));
        Rows("SELECT topic, text, source FROM map_script_hints WHERE player_id = 0 AND script_id = 0 ORDER BY id",
             r => result.Hints.Add(new ScriptHint(Text(r, 0), Text(r, 1), Text(r, 2))));
        return result;
    }

    /// One script's (or group's) lines with their parts, and its hints.
    public ScriptDetail ScriptDetail(long id)
    {
        var detail = new ScriptDetail();
        var index = new Dictionary<long, ScriptLine>();
        Rows($"""
              SELECT id, section, clause, position, type, internal_name, template_name, status, note, text
              FROM map_script_lines WHERE script_id = {id}
              ORDER BY CASE section WHEN 'if' THEN 0 WHEN 'then' THEN 1 ELSE 2 END, clause, position
              """, r =>
        {
            var line = new ScriptLine(r.GetInt64(0), Text(r, 1), r.GetInt32(2), r.GetInt32(3), r.GetInt32(4), Text(r, 5),
                                      Text(r, 6), Text(r, 7), Text(r, 8), Text(r, 9), []);
            index[line.Id] = line;
            detail.Lines.Add(line);
        });
        Rows($"""
              SELECT p.line_id, p.text, p.value, p.parameter_type, p.raw FROM map_script_parts p
              JOIN map_script_lines l ON l.id = p.line_id WHERE l.script_id = {id} ORDER BY p.line_id, p.position
              """, r =>
        {
            if (index.TryGetValue(r.GetInt64(0), out var line))
                line.Parts.Add(new ScriptPart(Text(r, 1), r.GetInt32(2) != 0, Text(r, 3), Text(r, 4)));
        });
        Rows($"SELECT topic, text, source FROM map_script_hints WHERE script_id = {id} ORDER BY id",
             r => detail.Hints.Add(new ScriptHint(Text(r, 0), Text(r, 1), Text(r, 2))));
        return detail;
    }
}
