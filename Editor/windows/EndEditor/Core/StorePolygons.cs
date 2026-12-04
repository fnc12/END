using System.Numerics;

namespace EndEditor.Core;

/// A polygon trigger of the open map (map_polygons with its points; the engine's PolygonTrigger, what
/// scripts call a trigger area and END triggers area("Name"), and the water areas and rivers). Id is its
/// id in the map (m_triggerID), what the polygon.* commands take. Kind: "area", "water", "river";
/// Added/Changed: not as the map was read (purple). Indices: the core's triangles over the points.
public sealed record MapPolygonTrigger(long Id, int Position, string Name, string Layer, string Kind, bool Water, bool River,
                                       int RiverStart, bool Added, bool Changed, Vector4 Bounds, List<Vector3> Points,
                                       uint[] Indices)
{
    public Vector2 Center => new((Bounds.X + Bounds.Z) / 2, (Bounds.Y + Bounds.W) / 2);

    public string KindTitle => Kind switch
    {
        "water" => "Water area",
        "river" => "River",
        _ => "Area",
    };
}

/// The "?" help of a polygon trigger term (polygon_trigger_terms).
public sealed record PolygonTriggerTerm(string Term, string Title, string Help);

/// The map_editor row's polygon trigger columns and the points being drawn (map_polygon_draft). Shown: the
/// layer (polygon.show, the checkbox); Visible: drawn, the layer or the polygon tool (polygons_visible); the
/// selected one is drawn either way. WaterVisible: the water areas' outlines drawn, every polygon trigger is or
/// the water tool is the tool (water_areas_visible); WaterMode, WaterHeight: the water tool's right click
/// ("area" draws a water area, "fill" traces one) and the height (whole world units) a new one gets.
public sealed record PolygonTriggerEditorState(bool Shown, bool Visible, long? Selected, int Point, Vector2 Press, List<Vector2> Draft,
                                               bool WaterVisible = false, string WaterMode = "area", int WaterHeight = 7)
{
    public static readonly PolygonTriggerEditorState Initial = new(false, false, null, -1, Vector2.Zero, []);

    public bool Same(PolygonTriggerEditorState other) =>
        Shown == other.Shown && Visible == other.Visible && Selected == other.Selected && Point == other.Point && Press == other.Press &&
        Draft.SequenceEqual(other.Draft) && WaterVisible == other.WaterVisible && WaterMode == other.WaterMode &&
        WaterHeight == other.WaterHeight;
}

public sealed partial class StoreReader
{
    public List<MapPolygonTrigger> MapPolygonTriggers()
    {
        var result = new List<MapPolygonTrigger>();
        var byId = new Dictionary<long, MapPolygonTrigger>();
        Rows("""
             SELECT trigger_id, position, name, layer, kind, water, river, river_start, added, changed, x0, y0, x1, y1, indices
             FROM map_polygons ORDER BY position
             """, r =>
        {
            var bytes = Blob(r, 14);
            var indices = new uint[bytes.Length / 4];
            Buffer.BlockCopy(bytes, 0, indices, 0, indices.Length * 4);
            var polygon = new MapPolygonTrigger(r.GetInt64(0), r.GetInt32(1), Text(r, 2), Text(r, 3), Text(r, 4), r.GetInt32(5) != 0,
                                                r.GetInt32(6) != 0, r.GetInt32(7), r.GetInt32(8) != 0, r.GetInt32(9) != 0,
                                                new Vector4(F(r, 10), F(r, 11), F(r, 12), F(r, 13)), [], indices);
            result.Add(polygon);
            byId[polygon.Id] = polygon;
        });
        Rows("SELECT trigger_id, x, y, z FROM map_polygon_points ORDER BY trigger_id, position", r =>
        {
            if (byId.TryGetValue(r.GetInt64(0), out var polygon))
                polygon.Points.Add(new Vector3(r.GetInt32(1), r.GetInt32(2), r.GetInt32(3)));
        });
        return result;
    }

    public Dictionary<string, PolygonTriggerTerm> PolygonTriggerTerms()
    {
        var result = new Dictionary<string, PolygonTriggerTerm>();
        Rows("SELECT term, title, help FROM polygon_trigger_terms ORDER BY id",
             r => result[Text(r, 0)] = new PolygonTriggerTerm(Text(r, 0), Text(r, 1), Text(r, 2)));
        return result;
    }

    public PolygonTriggerEditorState PolygonTriggerEditor()
    {
        var result = new PolygonTriggerEditorState(false, false, null, -1, Vector2.Zero, []);
        Rows("""
             SELECT polygons_shown, polygons_visible, polygon_selected, polygon, polygon_point, polygon_press_x, polygon_press_y,
                    water_areas_visible, water_mode, water_height
             FROM map_editor WHERE id = 1
             """, r => result = new PolygonTriggerEditorState(r.GetInt32(0) != 0, r.GetInt32(1) != 0,
                                                             r.GetInt32(2) != 0 ? r.GetInt64(3) : null, r.GetInt32(4),
                                                             new Vector2(F(r, 5), F(r, 6)), [], r.GetInt32(7) != 0, Text(r, 8),
                                                             r.GetInt32(9)));
        Rows("SELECT x, y FROM map_polygon_draft ORDER BY id", r => result.Draft.Add(new Vector2(F(r, 0), F(r, 1))));
        return result;
    }

    /// The water areas again (map_water): they follow their polygon triggers' points.
    public List<(byte[] Vertices, byte[] Indices)> MapWater()
    {
        var result = new List<(byte[] Vertices, byte[] Indices)>();
        Rows("SELECT vertices, indices FROM map_water ORDER BY id", r => result.Add((Blob(r, 0), Blob(r, 1))));
        return result;
    }
}
