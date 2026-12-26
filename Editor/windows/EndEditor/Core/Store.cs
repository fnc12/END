using System.IO;
using System.Numerics;
using Microsoft.Data.Sqlite;

namespace EndEditor.Core;

// What the client reads from the core's store (Editor/core/src/storage.h has every column).

/// An object template. With a map open, Layer says what the map makes of it ("" the game's own,
/// "copy" a new object of the map, "override" a game object the map changes, "map" an object only
/// the map's map.ini defines) and the other values are the object on that map.
public sealed record ObjectItem(long Id, string Name, string Definition, string Parent, string Side, string EditorSorting,
                                string Buildable, string Model, string MuzzleFlashes, string HiddenSubObjects,
                                string KindOf, string SourceFile, int Line, string Layer, string DisplayText,
                                string CommandSet, int BuildCost, double BuildTime, float Scale, Vector3 Tint,
                                double MaxHealth, string Armor, string MapChanged = "", string ChangedSlots = "",
                                string Weapon1 = "", string Weapon2 = "", string Weapon3 = "", double Damage1 = -1, double Damage2 = -1,
                                double Damage3 = -1)
{
    /// PRIMARY, SECONDARY, TERTIARY ("" empty) and their PrimaryDamage (-1 none). Plain fields above: a
    /// record compares arrays by reference, and the client compares rows to see what changed.
    public string[] Weapons => [Weapon1, Weapon2, Weapon3];
    public double[] Damages => [Damage1, Damage2, Damage3];

    /// The Layer column's badge.
    public string LayerLabel => Layer switch { "copy" => "Map copy", "override" => "Map edit", "map" => "Map", _ => "" };

    /// The open map changes this field (display_name, scale, tint, build_cost, build_time, max_health,
    /// armor, command_set): shown in purple.
    public bool Changed(string field) => MapChanged.Split(' ').Contains(field);

    /// The open map changes this slot of its command set (1..18): purple.
    public bool SlotChanged(int slot) => ChangedSlots.Split(' ').Contains(slot.ToString(System.Globalization.CultureInfo.InvariantCulture));
}

/// TextureSwatchRevision grows once the swatches of terrain_textures were written (after the game opened): the
/// texture palette is read again.
/// EndMapsNote: why the map list has none of END's official maps ("" when it has them).
public record struct CoreStatus(string State, string Message, string GameDir, long ObjectCount, long Revision,
                                long MapListRevision, long ObjectsRevision, long TextureSwatchRevision = -1,
                                string EndMapsNote = "")
{
    public static CoreStatus Initial => new("idle", "", "", 0, -1, 0, -1);
}

/// The open map's layer row: its map.ini and map.str as they will be written, counts, the last result.
public sealed record LayerState(int ObjectCount, int ErrorCount, int WarningCount, bool Edited, string IniText,
                                string StringsText, string Message)
{
    public static LayerState Empty => new(0, 0, 0, false, "", "", "");
}

public sealed record LayerWeapon(string Object, string Slot, string Weapon, double Damage, bool HasDamage, bool MapWeapon);

/// A problem of the map's layer; Object "" is about the file.
public sealed record LayerNote(string Object, string Level, string Text);

public sealed record CommandButtonItem(string Name, string Command, string Object, string WeaponSlot, string SpecialPower,
                                       string TextLabel, string Text, string Image, string Layer)
{
    /// What a slot shows: the label's string (without the hotkey's &), else the button's name.
    public string Label => Text.Length > 0 ? Text.Replace("&", "") : Name;
}

/// Everything the Objects mode shows that changes with the open map's layer (status.objects_revision).
public sealed record ObjectsData(List<ObjectItem> Objects, Dictionary<string, string[]> CommandSets,
                                 Dictionary<string, CommandButtonItem> Buttons, List<string> Armors, LayerState Layer,
                                 List<LayerWeapon> Weapons, List<LayerNote> Notes);

public sealed record MapListItem(long Id, string Path, string Name, string Source);

/// A placed object (map_objects). Kind: "model", "marker", "waypoint", "road", "bridge". Side: the side it is for
/// (objectForSide, "" every side); Hidden: the view's side filter (view.side) hides it, so it is neither drawn nor picked.
public sealed record MapObjectItem(long Id, string TemplateName, string Kind, Vector3 Position, float Height, float Angle,
                                   int Flags, long ModelId, string Owner, uint Color, int Start, float Scale, Vector3 Tint,
                                   string Side = "", bool Hidden = false)
{
    public MapObjectItem At(Vector3 position) => this with { Position = position };
}

public sealed record MapLink(string Kind, long From, long To);

public sealed record MapObjectProperty(string Key, string Type, string Value);

/// A player of the map's SidesList, or a start position (Start > 0) of a multiplayer map.
public sealed record MapPlayer(string Name, string DisplayName, string Team, uint Color, bool Neutral, int Start)
{
    public string Label => Neutral ? "Neutral"
        : Start > 0 ? $"Start {Start}"
        : string.IsNullOrEmpty(DisplayName) || DisplayName == Name ? Name : $"{DisplayName} ({Name})";
}

public sealed record RoadTypeItem(string Name, bool Bridge);

public sealed record FactionItem(string Name, string Side);

/// The new_map row: what the New Map dialog starts with and offers (macos/NewMap.swift, NewMapDefaults).
public sealed record NewMapDefaults(int Width, int Height, int Border, double BaseHeight, string Texture, int StartPositions,
                                    int WaterHeight, int Sides, int LargestSide, List<int> SizePresets)
{
    public static readonly NewMapDefaults None = new(100, 100, 30, 10, "", 2, 0, 0, 0, []);

    /// The sizes offered with this border: the presets that fit inside the largest side (the whole map with its
    /// border, 1024) and the largest playable side itself.
    public List<int> Sizes(int border)
    {
        var largest = Math.Max(0, LargestSide - 2 * Math.Max(0, border));
        var sizes = SizePresets.Where(side => side < largest).ToList();
        if (largest > 0) sizes.Add(largest);
        return sizes;
    }
}

/// A Terrain.ini type (terrain_textures), in the file's order: what a new map and the texture tools paint with.
/// Tiles: its tiles as WorldBuilder counts them (0 when its TGA is missing); Color: its average color 0xRRGGBB (-1
/// none); Thumbnail: the palette's swatch, 64 x 64 RGBA rows from the top (empty until the core read it); Help:
/// the core's "?" of the type.
public sealed record TerrainTextureItem(string Name, string Texture, string TerrainClass, bool RestrictConstruction, bool Available,
                                        bool BlendEdges = false, int Tiles = 0, int Color = -1, byte[]? Thumbnail = null,
                                        string Help = "")
{
    public string Label => Name + "  (" + TerrainClass + (RestrictConstruction ? ", no building" : "") + ")";

    /// What the texture tools can paint with: its TGA is there and it is not a BlendEdges type (the edges of
    /// those are drawn by the engine from a texture of their own, not painted).
    public bool Paintable => Available && !BlendEdges;
}

/// A Multiplayer.ini color; Index is the game's color index.
public sealed record PlayerColorItem(int Index, string Name, uint Rgb)
{
    public string Label => Name.StartsWith("Color") && Name.Length > 5 ? Name[5..] : Name;
}

public sealed record TextureData(int Width, int Height, byte[] Rgba);

public sealed record MapModelPart(string Texture, int Blend, int HouseColor, bool TwoSided, byte[] Vertices, byte[] Indices);

public sealed record MapModelData(long Id, string Name, bool Ready, string Message, Vector3 BoundsMin, Vector3 BoundsMax,
                                  List<MapModelPart> Parts);

/// The map row's editing columns.
public record struct MapEditState(long ObjectRevision, int UndoCount, int RedoCount, bool Edited, long LastObject,
                                  string Message, string SavedPath, long PolygonRevision = -1, long TerrainRevision = -1,
                                  long AtlasRevision = -1, string SaveName = "")
{
    public static MapEditState Initial => new(-1, 0, 0, false, 0, "", "");
}

/// The map_editor row: tool, template, owner, angle, picker, waiting points, note (map_editor.h); Texture: the
/// Terrain.ini texture Paint and Fill use; PassabilityMode: what the Passability brush paints ("passable" |
/// "impassable"); PassabilityShown: the overlay switched on (terrain.passability_overlay); PassabilityVisible: the
/// overlay is drawn (switched on, or the Passability brush is the tool); SideShown: the side whose objects the view
/// shows, "" every side (view.side).
public record struct MapEditorState(string Tool, string TemplateName, string RoadType, string Team, double Angle,
                                    bool Picker, Vector2? Pending, Vector2? RoadStart, string Note, string NoteKind,
                                    long NoteSerial, long SelectionRevision, int SelectionCount, int ClipboardCount,
                                    long Revision, HeightToolSettings? Heights = null, string Texture = "",
                                    string PassabilityMode = "impassable", bool PassabilityShown = false,
                                    bool PassabilityVisible = false, string SideShown = "")
{
    /// The tools of the Textures segment, WorldBuilder's texture panel: paint, fill, eyedropper, blend (its Tile and Big
    /// Tile, Flood Fill, Eyedropper and Auto Edge Out tools), cliff_texture (Flood Fill's cliff mode) and passability
    /// (Tile and Big Tile with "Painting pathing info"; the core keeps it apart from its texture tools).
    public static readonly string[] TextureTools = ["paint", "fill", "eyedropper", "blend", "cliff_texture", "passability"];

    public static MapEditorState Initial => new("object", "", "", "", 0, false, null, null, "", "", 0, -1, 0, 0, -1);

    /// The height tools' settings (WorldBuilder's defaults until the store says otherwise).
    public HeightToolSettings HeightSettings => Heights ?? HeightToolSettings.Initial;

    /// Whether the tool is a height tool (raise, lower, plateau, smooth, ramp).
    public bool HeightTool => HeightToolSettings.Tools.Contains(Tool);

    /// Whether the tool is a texture tool.
    public bool TextureTool => TextureTools.Contains(Tool);
}

/// The height tools' settings of the map_editor row (world units), and the ramp being dragged (from, to).
public sealed record HeightToolSettings(string BrushShape, double BrushWidth, double BrushFeather, double Strength, double Target,
                                        int SmoothRate, int SmoothRadius, double RampWidth, Vector2? RampFrom, Vector2? RampTo)
{
    public static readonly HeightToolSettings Initial = new("round", 30, 30, 1.875, 10, 2, 1, 40, null, null);
    public static readonly string[] Tools = ["raise", "lower", "plateau", "smooth", "ramp"];
}

/// The mouse gesture in progress (map_editor's gesture, drag_dx, drag_dy).
public record struct MapGesture(string Kind, Vector2 Drag)
{
    public static MapGesture None => new("", Vector2.Zero);
}

/// The play row: the Play button's settings and its last run.
public record struct PlayState(string App, string AppResolved, string Faction, int AiCount, string AiDifficulty,
                               int StartPosition, string Color, string State, string Message, string MapPath,
                               string Command, string LogPath, long Pid, int ExitCode, long Runs, long Revision)
{
    public static PlayState Initial =>
        new("", "", "FactionAmerica", 1, "medium", 1, "Random", "idle", "", "", "", "", 0, 0, 0, -1);
}

/// Progress: how far the loading is (0..1, with Message), read every tick while it loads.
public sealed record MapHeader(string Path, string Name, string State, string Message, double Progress, long Revision,
                               long ModelRevision, int ModelsLoaded, int ModelCount, MapEditState Edit);

/// Everything of the open map but its models.
public sealed class MapScene
{
    public string Key = "";
    public string Name = "";
    public int Width, Height, Border;
    public Vector4 Playable;
    public float[] Lighting = new float[18];
    public byte[] Heights = [];
    public TextureData? Atlas, WaterTexture;
    public long AtlasRevision = -1;  // grows when the core made the terrain texture (Atlas) again
    public Vector4 WaterColor = new(0.5f, 0.6f, 1, 0.5f);
    public float WaterRepeat = 32;
    public List<(byte[] Vertices, byte[] Indices)> Terrain = [];
    /// Each chunk's passability overlay: uint32 triangles into its Vertices of the cells whose stored bit is set
    /// (map_terrain.impassable_indices).
    public List<byte[]> TerrainImpassable = [];
    public List<long> TerrainIds = [];  // the map_terrain row of each chunk
    public List<long> TerrainRevisions = [];  // each chunk's revision (0: as opened)
    public long TerrainRevision = -1;  // grows when the ground changes: Heights and some chunks are new
    public List<(byte[] Vertices, byte[] Indices)> Water = [];
    public List<MapObjectItem> Objects = [];
    public List<MapLink> Links = [];
    public long ObjectsRevision = -1;
    public List<MapPolygonTrigger> PolygonTriggers = [];
    public long PolygonRevision = -1;  // grows when edits change PolygonTriggers or Water

    public bool IsEmpty => Heights.Length == 0;

    /// World x/y range of the whole height map (border included): x0 y0 x1 y1.
    public Vector4 Extent => new(-Border * 10f, -Border * 10f, (Width - 1 - Border) * 10f, (Height - 1 - Border) * 10f);

    /// Ground height at a world position (bilinear, like the core's groundHeight).
    public float GroundHeight(float x, float y)
    {
        if (Width <= 1 || Height <= 1 || Heights.Length < Width * Height) return 0;
        float fx = Math.Clamp(x / 10 + Border, 0, Width - 1);
        float fy = Math.Clamp(y / 10 + Border, 0, Height - 1);
        int x0 = Math.Min((int)fx, Width - 2), y0 = Math.Min((int)fy, Height - 2);
        float tx = fx - x0, ty = fy - y0;
        float At(int i, int j) => Heights[j * Width + i] * 0.625f;
        float south = At(x0, y0) * (1 - tx) + At(x0 + 1, y0) * tx;
        float north = At(x0, y0 + 1) * (1 - tx) + At(x0 + 1, y0 + 1) * tx;
        return south * (1 - ty) + north * ty;
    }
}

/// The preview's model with its pose (model_* tables).
public sealed class PreviewModel
{
    public string Name = "";
    public long Revision = -1;
    public int BoneCount;
    public string Animation = "";
    public int FrameCount = 1;
    public int FrameRate = 30;
    public byte[] Pose = [];
    public byte[] Visible = [];
    public Vector3 BoundsMin = new(-1), BoundsMax = new(1);
    public List<PreviewPart> Parts = [];
    public Dictionary<string, TextureData> Textures = [];
    public string GeometryKey = "";

    public PreviewModel WithPoseOf(PreviewModel geometry)
    {
        Parts = geometry.Parts;
        Textures = geometry.Textures;
        GeometryKey = geometry.GeometryKey;
        return this;
    }
}

public sealed record PreviewPart(string Mesh, string Texture, int Bone, bool Skinned, bool Hidden, int Blend,
                                 int HouseColor, byte[] Vertices, byte[] Indices);

/// The client's read-only connection to the core's store.
public sealed partial class StoreReader : IDisposable
{
    private readonly SqliteConnection connection;

    public StoreReader(string path)
    {
        connection = new SqliteConnection(new SqliteConnectionStringBuilder
        {
            DataSource = path, Mode = SqliteOpenMode.ReadOnly, Pooling = false
        }.ToString());
        connection.Open();
    }

    public void Dispose() => connection.Dispose();

    private void Rows(string sql, Action<SqliteDataReader> read)
    {
        using var command = connection.CreateCommand();
        command.CommandText = sql;
        try
        {
            using var reader = command.ExecuteReader();
            while (reader.Read()) read(reader);
        }
        catch (SqliteException)
        {
            // The core is between transactions or has not made the table yet: next tick.
        }
    }

    private static string Text(SqliteDataReader r, int i) => r.IsDBNull(i) ? "" : r.GetString(i);
    private static byte[] Blob(SqliteDataReader r, int i) => r.IsDBNull(i) ? [] : (byte[])r.GetValue(i);
    private static float F(SqliteDataReader r, int i) => (float)r.GetDouble(i);
    private static uint Rgb(SqliteDataReader r, int i) => unchecked((uint)r.GetInt32(i));

    public CoreStatus? Status()
    {
        CoreStatus? result = null;
        Rows("""
             SELECT state, message, game_dir, object_count, revision, map_list_revision, objects_revision, texture_swatch_revision,
                    end_maps_note
             FROM status WHERE id = 1
             """,
             r => result = new CoreStatus(Text(r, 0), Text(r, 1), Text(r, 2), r.GetInt64(3), r.GetInt64(4), r.GetInt64(5),
                                          r.GetInt64(6), r.GetInt64(7), Text(r, 8)));
        return result;
    }

    public List<ObjectItem> Objects()
    {
        var result = new List<ObjectItem>();
        Rows("""
             SELECT id, name, definition, parent, side, editor_sorting, buildable, model, muzzle_flashes,
                    hidden_sub_objects, kind_of, source_file, line, layer, display_text, command_set, build_cost,
                    build_time, scale, tint_r, tint_g, tint_b, max_health, armor, map_changed, changed_slots, weapon_primary,
                    weapon_secondary, weapon_tertiary, damage_primary, damage_secondary, damage_tertiary
             FROM objects ORDER BY name COLLATE NOCASE
             """,
             r => result.Add(new ObjectItem(r.GetInt64(0), Text(r, 1), Text(r, 2), Text(r, 3), Text(r, 4), Text(r, 5),
                                            Text(r, 6), Text(r, 7), Text(r, 8), Text(r, 9), Text(r, 10), Text(r, 11),
                                            r.GetInt32(12), Text(r, 13), Text(r, 14), Text(r, 15), r.GetInt32(16),
                                            r.GetDouble(17), F(r, 18), new Vector3(F(r, 19), F(r, 20), F(r, 21)),
                                            r.GetDouble(22), Text(r, 23), Text(r, 24), Text(r, 25),
                                            Text(r, 26), Text(r, 27), Text(r, 28), r.GetDouble(29), r.GetDouble(30), r.GetDouble(31))));
        return result;
    }

    /// The objects and everything the open map's layer changes with them.
    public ObjectsData ObjectsData()
    {
        var sets = new Dictionary<string, string[]>();
        Rows("SELECT set_name, slot, button FROM command_sets", r =>
        {
            var name = Text(r, 0);
            if (!sets.TryGetValue(name, out var slots)) sets[name] = slots = new string[18];
            var slot = r.GetInt32(1);
            if (slot >= 1 && slot <= 18) slots[slot - 1] = Text(r, 2);
        });
        var buttons = new Dictionary<string, CommandButtonItem>();
        Rows("SELECT name, command, object, weapon_slot, special_power, text_label, text, image, layer FROM command_buttons",
             r => buttons[Text(r, 0)] = new CommandButtonItem(Text(r, 0), Text(r, 1), Text(r, 2), Text(r, 3), Text(r, 4),
                                                              Text(r, 5), Text(r, 6), Text(r, 7), Text(r, 8)));
        var armors = new List<string>();
        Rows("SELECT name FROM armors ORDER BY name", r => armors.Add(Text(r, 0)));
        var layer = LayerState.Empty;
        Rows("SELECT object_count, error_count, warning_count, edited, ini_text, strings_text, message FROM layer WHERE id = 1",
             r => layer = new LayerState(r.GetInt32(0), r.GetInt32(1), r.GetInt32(2), r.GetInt32(3) != 0, Text(r, 4), Text(r, 5),
                                         Text(r, 6)));
        var weapons = new List<LayerWeapon>();
        Rows("SELECT object, slot, weapon, damage, has_damage, map_weapon FROM layer_weapons ORDER BY id",
             r => weapons.Add(new LayerWeapon(Text(r, 0), Text(r, 1), Text(r, 2), r.GetDouble(3), r.GetInt32(4) != 0,
                                              r.GetInt32(5) != 0)));
        var notes = new List<LayerNote>();
        Rows("SELECT object, level, text FROM layer_notes ORDER BY id", r => notes.Add(new LayerNote(Text(r, 0), Text(r, 1), Text(r, 2))));
        return new ObjectsData(Objects(), sets, buttons, armors, layer, weapons, notes);
    }

    public List<string> Warnings()
    {
        var result = new List<string>();
        Rows("SELECT text FROM warnings ORDER BY id", r => result.Add(Text(r, 0)));
        return result;
    }

    public (string Name, string State, string Message, long Revision)? ModelHeader()
    {
        (string, string, string, long)? result = null;
        Rows("SELECT name, state, message, revision FROM model WHERE id = 1",
             r => result = (Text(r, 0), Text(r, 1), Text(r, 2), r.GetInt64(3)));
        return result;
    }

    /// The model with its pose; parts and textures only when `withGeometry`.
    public PreviewModel PreviewModel(bool withGeometry, PreviewModel previous)
    {
        var model = new PreviewModel().WithPoseOf(previous);
        Rows("""
             SELECT name, revision, bone_count, animation, frame_count, frame_rate, pose, visible,
                    min_x, min_y, min_z, max_x, max_y, max_z FROM model WHERE id = 1
             """, r =>
        {
            model.Name = Text(r, 0);
            model.Revision = r.GetInt64(1);
            model.BoneCount = r.GetInt32(2);
            model.Animation = Text(r, 3);
            model.FrameCount = Math.Max(r.GetInt32(4), 1);
            model.FrameRate = r.GetInt32(5);
            model.Pose = Blob(r, 6);
            model.Visible = Blob(r, 7);
            model.BoundsMin = new Vector3(F(r, 8), F(r, 9), F(r, 10));
            model.BoundsMax = new Vector3(F(r, 11), F(r, 12), F(r, 13));
        });
        if (!withGeometry) return model;
        model.Parts = [];
        Rows("SELECT mesh, texture, bone, skinned, hidden, blend, house_color, vertices, indices FROM model_parts ORDER BY id",
             r => model.Parts.Add(new PreviewPart(Text(r, 0), Text(r, 1), r.GetInt32(2), r.GetInt32(3) != 0,
                                                  r.GetInt32(4) != 0, r.GetInt32(5), r.GetInt32(6), Blob(r, 7), Blob(r, 8))));
        model.Textures = [];
        Rows("SELECT name, width, height, rgba FROM model_textures",
             r => model.Textures[Text(r, 0)] = new TextureData(r.GetInt32(1), r.GetInt32(2), Blob(r, 3)));
        model.GeometryKey = $"{model.Name}#{model.Revision}";
        return model;
    }

    public List<string> AnimationNames()
    {
        var result = new List<string>();
        Rows("SELECT name FROM model_animations ORDER BY name", r => result.Add(Text(r, 0)));
        return result;
    }

    public List<MapListItem> Maps()
    {
        var result = new List<MapListItem>();
        Rows("SELECT id, path, name, source FROM maps ORDER BY name COLLATE NOCASE",
             r => result.Add(new MapListItem(r.GetInt64(0), Text(r, 1), Text(r, 2), Text(r, 3))));
        return result;
    }

    public MapHeader? MapHeader()
    {
        MapHeader? result = null;
        Rows("""
             SELECT path, name, state, message, revision, model_revision, models_loaded, model_count,
                    object_revision, undo_count, redo_count, edited, last_object, edit_message, saved_path, progress,
                    polygon_revision, terrain_revision, atlas_revision, save_name
             FROM map WHERE id = 1
             """,
             r => result = new MapHeader(Text(r, 0), Text(r, 1), Text(r, 2), Text(r, 3), r.GetDouble(15), r.GetInt64(4), r.GetInt64(5),
                                         r.GetInt32(6), r.GetInt32(7),
                                         new MapEditState(r.GetInt64(8), r.GetInt32(9), r.GetInt32(10), r.GetInt32(11) != 0,
                                                          r.GetInt64(12), Text(r, 13), Text(r, 14), r.GetInt64(16),
                                                          r.GetInt64(17), r.GetInt64(18), Text(r, 19))));
        return result;
    }

    public string SaveConflict()
    {
        var result = "";
        Rows("SELECT save_conflict FROM map WHERE id = 1", r => result = Text(r, 0));
        return result;
    }

    public List<MapPlayer> MapPlayers()
    {
        var result = new List<MapPlayer>();
        Rows("SELECT name, display_name, team, color, neutral, start FROM map_players ORDER BY neutral DESC, id",
             r => result.Add(new MapPlayer(Text(r, 0), Text(r, 1), Text(r, 2), Rgb(r, 3), r.GetInt32(4) != 0, r.GetInt32(5))));
        return result;
    }

    /// The open map without its models.
    public MapScene MapScene()
    {
        var scene = new MapScene();
        Rows("""
             SELECT path, revision, name, width, height, border, playable_x0, playable_y0, playable_x1, playable_y1,
                    lighting, heights, water_r, water_g, water_b, water_a, water_repeat, terrain_revision, atlas_revision
             FROM map WHERE id = 1
             """, r =>
        {
            scene.Key = $"{Text(r, 0)}#{r.GetInt64(1)}";
            scene.Name = Text(r, 2);
            scene.Width = r.GetInt32(3);
            scene.Height = r.GetInt32(4);
            scene.Border = r.GetInt32(5);
            scene.Playable = new Vector4(F(r, 6), F(r, 7), F(r, 8), F(r, 9));
            var lighting = Blob(r, 10);
            scene.Lighting = new float[lighting.Length / 4];
            Buffer.BlockCopy(lighting, 0, scene.Lighting, 0, scene.Lighting.Length * 4);
            scene.Heights = Blob(r, 11);
            scene.WaterColor = new Vector4(F(r, 12), F(r, 13), F(r, 14), F(r, 15));
            scene.WaterRepeat = F(r, 16);
            scene.TerrainRevision = r.GetInt64(17);
            scene.AtlasRevision = r.GetInt64(18);
        });
        Rows("SELECT name, width, height, rgba FROM map_textures", r =>
        {
            var texture = new TextureData(r.GetInt32(1), r.GetInt32(2), Blob(r, 3));
            switch (Text(r, 0))
            {
                case "terrain": scene.Atlas = texture; break;
                case "water": scene.WaterTexture = texture; break;
            }
        });
        Rows("SELECT vertices, indices, id, revision, impassable_indices FROM map_terrain ORDER BY id", r =>
        {
            scene.Terrain.Add((Blob(r, 0), Blob(r, 1)));
            scene.TerrainImpassable.Add(Blob(r, 4));
            scene.TerrainIds.Add(r.GetInt64(2));
            scene.TerrainRevisions.Add(r.GetInt64(3));
        });
        Rows("SELECT vertices, indices FROM map_water ORDER BY id", r => scene.Water.Add((Blob(r, 0), Blob(r, 1))));
        scene.Objects = MapObjects();
        scene.Links = MapLinks();
        scene.PolygonTriggers = MapPolygonTriggers();
        return scene;
    }

    /// The ground after an edit: the heights and the terrain chunks built again after `revision` (with their
    /// passability overlay: a passability edit builds the chunks it touched again too).
    public (byte[] Heights, List<(long Id, byte[] Vertices, byte[] Indices, long Revision, byte[] Impassable)> Chunks) TerrainChanges(long revision)
    {
        var heights = Array.Empty<byte>();
        Rows("SELECT heights FROM map WHERE id = 1", r => heights = Blob(r, 0));
        var chunks = new List<(long, byte[], byte[], long, byte[])>();
        Rows($"SELECT id, vertices, indices, revision, impassable_indices FROM map_terrain WHERE revision > {revision} ORDER BY id",
             r => chunks.Add((r.GetInt64(0), Blob(r, 1), Blob(r, 2), r.GetInt64(3), Blob(r, 4))));
        return (heights, chunks);
    }

    /// The terrain texture (map_textures "terrain"), after the core made it again.
    public TextureData? TerrainAtlas()
    {
        TextureData? result = null;
        Rows("SELECT width, height, rgba FROM map_textures WHERE name = 'terrain'",
             r => result = new TextureData(r.GetInt32(0), r.GetInt32(1), Blob(r, 2)));
        return result;
    }

    public List<MapObjectItem> MapObjects()
    {
        var result = new List<MapObjectItem>();
        Rows("""
             SELECT id, template_name, kind, x, y, z, angle, flags, model_id, owner, color, height, start, scale, tint_r,
                    tint_g, tint_b, side, hidden FROM map_objects ORDER BY id
             """,
             r => result.Add(new MapObjectItem(r.GetInt64(0), Text(r, 1), Text(r, 2), new Vector3(F(r, 3), F(r, 4), F(r, 5)),
                                               F(r, 11), F(r, 6), r.GetInt32(7), r.GetInt64(8), Text(r, 9), Rgb(r, 10),
                                               r.GetInt32(12), F(r, 13), new Vector3(F(r, 14), F(r, 15), F(r, 16)),
                                               Text(r, 17), r.GetInt32(18) != 0)));
        return result;
    }

    public List<MapLink> MapLinks()
    {
        var result = new List<MapLink>();
        Rows("SELECT kind, from_id, to_id FROM map_links ORDER BY id",
             r => result.Add(new MapLink(Text(r, 0), r.GetInt64(1), r.GetInt64(2))));
        return result;
    }

    public (MapEditorState State, MapGesture Gesture)? MapEditor()
    {
        (MapEditorState, MapGesture)? result = null;
        Rows("""
             SELECT tool, template_name, road_type, team, angle, picker, pending, pending_x, pending_y, road_start, road_x,
                    road_y, gesture, drag_dx, drag_dy, note, note_kind, note_serial, selection_revision, selection_count,
                    clipboard_count, revision, brush_shape, brush_width, brush_feather, height_strength, height_target,
                    smooth_rate, smooth_radius, ramp_width, ramp_active, ramp_x0, ramp_y0, ramp_x1, ramp_y1, texture,
                    passability_mode, passability_shown, passability_visible, side_shown
             FROM map_editor WHERE id = 1
             """, r =>
        {
            Vector2? Point(int flag, int x) => r.GetInt32(flag) != 0 ? new Vector2(F(r, x), F(r, x + 1)) : null;
            var ramp = r.GetInt32(30) != 0;
            var heights = new HeightToolSettings(Text(r, 22), r.GetDouble(23), r.GetDouble(24), r.GetDouble(25), r.GetDouble(26),
                                                 r.GetInt32(27), r.GetInt32(28), r.GetDouble(29),
                                                 ramp ? new Vector2(F(r, 31), F(r, 32)) : null,
                                                 ramp ? new Vector2(F(r, 33), F(r, 34)) : null);
            var state = new MapEditorState(Text(r, 0), Text(r, 1), Text(r, 2), Text(r, 3), r.GetDouble(4), r.GetInt32(5) != 0,
                                           Point(6, 7), Point(9, 10), Text(r, 15), Text(r, 16), r.GetInt64(17),
                                           r.GetInt64(18), r.GetInt32(19), r.GetInt32(20), r.GetInt64(21), heights, Text(r, 35),
                                           Text(r, 36), r.GetInt32(37) != 0, r.GetInt32(38) != 0, Text(r, 39));
            result = (state, new MapGesture(Text(r, 12), new Vector2(F(r, 13), F(r, 14))));
        });
        return result;
    }

    public List<long> MapSelection()
    {
        var result = new List<long>();
        Rows("SELECT object_id FROM map_selection ORDER BY id", r => result.Add(r.GetInt64(0)));
        return result;
    }

    public List<RoadTypeItem> RoadTypes()
    {
        var result = new List<RoadTypeItem>();
        Rows("SELECT name, bridge FROM road_types ORDER BY id", r => result.Add(new RoadTypeItem(Text(r, 0), r.GetInt32(1) != 0)));
        return result;
    }

    /// Models loaded since `afterId` (ready or failed, not pending), with their parts.
    public List<MapModelData> MapModels(long afterId)
    {
        var result = new List<MapModelData>();
        Rows($"""
              SELECT id, name, state, message, min_x, min_y, min_z, max_x, max_y, max_z FROM map_models
              WHERE id > {afterId} AND state <> 'pending' ORDER BY id
              """,
             r => result.Add(new MapModelData(r.GetInt64(0), Text(r, 1), Text(r, 2) == "ready", Text(r, 3),
                                              new Vector3(F(r, 4), F(r, 5), F(r, 6)), new Vector3(F(r, 7), F(r, 8), F(r, 9)), [])));
        if (result.Count == 0) return result;
        var byId = result.ToDictionary(m => m.Id);
        Rows($"""
              SELECT model_id, texture, blend, house_color, two_sided, vertices, indices FROM map_model_parts
              WHERE model_id BETWEEN {result[0].Id} AND {result[^1].Id} ORDER BY id
              """, r =>
        {
            if (byId.TryGetValue(r.GetInt64(0), out var model))
                model.Parts.Add(new MapModelPart(Text(r, 1), r.GetInt32(2), r.GetInt32(3), r.GetInt32(4) != 0, Blob(r, 5), Blob(r, 6)));
        });
        return result;
    }

    /// Model textures with ids above `afterId`: the last id and the textures by name.
    public (long Last, Dictionary<string, TextureData> Textures) MapModelTextures(long afterId)
    {
        long last = afterId;
        var result = new Dictionary<string, TextureData>();
        Rows($"SELECT id, name, width, height, rgba FROM map_model_textures WHERE id > {afterId} ORDER BY id", r =>
        {
            last = r.GetInt64(0);
            result[Text(r, 1)] = new TextureData(r.GetInt32(2), r.GetInt32(3), Blob(r, 4));
        });
        return (last, result);
    }

    public List<MapObjectProperty> MapObjectProperties(long objectId)
    {
        var result = new List<MapObjectProperty>();
        Rows($"SELECT key, type, value FROM map_object_properties WHERE object_id = {objectId} ORDER BY id",
             r => result.Add(new MapObjectProperty(Text(r, 0), Text(r, 1), Text(r, 2))));
        return result;
    }

    public List<string> MapWarnings()
    {
        var result = new List<string>();
        Rows("SELECT text FROM map_warnings ORDER BY id", r => result.Add(Text(r, 0)));
        return result;
    }

    public PlayState? Play()
    {
        PlayState? result = null;
        Rows("""
             SELECT app, app_resolved, faction, ai_count, ai_difficulty, start_position, color, state, message, map_path,
                    command, log_path, pid, exit_code, runs, revision FROM play WHERE id = 1
             """,
             r => result = new PlayState(Text(r, 0), Text(r, 1), Text(r, 2), r.GetInt32(3), Text(r, 4), r.GetInt32(5),
                                         Text(r, 6), Text(r, 7), Text(r, 8), Text(r, 9), Text(r, 10), Text(r, 11),
                                         r.GetInt64(12), r.GetInt32(13), r.GetInt64(14), r.GetInt64(15)));
        return result;
    }

    public List<FactionItem> Factions()
    {
        var result = new List<FactionItem>();
        Rows("SELECT name, side FROM factions ORDER BY id", r => result.Add(new FactionItem(Text(r, 0), Text(r, 1))));
        return result;
    }

    public NewMapDefaults NewMapDefaults()
    {
        var result = EndEditor.Core.NewMapDefaults.None;
        Rows("""
             SELECT width, height, border, base_height, texture, start_positions, water_height, sides, largest_side, size_presets
             FROM new_map WHERE id = 1
             """,
             r => result = new NewMapDefaults(r.GetInt32(0), r.GetInt32(1), r.GetInt32(2), r.GetDouble(3), Text(r, 4), r.GetInt32(5),
                                              r.GetInt32(6), r.GetInt32(7), r.GetInt32(8),
                                              Text(r, 9).Split(',', StringSplitOptions.RemoveEmptyEntries).Select(int.Parse).ToList()));
        return result;
    }

    public List<TerrainTextureItem> TerrainTextures()
    {
        var result = new List<TerrainTextureItem>();
        Rows("""
             SELECT name, texture, terrain_class, restrict_construction, available, blend_edges, tiles, color, thumbnail, help
             FROM terrain_textures ORDER BY id
             """,
             r => result.Add(new TerrainTextureItem(Text(r, 0), Text(r, 1), Text(r, 2), r.GetInt32(3) != 0, r.GetInt32(4) != 0,
                                                    r.GetInt32(5) != 0, r.GetInt32(6), r.GetInt32(7), Blob(r, 8), Text(r, 9))));
        return result;
    }

    public List<PlayerColorItem> PlayerColors()
    {
        var result = new List<PlayerColorItem>();
        Rows("SELECT idx, name, rgb FROM player_colors ORDER BY idx, id",
             r => result.Add(new PlayerColorItem(r.GetInt32(0), Text(r, 1), Rgb(r, 2))));
        return result;
    }
}
