namespace EndEditor.Core;

/// The open map's properties as the core wrote them into the store (map_properties, map_world_info,
/// map_strings) and the "?" help of the terms the editor shows (editor_terms): what the Map Properties
/// dialog shows (the same as macos/MapProperties.swift).
/// ListNameSource: "map.str", "game", "missing" (the game shows MISSING) or "file" (no mapName).
public sealed record MapNameInfo(string MapName, string ListName, string ListNameSource, int StartPositions, bool Purple)
{
    public static readonly MapNameInfo Initial = new("", "", "", 0, false);
}

public sealed record WorldInfoItem(string Key, string Type, string Value);

/// GameLabel: the game's string table has the label too (the game shows its own text); UsedBy: what names it.
public sealed record MapStringItem(string Label, string Text, bool GameLabel, string UsedBy);

public sealed record EditorTerm(string Subject, string Term, string Title, string Help);

public sealed class MapPropertiesData
{
    public long Revision = -1;
    public MapNameInfo Name = MapNameInfo.Initial;
    public List<WorldInfoItem> WorldInfo = [];
    public List<MapStringItem> Strings = [];
    public MapSlotRulesData SlotRules = new();
}

public sealed partial class StoreReader
{
    /// The map row's properties_revision: grows when map_properties, map_world_info or map_strings change.
    public long PropertiesRevision()
    {
        long revision = -1;
        Rows("SELECT properties_revision FROM map WHERE id = 1", r => revision = r.GetInt64(0));
        return revision;
    }

    public MapPropertiesData MapProperties()
    {
        var result = new MapPropertiesData { Revision = PropertiesRevision() };
        Rows("SELECT map_name, list_name, list_name_source, start_positions, purple FROM map_properties WHERE id = 1",
             r => result.Name = new MapNameInfo(Text(r, 0), Text(r, 1), Text(r, 2), r.GetInt32(3), r.GetInt32(4) != 0));
        Rows("SELECT key, type, value FROM map_world_info ORDER BY position",
             r => result.WorldInfo.Add(new WorldInfoItem(Text(r, 0), Text(r, 1), Text(r, 2))));
        Rows("SELECT label, text, game_label, used_by FROM map_strings ORDER BY position",
             r => result.Strings.Add(new MapStringItem(Text(r, 0), Text(r, 1), r.GetInt32(2) != 0, Text(r, 3))));
        result.SlotRules = MapSlotRules();
        return result;
    }

    /// The terms by name, and by "subject/name" too: two subjects can name a term alike (new_map's and terrain's
    /// "texture"); by the name alone it is the first one's.
    public Dictionary<string, EditorTerm> EditorTerms()
    {
        var result = new Dictionary<string, EditorTerm>();
        Rows("SELECT subject, term, title, help FROM editor_terms ORDER BY id", r =>
        {
            var term = new EditorTerm(Text(r, 0), Text(r, 1), Text(r, 2), Text(r, 3));
            result.TryAdd(term.Term, term);
            result[term.Subject + "/" + term.Term] = term;
        });
        return result;
    }
}
