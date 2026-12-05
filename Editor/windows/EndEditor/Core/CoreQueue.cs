using System.Collections.Concurrent;
using System.Diagnostics;

namespace EndEditor.Core;

/// What a read of the store found changed since the read before (null: unchanged).
public sealed class StoreChanges
{
    public sealed record GameData(List<string> Warnings, List<MapListItem> Maps, List<RoadTypeItem> RoadTypes,
                                  List<FactionItem> Factions, List<PlayerColorItem> PlayerColors, NewMapDefaults NewMapDefaults,
                                  List<TerrainTextureItem> TerrainTextures, Dictionary<string, EditorTerm> EditorTerms);
    /// Another map row revision: another map (or none), loading, ready or failed.
    public sealed record OpenedMap(string State, string Message, double Progress, int ModelCount, MapScene Scene,
                                   List<string> Warnings, MapEditState Edit, List<MapPlayer> Players, MapScripts Scripts);
    public sealed record MapObjects(List<MapObjectItem> Objects, List<MapLink> Links, long Revision);
    /// The polygon triggers and the water areas, when an edit, undo or redo changed them.
    public sealed record PolygonTriggerRows(List<MapPolygonTrigger> PolygonTriggers, List<(byte[] Vertices, byte[] Indices)> Water,
                                            long Revision);
    /// The ground, when an edit, undo or redo changed it: the heights and the chunks built again (with their
    /// passability overlay); the terrain texture when the core made it again (the map's texture classes changed: every
    /// chunk is built again then).
    public sealed record TerrainRows(byte[] Heights, List<(long Id, byte[] Vertices, byte[] Indices, long Revision, byte[] Impassable)> Chunks,
                                     long Revision, TextureData? Atlas = null, long AtlasRevision = -1);
    /// Models loaded since the read before, with their new textures.
    public sealed record MapModels(int Count, int Loaded, Dictionary<string, TextureData> Textures, List<MapModelData> Models);
    public sealed record EditorState(MapEditorState State, MapGesture Gesture, List<long>? Selection, string SaveConflict,
                                     PolygonTriggerEditorState Polygons);
    /// The preview's model row; Preview and Animations when they changed.
    public sealed record Model(string Name, string State, string Message, PreviewModel? Preview, List<string>? Animations);

    public CoreStatus? Status;
    public GameData? Game;
    public List<MapListItem>? Maps;  // only the list changed
    /// The objects and the map's layer (with a new game, or when only status.objects_revision grew).
    public ObjectsData? Objects;
    public string MapPath = "";  // the map row's path: what the map changes below belong to
    public OpenedMap? Map;
    public (double Progress, string Message)? MapProgress;  // while it loads, without a new revision
    public MapEditState? MapEdit;
    public MapObjects? MapObjectRows;
    public PolygonTriggerRows? PolygonTriggers;
    public TerrainRows? Terrain;
    public Dictionary<string, PolygonTriggerTerm>? PolygonTriggerTerms;
    public MapModels? Models;
    public EditorState? Editor;
    public PlayState? Play;
    public Model? Preview;
    /// The open map's triggers, when their tables changed (or an Apply was answered).
    public MapTriggers? Triggers;
    /// The open map's properties and strings, when they changed; the editor's "?" terms with a map.
    public MapPropertiesData? MapProperties;
    public Dictionary<string, EditorTerm>? EditorTerms;
    /// The texture palette, when the core wrote its swatches (without a new game).
    public List<TerrainTextureItem>? TerrainTextures;
    /// The open map's use of the terrain texture, when map_texture_usage's revision changed.
    public TextureUsage? TextureUsage;

    public bool IsEmpty => Status == null && Game == null && Maps == null && Objects == null && Map == null &&
                           MapProgress == null && MapEdit == null && MapObjectRows == null && Models == null && Editor == null &&
                           Play == null && Preview == null && Triggers == null && PolygonTriggers == null &&
                           PolygonTriggerTerms == null && MapProperties == null && EditorTerms == null && Terrain == null &&
                           TerrainTextures == null && TextureUsage == null;
}

/// The core's own thread. Every call of the core's C ABI runs on it: the core is not thread safe, and
/// its work (a map written into the store a slice per update, a model read from the archives, the
/// first one with animations indexing every animation file) must not stop the UI. The store is read
/// there too, with a connection of its own, and only what changed goes to the UI thread.
/// Without a thread (`background` false, the headless --map-snapshot) everything runs at once on the
/// caller's thread.
public sealed class CoreQueue : IDisposable
{
    private readonly BlockingCollection<Action>? work;
    private readonly Thread? thread;
    /// Called on the core's thread with each read's changes (EditorModel hops to the UI thread).
    private readonly Action<StoreChanges> publish;
    // Everything below is used on the core's thread only.
    private readonly StoreReader reader;
    private bool continuing;  // an update of queued work is queued
    private readonly Stopwatch sinceRead = Stopwatch.StartNew();
    private CoreStatus status = CoreStatus.Initial;
    private long mapRevision = -1, mapModelRevision = -1, lastMapTexture, lastMapModel;
    private MapEditState mapEdit = MapEditState.Initial;
    private double mapProgress = -1;
    private (long, long) triggerMarks = (-2, -2);
    private long propertiesRevision = -2;
    private long textureUsageRevision = -2;
    private string mapProgressMessage = "";
    private long editorRevision = -1, selectionRevision = -1, playRevision = -1, modelRevision = -1;
    private bool geometryRequested;
    private PreviewModel preview = new();

    /// Store reads while work is queued: at most one per this time (each slice of loading is not
    /// worth a UI update of its own).
    private static readonly TimeSpan ReadInterval = TimeSpan.FromMilliseconds(100);

    /// `failed` gets what went wrong in the core's thread (the UI thread reports it).
    public CoreQueue(StoreReader reader, Action<StoreChanges> publish, Action<Exception> failed, bool background = true)
    {
        this.reader = reader;
        this.publish = publish;
        if (!background) return;
        work = new BlockingCollection<Action>();
        thread = new Thread(() =>
        {
            foreach (var action in work.GetConsumingEnumerable())
            {
                try
                {
                    action();
                }
                catch (Exception e)
                {
                    failed(e);
                }
            }
        }) { IsBackground = true, Name = "END Editor core" };
        thread.Start();
    }

    private void Post(Action action)
    {
        if (work == null) action();
        else work.Add(action);
    }

    /// Sends a command; `done` gets end_editor_send's result (on the core's thread: the caller hops
    /// to its own), after the store read that follows the command's work.
    public void Send(string command, Action<string>? done = null) => Post(() =>
    {
        var result = Native.Send(command);
        if (result.Length == 0 && command.StartsWith("model.open\t", StringComparison.Ordinal)) geometryRequested = true;
        if (result.Length > 0) Debug.WriteLine($"END Editor: {command.Split('\t')[0]}: {result}");
        Tick(true);
        done?.Invoke(result);
    });

    /// The client's tick (every 100 ms): the core's update and a store read, unless queued work
    /// already runs update after update.
    public void Poll() => Post(() =>
    {
        if (!continuing) Tick(false);
    });

    /// While the core's agent server is on (END_EDITOR_AGENT), the core's thread is also ticked every
    /// 20 ms by a timer of its own: the server is served inside end_editor_update(), and the UI
    /// thread's 100 ms DispatcherTimer waits while the UI is busy. An idle tick is one update (a poll
    /// of the server's sockets); work an agent queued goes on update after update like the UI's own.
    private System.Threading.Timer? agentTimer;
    private int agentTickQueued;

    public void StartAgentTicks()
    {
        if (work == null) return;  // headless: no ticks
        Post(() =>
        {
            if (Native.AgentPort() <= 0 || agentTimer != null) return;
            Debug.WriteLine($"END Editor: agent server on http://127.0.0.1:{Native.AgentPort()}");
            agentTimer = new System.Threading.Timer(_ =>
            {
                if (Interlocked.Exchange(ref agentTickQueued, 1) == 1) return;  // the last one has not run yet
                try
                {
                    Post(() =>
                    {
                        Volatile.Write(ref agentTickQueued, 0);
                        if (continuing) return;
                        Native.Update();
                        if (Native.PendingWork() > 0) Tick(false);
                    });
                }
                catch (Exception e) when (e is InvalidOperationException or ObjectDisposedException)
                {
                    // Disposed: the queue takes no more work.
                }
            }, null, 20, 20);
        });
    }

    /// Runs the queued work to its end and reads the store (headless use, without a thread).
    public void Drain() => Post(() =>
    {
        while (Native.PendingWork() > 0) Native.Update();
        Tick(true);
    });

    /// Ends the thread after what was posted; then the core can be shut down.
    public void Dispose()
    {
        agentTimer?.Dispose();
        if (work == null) return;
        work.CompleteAdding();
        thread!.Join();
        work.Dispose();
    }

    private void Tick(bool forceRead)
    {
        Native.Update();
        var more = Native.PendingWork() > 0;
        if (forceRead || !more || sinceRead.Elapsed >= ReadInterval)
        {
            sinceRead.Restart();
            var changes = Read();
            if (!changes.IsEmpty) publish(changes);
        }
        // Queued work goes on at once; commands sent meanwhile are queued between its updates.
        if (more && !continuing && work != null)
        {
            continuing = true;
            Post(() =>
            {
                continuing = false;
                Tick(false);
            });
        }
    }

    private StoreChanges Read()
    {
        var changes = new StoreChanges();
        var fresh = reader.Status();
        var objectsChanged = fresh is { } o && o.ObjectsRevision != status.ObjectsRevision;
        var swatchesChanged = fresh is { } t && t.TextureSwatchRevision != status.TextureSwatchRevision;
        if (fresh is { } s && s.Revision == status.Revision && s.MapListRevision != status.MapListRevision)
        {
            status = s;
            changes.Status = s;
            changes.Maps = reader.Maps();  // only the list changed (a map saved into the user Maps folder)
        }
        else if (fresh is { } next && next.Revision != status.Revision)
        {
            status = next;
            changes.Status = next;
            if (next.State is "ready" or "error")
            {
                changes.Game = new(reader.Warnings(), reader.Maps(), reader.RoadTypes(), reader.Factions(), reader.PlayerColors(),
                                   reader.NewMapDefaults(), reader.TerrainTextures(), reader.EditorTerms());
                changes.Objects = reader.ObjectsData();
                preview = new PreviewModel();
            }
        }
        if (fresh is { } latest && objectsChanged)
        {
            // Only the objects and the map's layer changed (a mapobj.* edit, a map opened or closed):
            // the preview stays.
            status = latest;
            changes.Objects ??= reader.ObjectsData();
        }
        if (fresh is { } painted && swatchesChanged)
        {
            // The swatches were written (a slice per update after the game opened): the palette again.
            status = painted;
            if (changes.Game == null) changes.TerrainTextures = reader.TerrainTextures();
        }
        ReadMap(changes);
        if (reader.MapEditor() is var (state, gesture) && state.Revision != editorRevision)
        {
            editorRevision = state.Revision;
            List<long>? selection = null;
            if (state.SelectionRevision != selectionRevision)
            {
                selectionRevision = state.SelectionRevision;
                selection = reader.MapSelection();
            }
            changes.Editor = new(state, gesture, selection, reader.SaveConflict(), reader.PolygonTriggerEditor());
        }
        if (reader.Play() is { } play && play.Revision != playRevision)
        {
            playRevision = play.Revision;
            changes.Play = play;
        }
        if (reader.ModelHeader() is { } header && header.Revision != modelRevision)
        {
            modelRevision = header.Revision;
            PreviewModel? shown = null;
            List<string>? animations = null;
            if (header.State == "ready")
            {
                // Same model, new animation: keep the geometry. model.open brings new parts;
                // model.animation only a new pose.
                var geometryChanged = geometryRequested || preview.Parts.Count == 0;
                geometryRequested = false;
                preview = reader.PreviewModel(geometryChanged, preview);
                shown = preview;
                if (geometryChanged) animations = reader.AnimationNames();
            }
            else if (header.State is "error" or "idle")
            {
                preview = new PreviewModel();
                shown = preview;
                animations = [];
            }
            changes.Preview = new(header.Name, header.State, header.Message, shown, animations);
        }
        return changes;
    }

    /// A new map (its scene once ready), the progress while it loads, edits, more of its models.
    private void ReadMap(StoreChanges changes)
    {
        if (reader.MapHeader() is not { } header) return;
        changes.MapPath = header.Path;
        if (header.Revision != mapRevision)
        {
            mapRevision = header.Revision;
            mapModelRevision = -1;
            lastMapTexture = 0;
            lastMapModel = 0;
            mapEdit = header.Edit;
            mapProgress = header.Progress;
            mapProgressMessage = header.Message;
            var ready = header.State == "ready";
            var scene = ready ? reader.MapScene() : new MapScene();
            scene.ObjectsRevision = header.Edit.ObjectRevision;
            scene.PolygonRevision = header.Edit.PolygonRevision;
            if (ready)
            {
                changes.PolygonTriggerTerms = reader.PolygonTriggerTerms();
                changes.EditorTerms = reader.EditorTerms();
            }
            changes.Map = new(header.State, header.Message, header.Progress, header.ModelCount, scene,
                              ready ? reader.MapWarnings() : [], header.Edit, ready ? reader.MapPlayers() : [],
                              ready ? reader.MapScripts() : new MapScripts());
        }
        else if (header.State == "loading" && (header.Progress != mapProgress || header.Message != mapProgressMessage))
        {
            mapProgress = header.Progress;
            mapProgressMessage = header.Message;
            changes.MapProgress = (header.Progress, header.Message);
        }
        if (header.Edit != mapEdit)
        {
            var objectsChanged = header.Edit.ObjectRevision != mapEdit.ObjectRevision;
            if (header.Edit.PolygonRevision != mapEdit.PolygonRevision && header.State == "ready")
                changes.PolygonTriggers = new(reader.MapPolygonTriggers(), reader.MapWater(), header.Edit.PolygonRevision);
            if ((header.Edit.TerrainRevision != mapEdit.TerrainRevision || header.Edit.AtlasRevision != mapEdit.AtlasRevision) &&
                header.State == "ready")
            {
                var (heights, chunks) = reader.TerrainChanges(mapEdit.TerrainRevision);
                var atlas = header.Edit.AtlasRevision != mapEdit.AtlasRevision ? reader.TerrainAtlas() : null;
                changes.Terrain = new(heights, chunks, header.Edit.TerrainRevision, atlas, header.Edit.AtlasRevision);
            }
            mapEdit = header.Edit;
            changes.MapEdit = header.Edit;
            if (objectsChanged && header.State == "ready")
                changes.MapObjectRows = new(reader.MapObjects(), reader.MapLinks(), header.Edit.ObjectRevision);
        }
        var properties = reader.PropertiesRevision();
        if (properties != propertiesRevision)
        {
            propertiesRevision = properties;
            changes.MapProperties = header.State == "ready" ? reader.MapProperties() : new MapPropertiesData();
        }
        var usage = reader.TextureUsageRevision();
        if (usage != textureUsageRevision)
        {
            textureUsageRevision = usage;
            changes.TextureUsage = reader.TextureUsage();
        }
        var marks = reader.TriggerMarks();
        if (marks != triggerMarks)
        {
            triggerMarks = marks;
            changes.Triggers = header.State == "ready" ? reader.MapTriggers() : new MapTriggers();
        }
        if (header.State == "ready" && header.ModelRevision != mapModelRevision)
        {
            mapModelRevision = header.ModelRevision;
            var (last, textures) = reader.MapModelTextures(lastMapTexture);
            lastMapTexture = last;
            var fresh = reader.MapModels(lastMapModel);
            if (fresh.Count > 0) lastMapModel = fresh[^1].Id;
            changes.Models = new(header.ModelCount, header.ModelsLoaded, textures, fresh);
        }
    }
}
