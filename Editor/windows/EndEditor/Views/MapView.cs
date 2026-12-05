using System.Numerics;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Input;
using EndEditor.Core;
using EndEditor.Render;

namespace EndEditor.Views;

/// The 3D map: turns mouse and key input into core commands (map.press, map.drag, map.release,
/// map.click_right, edit.*) with what needs the camera: the ground point under the cursor, the
/// objects under it and those inside a rubber band. What an input means (select, move, place,
/// pan) is the core's decision; the view moves its camera when the store's gesture says "pan" or
/// "orbit". The wheel zooms at the cursor. Ctrl is sent as "cmd" (what ⌘ is on the Mac).
public sealed class MapView : Border
{
    public readonly D3DHost Host = new();
    public readonly MapRenderer Renderer;
    private readonly EditorModel editor;
    private Vector2? downPoint, lastPoint;
    private bool dragged;
    private (Vector2 A, Vector2 B)? band;
    private string sceneKey = "";

    public MapView(EditorModel editor)
    {
        this.editor = editor;
        Renderer = new MapRenderer();
        Host.Renderer = Renderer;
        Renderer.OverlaySource = () =>
        {
            var state = editor.MapEditor;
            var heights = state.HeightSettings;
            BrushFeedback? brush = state.HeightTool && state.Tool != "ramp" && editor.CursorGround is { } cursor
                ? new BrushFeedback(cursor, (float)heights.BrushWidth / 2, (float)heights.BrushFeather, heights.BrushShape == "square")
                : state.TextureTool && editor.CursorGround is { } ground ? TextureBrush(state, ground) : null;
            (Vector2, Vector2, float)? ramp = state.Tool == "ramp" && heights.RampFrom is { } from && heights.RampTo is { } to
                ? (from, to, (float)heights.RampWidth)
                : null;
            return new MapOverlay(editor.MapSelection, editor.MapGesture, state.RoadStart, state.Pending, band,
                                  editor.PolygonTriggerEditor, brush, ramp, state.PassabilityVisible);
        };
        Child = Host;
        AutomationProperties.SetAutomationId(this, "map.view");
        Host.MouseDownAt += OnMouseDown;
        Host.MouseMoveAt += OnMouseMove;
        Host.MouseUpAt += OnMouseUp;
        Host.Wheel += OnWheel;
        Host.KeyPressed += OnKey;
        Host.CharTyped += OnChar;
    }

    public Vector2 Size => Host.PixelSize;

    /// The cells a texture tool works on, on the ground under the cursor: Paint's and the Passability brush's brush (its
    /// width in whole cells, centered like the core's PaintBrush: on a cell's middle for an odd width, on the corner
    /// between cells for an even one), the one cell a click of Fill, Eyedropper, Blend or Cliff texture picks.
    private static BrushFeedback TextureBrush(MapEditorState state, Vector2 ground)
    {
        var brush = state.Tool is "paint" or "passability";
        var cells = brush ? Math.Max(1, (int)Math.Round(state.HeightSettings.BrushWidth / 10)) : 1;
        var middle = cells % 2 == 1
            ? new Vector2((MathF.Floor(ground.X / 10) + 0.5f) * 10, (MathF.Floor(ground.Y / 10) + 0.5f) * 10)
            : new Vector2(MathF.Floor(ground.X / 10 + 0.5f) * 10, MathF.Floor(ground.Y / 10 + 0.5f) * 10);
        return new BrushFeedback(middle, cells * 5f, 0, !brush || state.HeightSettings.BrushShape == "square");
    }

    /// Takes what the store says about the map: a new scene, edits, models.
    public void Refresh(Changes changes)
    {
        // Uploaded off the UI thread: drawn once they are on the GPU.
        if ((changes & (Changes.Map | Changes.MapObjects | Changes.Polygons | Changes.Terrain)) != 0) Renderer.Present(editor.MapScene);
        if (editor.MapScene.Key != sceneKey)
        {
            sceneKey = editor.MapScene.Key;
            Renderer.Present(editor.MapScene);
        }
        Renderer.Present(editor.MapModels, editor.MapModelTextures);
    }

    private Vector2? Ground(Vector2 point) =>
        Renderer.Camera.GroundPoint(point, Size, Renderer.Scene) is { } p ? new Vector2(p.X, p.Y) : null;

    /// "x\ty" of the ground under the cursor, "\t" when it is off the map.
    private string GroundArgument(Vector2 point) =>
        Ground(point) is { } g ? EditorModel.Number(g.X) + "\t" + EditorModel.Number(g.Y) : "\t";

    private string HitsArgument(Vector2 point) => string.Join(',', Renderer.Hits(point, Size));

    /// "\t<radius>": how far 8 points of the view reach on the ground under the cursor (world units),
    /// what counts as on a polygon trigger's point or edge; "" off the map.
    private string PickRadiusArgument(Vector2 point)
    {
        if (Ground(point) is not { } here || Ground(point + new Vector2(8 * Host.Scale, 0)) is not { } there) return "";
        return "\t" + EditorModel.Number(MathF.Max(Vector2.Distance(here, there), 1));
    }

    private static string ModifiersArgument(KeyModifiers modifiers)
    {
        var names = new List<string>();
        if (modifiers.HasFlag(KeyModifiers.Shift)) names.Add("shift");
        if (modifiers.HasFlag(KeyModifiers.Alt)) names.Add("alt");
        if (modifiers.HasFlag(KeyModifiers.Control)) names.Add("cmd");
        return string.Join(',', names);
    }

    private void OnMouseDown(MouseButton button, Vector2 point, KeyModifiers modifiers)
    {
        // A click outside the open object picker closes it (and only that).
        if (editor.MapEditor.Picker)
        {
            editor.Send("placement.cancel");
            return;
        }
        if (button == MouseButton.Right)
        {
            editor.Send("map.click_right\t" + GroundArgument(point) + "\t" + HitsArgument(point) + PickRadiusArgument(point));
            return;
        }
        if (button != MouseButton.Left) return;
        downPoint = point;
        lastPoint = point;
        dragged = false;
        if (heldRelease is { } release)  // the press before is still not answered: it ends first
        {
            heldRelease = null;
            release();
        }
        pressRun = false;
        var serial = ++pressSerial;
        heldMoves.Clear();
        editor.Send("map.press\t" + GroundArgument(point) + "\t" + ModifiersArgument(modifiers) + "\t" + HitsArgument(point) +
                    PickRadiusArgument(point), _ =>
        {
            if (serial != pressSerial) return;
            pressRun = true;
            MoveCamera();
            if (heldRelease is { } held)
            {
                heldRelease = null;
                held();
            }
        });
    }

    /// The core has run this press (its answer came): the store's gesture is this press's. Until then
    /// a drag keeps its camera movement and a release waits.
    private bool pressRun;
    private int pressSerial;
    private readonly List<Vector2> heldMoves = [];

    /// The gesture is the core's answer to the press: a pan or a turn waits for it, then takes the
    /// moves one by one, as they came (the camera clamps its tilt at each).
    private void MoveCamera()
    {
        foreach (var delta in heldMoves)
        {
            switch (editor.MapGesture.Kind)
            {
                case "pan": Renderer.Camera.Pan(delta.X, delta.Y, Size.Y); break;
                case "orbit": Renderer.Camera.Rotate(delta.X, delta.Y); break;
            }
        }
        heldMoves.Clear();
    }
    private Action? heldRelease;

    private void OnMouseMove(Vector2 point, KeyModifiers modifiers, bool leftDown)
    {
        editor.CursorGround = Ground(point);  // where Ctrl+V pastes
        if (!leftDown || downPoint is not { } down) return;
        var last = lastPoint ?? point;
        var dx = point.X - last.X;
        var dy = point.Y - last.Y;  // down is positive
        lastPoint = point;
        if (!dragged)
        {
            dragged = Vector2.Distance(point, down) > 3 * Host.Scale;
            if (!dragged) return;
        }
        editor.Send("map.drag\t" + GroundArgument(point));
        heldMoves.Add(new Vector2(dx, dy));
        if (!pressRun) return;
        MoveCamera();
        if (editor.MapGesture.Kind == "band") band = (down, point);
    }

    private void OnMouseUp(MouseButton button, Vector2 point, KeyModifiers modifiers)
    {
        if (button != MouseButton.Left || downPoint is not { } down) return;
        downPoint = null;
        lastPoint = null;
        band = null;
        // A rubber band needs the press's gesture: before the core ran the press, the release waits.
        void Release()
        {
            var inside = "";
            if (editor.MapGesture.Kind == "band")
            {
                var rect = new Rect(new Point(down.X, down.Y), new Point(point.X, point.Y));
                inside = string.Join(',', Renderer.ObjectsIn(rect, Size));
            }
            editor.Send("map.release\t" + inside);
        }
        if (pressRun) Release();
        else heldRelease = Release;
    }

    /// A wheel notch zooms by 10% at the cursor.
    private void OnWheel(float notches, Vector2 point, KeyModifiers modifiers) =>
        Renderer.Camera.Zoom(1 - notches * 0.1f, point, Size, Renderer.Scene);

    private bool OnKey(int key, KeyModifiers modifiers)
    {
        switch (key)
        {
            case 0x2E or 0x08 when modifiers == KeyModifiers.None:  // Delete, Backspace
                editor.Send("edit.delete");
                return true;
            case 0x1B:  // Esc
                editor.Send("edit.cancel");
                return true;
            case 0x0D when editor.MapEditor.Tool is "polygon" or "water":  // Enter closes the polygon trigger being drawn
                editor.Send("polygon.close");
                return true;
            case 0x12:  // Alt alone: no menu bar focus while it turns the camera
                return true;
        }
        // Ctrl shortcuts (Ctrl+Z, Ctrl+C...): the window's, also while the map has the focus.
        return modifiers.HasFlag(KeyModifiers.Control) && Shortcuts?.Invoke(key, modifiers) == true;
    }

    /// The window's shortcut handler (MainWindow): key and modifiers, true when it was one.
    public Func<int, KeyModifiers, bool>? Shortcuts;

    private bool OnChar(char c)
    {
        // The characters, not the keys: with Shift these are { and } on most layouts.
        switch (c)
        {
            case '[': editor.Send("edit.rotate\t-15"); return true;
            case ']': editor.Send("edit.rotate\t15"); return true;
            case '{': editor.Send("edit.rotate\t-1"); return true;
            case '}': editor.Send("edit.rotate\t1"); return true;
        }
        return c < ' ';  // control characters of Ctrl shortcuts: no beep
    }
}
