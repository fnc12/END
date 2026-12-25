using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Numerics;
using System.Windows.Threading;
using EndEditor.Core;

namespace EndEditor;

/// What changed in the last store read; views refresh only what they show.
[Flags]
public enum Changes
{
    None = 0,
    Status = 1 << 0,
    Objects = 1 << 1,
    Maps = 1 << 2,
    Map = 1 << 3,  // another map (or none): scene, players, warnings
    MapObjects = 1 << 4,  // edits: objects, links
    MapModels = 1 << 5,
    MapEdit = 1 << 6,  // undo/redo counts, edited, saved path, map state
    Editor = 1 << 7,  // map_editor: tool, note, picker...
    Selection = 1 << 8,
    Gesture = 1 << 9,
    Play = 1 << 10,
    Preview = 1 << 11,
    SaveConflict = 1 << 12,
    Layer = 1 << 13,  // the open map's own objects: command sets, buttons, weapons, notes, map.ini
    Triggers = 1 << 14,  // the open map's END triggers (map_trigger_*)
    Polygons = 1 << 15,  // the polygon triggers, the layer, the selected one, the points being drawn
    Properties = 1 << 16,  // the open map's properties and strings (map_properties, map_world_info, map_strings)
    Terrain = 1 << 17,  // the ground: the heights and the terrain chunks built again (and the terrain texture)
    Textures = 1 << 18,  // the texture palette (terrain_textures: its swatches were written)
}

/// The client's view of the store, read each tick (100 ms) and after each command. The core
/// decides everything; this only sends commands and keeps what the store says.
public sealed class EditorModel
{
    public CoreStatus Status = CoreStatus.Initial;
    public List<ObjectItem> Objects = [];
    /// Every command set's 18 slots (button names, null empty), the buttons by name, Armor.ini's
    /// armors, and the open map's layer: its row, its objects' weapons and its notes.
    public Dictionary<string, string[]> CommandSets = [];
    public Dictionary<string, CommandButtonItem> Buttons = [];
    public List<string> Armors = [];
    public LayerState Layer = LayerState.Empty;
    public List<LayerWeapon> LayerWeapons = [];
    public List<LayerNote> LayerNotes = [];
    public List<string> Warnings = [];
    public string? CoreError;

    public PreviewModel Preview = new();
    public List<string> Animations = [];
    public string ModelState = "idle";
    public string ModelMessage = "";
    private string modelRequest = "";

    public List<MapListItem> Maps = [];
    public MapScene MapScene = new();
    public List<MapModelData> MapModels = [];
    public Dictionary<string, TextureData> MapModelTextures = [];
    public string MapState = "idle";
    public string MapMessage = "";
    /// How far the map being opened is (0..1, MapMessage says what the core writes), and its name.
    public double MapProgress;
    public string MapLoadingName = "";
    public List<string> MapWarnings = [];
    public int MapModelsLoaded, MapModelCount;
    public MapEditState MapEdit = MapEditState.Initial;
    public List<MapPlayer> MapPlayers = [];
    /// The open map's scripts (the tree; a script's lines are read when it is shown).
    public MapScripts MapScripts = new();
    /// The open map's END triggers (Views/TriggersPanel.cs).
    public MapTriggers MapTriggers = new();
    public List<RoadTypeItem> RoadTypes = [];
    public MapEditorState MapEditor = MapEditorState.Initial;
    /// The height tool chosen last: what the Heights tool picks again.
    public string LastHeightTool = "raise";
    /// The texture tool chosen last: what the Textures tool picks again.
    public string LastTextureTool = "paint";
    public List<long> MapSelection = [];
    public MapGesture MapGesture = MapGesture.None;
    /// The polygon trigger layer, the selected one and the points being drawn (map_editor,
    /// map_polygon_draft); the "?" help of their terms.
    public PolygonTriggerEditorState PolygonTriggerEditor = PolygonTriggerEditorState.Initial;
    public Dictionary<string, PolygonTriggerTerm> PolygonTriggerTerms = [];
    /// The open map's name in the map list, WorldInfo and map.str (Views/MapPropertiesDialog.cs), and the
    /// "?" help of the terms it and the triggers' run order show (editor_terms).
    public MapPropertiesData MapProperties = new();
    public Dictionary<string, EditorTerm> EditorTerms = [];
    /// The ground point under the cursor while it is over the map: where Ctrl+V pastes.
    public Vector2? CursorGround;
    public PlayState Play = PlayState.Initial;
    public List<FactionItem> Factions = [];

    /// The sides the side pickers offer: the game's playable factions' sides, then the other sides the map's
    /// objects are for (objectForSide), each once.
    public List<string> SideChoices()
    {
        var sides = new List<string>();
        foreach (var side in Factions.Select(f => f.Side).Concat(MapScene.Objects.Select(o => o.Side)))
            if (side.Length > 0 && !sides.Contains(side)) sides.Add(side);
        return sides;
    }
    /// File > New Map… (Views/NewMapDialog.cs): what it starts with and the textures it offers; the texture
    /// tools' palette (Views/TexturePalette.cs).
    public NewMapDefaults NewMapDefaults = NewMapDefaults.None;
    public List<TerrainTextureItem> TerrainTextures = [];
    /// The open map's use of the engine's terrain texture and the textures it could not take now.
    public TextureUsage TextureUsage = EndEditor.Core.TextureUsage.None;
    public List<PlayerColorItem> PlayerColors = [];
    public string SaveConflict = "";

    /// The map path of the last map.open until the store shows that map: changes of the map before
    /// it (a load it superseded) are not shown.
    private string? mapRequest;
    /// The core and the store reads behind the UI, on their own thread.
    private readonly CoreQueue? core;
    private readonly bool background;
    private readonly Dispatcher dispatcher = Dispatcher.CurrentDispatcher;
    /// For reads on demand (the inspector's properties); the core's thread has its own connection.
    private readonly StoreReader? reader;
    private readonly DispatcherTimer timer;
    public readonly Settings Settings = Settings.Load();

    /// Raised on the UI thread after a read that changed something.
    public event Action<Changes>? Changed;

    /// `background` false: the core runs on the caller's thread (the headless --map-snapshot).
    public EditorModel(string? dbPath = null, bool background = true)
    {
        this.background = background;
        dbPath ??= DefaultDbPath();
        Directory.CreateDirectory(Path.GetDirectoryName(dbPath)!);
        if (!Native.Initialize(dbPath))
        {
            CoreError = $"The editor core could not open {dbPath}";
        }
        else
        {
            reader = new StoreReader(Native.DbPath);
            core = new CoreQueue(new StoreReader(Native.DbPath), changes =>
            {
                if (background) dispatcher.BeginInvoke(() => Apply(changes));
                else Apply(changes);
            }, e => dispatcher.BeginInvoke(() => System.Runtime.ExceptionServices.ExceptionDispatchInfo.Throw(e)), background);
        }
        timer = new DispatcherTimer(TimeSpan.FromMilliseconds(100), DispatcherPriority.Background, (_, _) => core?.Poll(),
                                    Dispatcher.CurrentDispatcher);
        core?.StartAgentTicks();
    }

    public static string DefaultDbPath() =>
        Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "END Editor", "editor.sqlite");

    /// Opens the game folder (the one given, else the last one or the one found) and starts the ticks; false when
    /// there was no folder to open (a first start without the game found: the window asks for it).
    public bool Start(string? gameDir = null, string? baseDir = null)
    {
        timer.Start();
        gameDir ??= GameFolders.InitialGameDir(Settings);
        if (gameDir == null) return false;
        OpenGame(gameDir, baseDir);
        return true;
    }

    public void Shutdown()
    {
        timer.Stop();
        core?.Dispose();  // after what was sent
        reader?.Dispose();
        Native.Shutdown();
    }

    // MARK: Commands

    /// Sends a command to the core on its thread; what it changes shows once the core ran it (right
    /// after, unless the core is in the middle of a slice of work), `done` gets the core's answer then
    /// on the UI thread. A refused command leaves its note in the store too.
    public void Send(string command, Action<string>? done = null)
    {
        if (core == null) return;
        if (done == null)
        {
            core.Send(command);
        }
        else if (background)
        {
            core.Send(command, result => dispatcher.BeginInvoke(() => done(result)));
        }
        else
        {
            core.Send(command, done);
        }
    }

    /// Runs the core's queued work to its end and takes what it changed (headless use).
    public void Drain() => core?.Drain();

    public static string Number(float value) => value.ToString("0.0000", CultureInfo.InvariantCulture);
    public static string Number(double value) => value.ToString("0.####", CultureInfo.InvariantCulture);

    public void OpenGame(string path, string? chosenBase = null)
    {
        if (chosenBase != null) Settings.BaseGameDir = chosenBase;
        Send(CommandText.Of("maps.user", GameFolders.UserMapsFolder(path)));
        // END next to the editor (the release's END\Game beside END\Editor): Play's default game and its official maps.
        Send(CommandText.Of("end.game", GameFolders.EndNextToEditor(AppContext.BaseDirectory) ?? ""));
        var command = CommandText.Of("game.open", path);
        var baseDir = GameFolders.BaseGameDir(path, Settings.BaseGameDir);
        if (baseDir != null && !string.Equals(baseDir, path, StringComparison.OrdinalIgnoreCase)) command = CommandText.Of("game.open", path, baseDir);
        Send(command, result =>
        {
            if (result.Length == 0)
            {
                Settings.LastGameDir = path;
                Settings.Save();
            }
            else
            {
                CoreError = $"game.open: {result}";
                Changed?.Invoke(Changes.Status);
            }
        });
    }

    public void ShowModel(ObjectItem? item)
    {
        var name = item?.Model ?? "";
        // The model plus what the object's Draw module hides when idle (muzzle flashes...).
        var request = string.Join('\t', name, item?.MuzzleFlashes ?? "", item?.HiddenSubObjects ?? "");
        if (request == modelRequest) return;
        modelRequest = request;
        if (name.Length == 0)
        {
            ModelState = "error";
            ModelMessage = "This object has no model";
            Preview = new PreviewModel();
            Animations = [];
            Changed?.Invoke(Changes.Preview);
            return;
        }
        // Shown at once; the store says "loading" too once the core's thread gets to the command.
        ModelState = "loading";
        ModelMessage = name;
        Changed?.Invoke(Changes.Preview);
        Send(CommandText.Of("model.open", name, item?.MuzzleFlashes ?? "", item?.HiddenSubObjects ?? ""), result =>
        {
            if (result.Length == 0 || modelRequest != request) return;
            ModelState = "error";
            ModelMessage = result;
            Changed?.Invoke(Changes.Preview);
        });
    }

    public void PlayAnimation(string name) => Send(CommandText.Of("model.animation", name));

    /// The New Map dialog's Create: map.new (the numbers as typed; the core checks them and says why not).
    /// The map is shown when the core has made, saved and opened it.
    public void CreateMap(string name, string width, string height, string border, string baseHeight, string texture,
                          int startPositions, bool replace)
    {
        var path = Path.Combine(UserMapsFolder, name, name + ".endmap");
        mapRequest = path;
        MapLoadingName = name;
        var arguments = new List<string> { name, width, height, border, baseHeight, texture, startPositions.ToString() };
        if (replace) arguments.Add("replace");
        Send(CommandText.Of("map.new", arguments.ToArray()), result =>
        {
            if (result.Length == 0 || mapRequest != path) return;
            mapRequest = null;  // refused at once (the note says why)
        });
    }

    public void OpenMap(string path)
    {
        mapRequest = path;
        MapLoadingName = Path.GetFileNameWithoutExtension(path);
        MapState = "loading";
        MapMessage = "Reading the map";
        MapProgress = 0;
        Changed?.Invoke(Changes.Map | Changes.MapEdit);
        Send(CommandText.Of("map.open", path), result =>
        {
            if (result.Length == 0 || mapRequest != path) return;
            mapRequest = null;
            MapState = "error";
            MapMessage = $"map.open: {result}";
            Changed?.Invoke(Changes.Map | Changes.MapEdit);
        });
    }

    public List<MapObjectProperty> MapObjectProperties(long id) => reader?.MapObjectProperties(id) ?? [];
    /// A script's or group's lines and hints, read when it is shown.
    public ScriptDetail ScriptDetail(long id) => reader?.ScriptDetail(id) ?? new ScriptDetail();

    public bool CanEditMap => MapState == "ready";

    public string UserMapsFolder => GameFolders.UserMapsFolder(Status.GameDir);

    public void Copy() => Send("edit.copy");
    public void Paste() =>
        Send("edit.paste\t" + (CursorGround is { } g ? Number(g.X) + "\t" + Number(g.Y) : "\t"));
    public void Duplicate() => Send("edit.duplicate");
    public void SelectAll() => Send("edit.select_all");
    public void Undo() => Send("map.undo");
    public void Redo() => Send("map.redo");
    public void PlayMap() => Send("map.play");
    public void StopGame() => Send("play.stop");
    public void SaveMap(string file) => Send(CommandText.Of("map.save", file));

    /// The name Save As offers: the core's (a new one for END's official maps, they open read only), else the map's.
    public string SaveMapName => MapEdit.SaveName.Length > 0 ? MapEdit.SaveName
                                 : MapScene.Name.Length == 0 ? "New Map" : MapScene.Name;

    // MARK: The open map's own objects (mapobj.*)

    /// The command set's 18 slots of an object as the open map has them (null: empty).
    public string?[] Slots(ObjectItem item) =>
        item.CommandSet.Length > 0 && CommandSets.TryGetValue(item.CommandSet, out var slots) ? slots : new string?[18];

    public CommandButtonItem? Button(string? name) => name != null && Buttons.TryGetValue(name, out var button) ? button : null;

    // MARK: Store changes

    /// Takes what the core's thread read from the store (on the UI thread) and tells the views.
    private void Apply(StoreChanges c)
    {
        var changes = Changes.None;
        if (c.Status is { } status)
        {
            Status = status;
            mapRequest = null;  // game.open closed the map
            changes |= Changes.Status;
        }
        if (c.Objects is { } data)
        {
            Objects = data.Objects;
            CommandSets = data.CommandSets;
            Buttons = data.Buttons;
            Armors = data.Armors;
            Layer = data.Layer;
            LayerWeapons = data.Weapons;
            LayerNotes = data.Notes;
            changes |= Changes.Objects | Changes.Layer;
        }
        if (c.Game is { } game)
        {
            Warnings = game.Warnings;
            Maps = game.Maps;
            RoadTypes = game.RoadTypes;
            Factions = game.Factions;
            PlayerColors = game.PlayerColors;
            NewMapDefaults = game.NewMapDefaults;
            TerrainTextures = game.TerrainTextures;
            changes |= Changes.Textures;
            // The "?" help the New Map dialog shows before any map is open.
            EditorTerms = game.EditorTerms;
            modelRequest = "";
            Preview = new PreviewModel();
            Animations = [];
            changes |= Changes.Objects | Changes.Maps | Changes.Preview | Changes.Play;
        }
        if (c.TerrainTextures is { } textures)
        {
            TerrainTextures = textures;
            changes |= Changes.Textures;
        }
        if (c.Maps is { } maps)
        {
            Maps = maps;
            changes |= Changes.Maps;
        }
        ApplyMap(c, ref changes);
        if (c.Editor is { } editor)
        {
            if (editor.SaveConflict != SaveConflict)
            {
                SaveConflict = editor.SaveConflict;
                changes |= Changes.SaveConflict;
            }
            if (editor.Gesture != MapGesture)
            {
                MapGesture = editor.Gesture;
                changes |= Changes.Gesture;
            }
            if (editor.Selection is { } selection && !selection.SequenceEqual(MapSelection))
            {
                MapSelection = selection;
                changes |= Changes.Selection;
            }
            if (!editor.Polygons.Same(PolygonTriggerEditor))
            {
                PolygonTriggerEditor = editor.Polygons;
                changes |= Changes.Polygons;
            }
            var compared = editor.State with { Revision = MapEditor.Revision };
            if (compared != MapEditor) changes |= Changes.Editor;
            MapEditor = editor.State;
            if (MapEditor.HeightTool) LastHeightTool = MapEditor.Tool;
            if (MapEditor.TextureTool) LastTextureTool = MapEditor.Tool;
        }
        if (c.Play is { } play)
        {
            Play = play;
            changes |= Changes.Play;
        }
        if (c.Preview is { } model)
        {
            // A model asked for before the last one (the user clicked on): the last one's result follows.
            var requested = modelRequest.Split('\t')[0];
            if (requested.Length == 0 || model.Name == requested)
            {
                ModelState = model.State;
                ModelMessage = model.State == "loading" ? model.Name : model.Message;
                if (model.Preview != null) Preview = model.Preview;
                if (model.Animations != null) Animations = model.Animations;
                changes |= Changes.Preview;
            }
        }
        if (changes != Changes.None) Changed?.Invoke(changes);
    }

    /// Map changes: only those of the map asked for last, while one was asked for.
    private void ApplyMap(StoreChanges c, ref Changes changes)
    {
        if (mapRequest != null && c.MapPath != mapRequest) return;
        if (c.Map is { } map)
        {
            if (map.State != "loading") mapRequest = null;
            MapState = map.State;
            MapMessage = map.Message;
            MapProgress = map.Progress;
            MapModels = [];
            MapModelTextures = [];
            MapModelCount = map.ModelCount;
            MapModelsLoaded = 0;
            MapScene = map.Scene;
            MapWarnings = map.Warnings;
            MapEdit = map.Edit;
            MapPlayers = map.Players;
            MapScripts = map.Scripts;
            changes |= Changes.Map | Changes.MapObjects | Changes.MapEdit | Changes.MapModels | Changes.Polygons;
        }
        if (c.MapProgress is var (progress, message))
        {
            MapProgress = progress;
            MapMessage = message;
            changes |= Changes.MapEdit;
        }
        if (c.Triggers is { } triggers)
        {
            MapTriggers = triggers;
            changes |= Changes.Triggers;
        }
        if (c.MapEdit is { } edit)
        {
            MapEdit = edit;
            changes |= Changes.MapEdit;
        }
        if (c.MapObjectRows is { } objects)
        {
            MapScene.Objects = objects.Objects;
            MapScene.Links = objects.Links;
            MapScene.ObjectsRevision = objects.Revision;
            changes |= Changes.MapObjects;
        }
        if (c.PolygonTriggers is { } polygons)
        {
            MapScene.PolygonTriggers = polygons.PolygonTriggers;
            MapScene.Water = polygons.Water;
            MapScene.PolygonRevision = polygons.Revision;
            changes |= Changes.Polygons;
        }
        if (c.Terrain is { } terrain)
        {
            // The ground changed: the chunks built again replace theirs, the heights are the new ones.
            MapScene.Heights = terrain.Heights;
            foreach (var chunk in terrain.Chunks)
            {
                var index = MapScene.TerrainIds.IndexOf(chunk.Id);
                if (index < 0) continue;
                MapScene.Terrain[index] = (chunk.Vertices, chunk.Indices);
                if (index < MapScene.TerrainImpassable.Count) MapScene.TerrainImpassable[index] = chunk.Impassable;
                MapScene.TerrainRevisions[index] = chunk.Revision;
            }
            MapScene.TerrainRevision = terrain.Revision;
            if (terrain.Atlas != null)
            {
                // The core made the terrain texture again (the map's texture classes changed).
                MapScene.Atlas = terrain.Atlas;
                MapScene.AtlasRevision = terrain.AtlasRevision;
            }
            changes |= Changes.Terrain;
        }
        if (c.PolygonTriggerTerms is { } terms)
        {
            PolygonTriggerTerms = terms;
            changes |= Changes.Polygons;
        }
        if (c.TextureUsage is { } usage)
        {
            TextureUsage = usage;
            changes |= Changes.Textures;
        }
        if (c.MapProperties is { } properties)
        {
            MapProperties = properties;
            changes |= Changes.Properties;
        }
        if (c.EditorTerms is { } editorTerms)
        {
            EditorTerms = editorTerms;
            changes |= Changes.Properties | Changes.Triggers;
        }
        if (c.Models is { } models)
        {
            MapModelCount = models.Count;
            MapModelsLoaded = models.Loaded;
            foreach (var (name, texture) in models.Textures) MapModelTextures.TryAdd(name, texture);
            MapModels.AddRange(models.Models);
            changes |= Changes.MapModels;
        }
    }
}
