#pragma once

#include "commands.h"
#include "heights/height_editor.h"
#include "heights/height_stroke.h"
#include "heights/height_tool_state.h"
#include "map_document.h"
#include "new_map/start_position_editor.h"
#include "passability/passability_editor.h"
#include "passability/passability_stroke.h"
#include "passability/passability_tool_state.h"
#include "polygons/polygon_trigger_editor.h"
#include "polygons/polygon_trigger_state.h"
#include "scripts_import/scripts_importer.h"
#include "textures/texture_editor.h"
#include "textures/texture_palette.h"
#include "textures/texture_stroke.h"
#include "textures/texture_tool_state.h"
#include "water/water_editor.h"
#include "water/water_tool_state.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor {

    // What the user is doing with the open map, and what their input means: the placement tool
    // (object template, waypoint, road or bridge type) with its owner and angle, a right click
    // waiting for a template, the first point of a road, the selection, a mouse gesture in
    // progress, the clipboard and the note shown to the user. The client sends input events as
    // commands (EditorCore::send parses them into commands::Edit values) and draws what the store
    // says; every rule is here.
    //
    // The client does what needs its camera: the ground point under the cursor (world x, y; empty
    // when the cursor is off the map), the objects under it (ids, nearest first) and those inside
    // a rubber band. Everything else (what a click, a drag, a right click or a key does) is
    // decided here.
    class MapEditor {
      public:
        using Point = commands::Point;
        struct Clip {
            MapObject object;  // template, flags, height above the ground, angle, properties
            float dx = 0, dy = 0;  // from the middle of what was copied
        };
        // What the store's map_editor row shows (see storage.h).
        struct State {
            // "object" | "waypoint" | "road" | "bridge" | "polygon" | "water" | the height tools: "raise" | "lower"
            // | "plateau" | "smooth" | "ramp" | the texture tools: "paint" | "fill" | "eyedropper" | "blend" |
            // "cliff_texture" | "passability"
            std::string tool = "object";
            std::string templateName;  // the object a right click places ("" none chosen yet)
            std::string roadType;  // road tools: a Roads.ini Road (or Bridge) name
            std::string team;  // owner of placed objects
            double angle = 0;  // degrees, of placed objects
            bool picker = false;  // the client shows the template picker
            std::optional<Point> pending;  // a right click waiting for a template
            std::optional<Point> roadStart;  // road tools: the first point
            // "" | "click" (pressed, not moved yet: press_pan, press_move, press_band, press_orbit,
            // press_polygon_point, press_polygon_insert, press_polygon_move) | "pan" | "orbit" | "move"
            // | "band" | "polygon_point" | "polygon_insert" | "polygon_move" (the selected polygon
            // trigger's point, a point inserted on its edge, the whole polygon) | "brush" (a height tool's
            // stroke, from the press) | "ramp" (the ramp tool's drag from rampStart to rampEnd) | "paint" (the
            // paint tool's stroke) | "texture" (fill, eyedropper, blend or cliff_texture: done at the press, until
            // the release) | "passability" (the Passability brush's stroke)
            std::string gesture;
            Point drag;  // "move", "polygon_*": how far it is dragged (world units)
            std::string note;
            std::string noteKind;  // "info" | "warning" | "error"
            std::int64_t noteSerial = 0;  // grows with every note
            std::vector<std::int64_t> selection;
            std::int64_t selectionRevision = 0;
            std::size_t clipboardCount = 0;
            PolygonTriggerState polygonTriggerState;
            WaterToolState waterToolState;
            HeightToolState heightToolState;
            TextureToolState textureToolState;
            PassabilityToolState passabilityToolState;
            // The ramp tool's drag: from the press to where the mouse is (drawn while it is held).
            std::optional<Point> rampStart;
            Point rampEnd;
            // view.side: the side whose objects the view shows ("" every side), with the objects for every side.
            std::string sideShown;

            // Whether the tool is a height tool (raise, lower, plateau, smooth, ramp).
            bool heightTool() const;

            // Whether the tool is a texture tool (paint, fill, eyedropper, blend, cliff_texture).
            bool textureTool() const;

            // Whether the overlay of the stored passability bits is drawn: it is on, or the Passability brush
            // is the tool (WorldBuilder turns its impassable view on with "Painting pathing info").
            bool passabilityVisible() const;

            // Whether every polygon trigger is drawn: the layer is on, or the polygon tool is the
            // current tool (WorldBuilder: m_showPolygonTriggers || PolygonTool::isActive()). The
            // selected one is drawn either way.
            bool polygonTriggersVisible() const;

            // Whether the water areas' outlines are drawn: every polygon trigger is, or the water tool is
            // the current tool (it edits only water areas, like WorldBuilder's WaterTool).
            bool waterAreasVisible() const;

            // Whether the view shows an object whose objectForSide is `objectForSide` ("" for every side): every
            // object when sideShown is "", otherwise those for sideShown and those for every side.
            bool showsObjectFor(std::string_view objectForSide) const;

            bool operator==(const State&) const = default;
        };

        enum class RoadKind { unknown, road, bridge };
        struct Game {
            std::function<RoadKind(const std::string&)> roadKind;
            std::function<std::string(bool bridge)> firstRoad;  // the first road (bridge) type, "" none
            // The editor's clock in milliseconds (raise and lower apply at most every 60 ms while the
            // mouse is held, like WorldBuilder's); none: at every mouse move (tests).
            std::function<std::int64_t()> milliseconds;
        };

        explicit MapEditor(Game game) : game(std::move(game)) {}

        const State& state() const {
            return this->current;
        }

        // A map opened (or closed: nullptr): the selection, gesture and points waiting are dropped,
        // the owner becomes one of its teams (`defaultTeam` unless the current one is among `teams`).
        void open(MapDocument* document, std::vector<std::string> teams, const std::string& defaultTeam, Point center);

        // Runs one edit (checked by EditorCore::send). Returns false when it did nothing (the note
        // says why).
        bool run(const commands::Edit& edit);

        void setNote(const std::string& text, const std::string& kind = "info");

        // What the texture tools paint with (the opened game's Terrain.ini and GameData), and the texture
        // chosen when none is (the first the game has an image of, what a new map is painted with).
        void setTexturePalette(TexturePalette palette, const std::string& defaultTexture);

        const TexturePalette& texturePalette() const {
            return this->palette;
        }

        // The map's teams changed (start positions added or removed: their teamStart<n>); the placement
        // owner becomes `defaultTeam` when it is not one of them any more.
        void setTeams(std::vector<std::string> teams, const std::string& defaultTeam);

      private:
        using Ids = commands::Ids;
        // One edit each; true when it did something.
        bool apply(const commands::PlaceObject& edit);
        bool apply(const commands::MoveObject& edit);
        bool apply(const commands::RotateObject& edit);
        bool apply(const commands::DeleteObject& edit);
        bool apply(const commands::Undo& edit);
        bool apply(const commands::Redo& edit);
        bool apply(const commands::Press& edit);
        bool apply(const commands::Drag& edit);
        bool apply(const commands::Release& edit);
        bool apply(const commands::RightClick& edit);
        bool apply(const commands::DeleteSelection& edit);
        bool apply(const commands::RotateSelection& edit);
        bool apply(const commands::Copy& edit);
        bool apply(const commands::Paste& edit);
        bool apply(const commands::Duplicate& edit);
        bool apply(const commands::Cancel& edit);
        bool apply(const commands::SelectAll& edit);
        bool apply(const commands::UseObjectTool& edit);
        bool apply(const commands::ChooseTemplate& edit);
        bool apply(const commands::UseWaypointTool& edit);
        bool apply(const commands::UseRoadTool& edit);
        bool apply(const commands::SetPlacementOwner& edit);
        bool apply(const commands::SetPlacementAngle& edit);
        bool apply(const commands::ShowPicker& edit);
        bool apply(const commands::CancelPlacement& edit);
        bool apply(const commands::ClearNote& edit);
        bool apply(const commands::SetSelection& edit);
        bool apply(const commands::SetOwner& edit);
        bool apply(const commands::SetHeight& edit);
        bool apply(const commands::SetAngle& edit);
        bool apply(const commands::SetProperty& edit);
        bool apply(const commands::UnsetProperty& edit);
        bool apply(const commands::LinkWaypoints& edit);
        bool apply(const commands::ShowSide& edit);
        bool apply(const SetWorldInfo& edit);
        bool apply(const ImportScripts& edit);
        bool apply(const UnsetWorldInfo& edit);
        bool apply(const PolygonTriggerEdit& edit);
        bool apply(const WaterEdit& edit);
        bool apply(const StartPositionEdit& edit);
        bool apply(const HeightEdit& edit);
        bool apply(const TextureEdit& edit);
        bool apply(const PassabilityEdit& edit);
        // The release of the Passability brush's stroke: the step closed, the note.
        bool releasePassabilityTool();
        // A texture tool's press on the ground: Paint's stroke begins, the others act there.
        bool pressTextureTool(const std::optional<Point>& at);
        // The release of Paint's stroke: the edges blended, the step closed, the note.
        bool releaseTextureTool();
        // The note of a texture edit; its result.
        bool noted(const TextureOutcome& textureOutcome);
        // The release of a height tool's gesture ("brush" or "ramp"): the step closed, the note of what it
        // changed.
        bool releaseHeightTool(std::string_view gesture);
        // A polygon trigger edit's note; its result.
        bool noted(const PolygonTriggerOutcome& polygonTriggerOutcome);
        bool undoOrRedo(bool undo);
        void select(Ids ids);
        bool selected(std::int64_t id) const;
        // Whether the object is shown by the view's side filter (view.side).
        bool shownForSide(std::int64_t id) const;
        void prune();
        bool placeAt(Point at);
        std::vector<Clip> copy(const Ids& ids, std::size_t& skipped) const;
        bool paste(const std::vector<Clip>& clips, Point at, const char* what);
        bool forSelection(const char* what, const std::function<bool(std::int64_t)>& edit);
        Point middle(const Ids& ids) const;

        Game game;
        PolygonTriggerEditor polygonTriggerEditor;
        WaterEditor waterEditor;
        StartPositionEditor startPositionEditor;
        ScriptsImporter scriptsImporter;
        HeightEditor heightEditor;
        // The height tool's stroke between its press and its release (the document's step is open).
        std::optional<HeightStroke> heightStroke;
        TextureEditor textureEditor;
        TexturePalette palette;
        // Paint's stroke between its press and its release (the document's step is open).
        std::optional<TextureStroke> textureStroke;
        PassabilityEditor passabilityEditor;
        // The Passability brush's stroke between its press and its release (the document's step is open).
        std::optional<PassabilityStroke> passabilityStroke;
        MapDocument* document = nullptr;
        std::vector<std::string> teams;
        Point center;
        State current;
        std::vector<Clip> clipboard;
        // The press of a gesture: ground point and objects under it.
        std::optional<Point> pressAt;
        Ids pressHits;
        bool noteSet = false;
    };
}
