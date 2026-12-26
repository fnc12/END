namespace EndEditor;

/// The sides the side pickers offer (Views/MapSideFilter.cs, Views/ObjectForSideChoice.cs).
public static class EditorModelSideChoices
{
    /// The game's playable factions' sides, then the other sides the map's objects are for (objectForSide), each once.
    public static List<string> SideChoices(this EditorModel editor)
    {
        var sides = new List<string>();
        foreach (var side in editor.Factions.Select(f => f.Side).Concat(editor.MapScene.Objects.Select(o => o.Side)))
            if (side.Length > 0 && !sides.Contains(side)) sides.Add(side);
        return sides;
    }
}
