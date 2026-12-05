namespace EndEditor.Core;

/// The open map's use of the engine's terrain texture (map_texture_usage): the share of its area the map's textures
/// take (AtlasPercent), the nearer limit's note for the "?" ("" none), and the palette's textures the map could not
/// take now (map_texture_refusals: name → why). Revision -1: no map. The same as macos/Textures.swift.
public sealed record TextureUsage(long Revision, int AtlasPercent, string ClosestNote, Dictionary<string, string> Refusals)
{
    public static readonly TextureUsage None = new(-1, 0, "", []);
}

public sealed partial class StoreReader
{
    /// map_texture_usage's revision: grows with each write of it and of map_texture_refusals; -1 without a map.
    public long TextureUsageRevision()
    {
        long revision = -1;
        Rows("SELECT revision FROM map_texture_usage WHERE id = 1", r => revision = r.GetInt64(0));
        return revision;
    }

    public TextureUsage TextureUsage()
    {
        long revision = -1;
        var percent = 0;
        var note = "";
        Rows("SELECT revision, atlas_percent, closest_note FROM map_texture_usage WHERE id = 1", r =>
        {
            revision = r.GetInt64(0);
            percent = r.GetInt32(1);
            note = Text(r, 2);
        });
        var refusals = new Dictionary<string, string>();
        Rows("SELECT name, note FROM map_texture_refusals ORDER BY id", r => refusals[Text(r, 0)] = Text(r, 1));
        return new TextureUsage(revision, percent, note, refusals);
    }
}
