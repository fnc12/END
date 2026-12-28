#pragma once

// The SQLite view-model store the client reads. The core is its only writer.

#include <sqlite_orm/sqlite_orm.h>

#include "end_map/map_rule_row.h"
#include "end_map/map_slot_row.h"

#include "map_properties/editor_term_row.h"
#include "map_properties/map_properties_row.h"
#include "map_properties/map_string_entry_row.h"
#include "map_properties/map_world_info_row.h"
#include "new_map/new_map_row.h"
#include "slot_rules/map_slot_rules_check_row.h"
#include "new_map/terrain_texture_row.h"
#include "terrain/map_terrain_boundary_row.h"
#include "terrain/map_terrain_class_row.h"
#include "terrain/map_terrain_data_row.h"
#include "textures/map_texture_refusal_row.h"
#include "textures/map_texture_usage_row.h"
#include "triggers/map_trigger_category_row.h"
#include "triggers/map_trigger_row.h"
#include "triggers/map_trigger_line_row.h"
#include "triggers/map_trigger_part_row.h"
#include "triggers/map_trigger_error_row.h"
#include "triggers/map_trigger_run_error_row.h"
#include "triggers/map_trigger_variable_row.h"
#include "triggers/map_predefined_variable_row.h"
#include "triggers/trigger_function_row.h"
#include "triggers/map_trigger_preset_row.h"
#include "triggers/map_trigger_apply_row.h"

#include <cstdint>
#include <string>
#include <vector>

namespace end_editor {

    struct StatusRow {
        int id = 1;
        std::string state;  // "idle" | "loading" | "ready" | "error"
        std::string message;
        std::string gameDir;
        std::int64_t objectCount = 0;
        std::int64_t revision = 0;  // grows on every change
        std::int64_t mapListRevision = 0;  // grows when the maps table is listed again
        // Grows when objects, command_sets, command_buttons and the map's layer tables change
        // without a new game (the open map's own objects): a client re-reads only those.
        std::int64_t objectsRevision = 0;
        // Grows when the swatches of terrain_textures (color, thumbnail) were written: they are read a slice at
        // a time after the game opened, a client reads the texture palette again.
        std::int64_t textureSwatchRevision = 0;
        // Why the maps table has none of END's official maps (no EndMaps.big next to the game Play
        // starts nor next to the editor), "" when it has them.
        std::string endMapsNote;
    };

    struct ObjectRow {
        std::int64_t id = 0;
        std::string name;
        std::string definition;
        std::string parent;
        std::string side;
        std::string kindOf;
        std::string buildable;
        std::string editorSorting;
        std::string displayName;
        std::string model;
        std::string muzzleFlashes;
        std::string hiddenSubObjects;
        std::string sourceFile;
        int line = 0;
        // "" a game object as the game has it; with a map open, what the map makes of it: "copy"
        // (a new object of the map), "override" (a game object the map changes), "map" (an object
        // only the map's map.ini defines). The other columns are then the object on that map.
        std::string layer;
        std::string displayText;  // its DisplayName in the string table (map.str first), "" none
        std::string commandSet;
        int buildCost = 0;
        double buildTime = 0;
        double scale = 1;
        double tintR = 1, tintG = 1, tintB = 1;  // ColorTint multipliers
        double maxHealth = 0;
        std::string armor;
        // With a map open, what this map changes (shown in purple, like Warcraft III's object editor):
        // the fields, space separated (display_name scale tint build_cost build_time max_health armor
        // command_set; all of them for an object only the map defines), and the command set's slots
        // that differ from what the object is made from ("3 5"). "" none.
        std::string mapChanged;
        std::string changedSlots;
        // Its WeaponSet with Conditions = None and each weapon's PrimaryDamage (-1 none), as on the
        // open map: what every object's details show, a game object's read-only.
        std::string weaponPrimary, weaponSecondary, weaponTertiary;
        double damagePrimary = -1, damageSecondary = -1, damageTertiary = -1;
    };

    // The open map's layer of objects (its map.ini and map.str), one row (id 1).
    struct LayerRow {
        int id = 1;
        std::int64_t revision = 0;
        int objectCount = 0;
        int errorCount = 0;
        int warningCount = 0;
        bool edited = false;  // changed since the map was opened or saved
        std::string iniText;  // map.ini as it will be written ("" none)
        std::string stringsText;  // map.str
        std::string message;  // the last layer edit's result or why it was refused
    };

    // The weapons of the map's objects (objects with a layer), by slot.
    struct LayerWeaponRow {
        std::int64_t id = 0;
        std::string object;
        std::string slot;  // PRIMARY, SECONDARY, TERTIARY
        std::string weapon;
        double damage = 0;  // PrimaryDamage
        bool hasDamage = false;
        bool mapWeapon = false;  // the map's own copy of the weapon
    };

    // What is wrong in the map's layer: object "" is about the file.
    struct LayerNoteRow {
        std::int64_t id = 0;
        std::string object;
        std::string level;  // "error" | "warning"
        std::string text;
    };

    // Every command set's filled slots (the game's, changed by the open map's map.ini).
    struct CommandSetSlotRow {
        std::int64_t id = 0;
        std::string setName;
        int slot = 0;  // 1..18
        std::string button;
        std::string layer;  // "game" | "override" | "map"
    };

    // Every command button (the game's and the open map's).
    struct CommandButtonRow {
        std::int64_t id = 0;
        std::string name;
        std::string command;
        std::string object;
        std::string weaponSlot;
        std::string specialPower;
        std::string textLabel;
        std::string text;  // the label's string
        std::string image;
        std::string layer;  // "game" | "override" | "map"
    };

    // Armor.ini's armors (what an object's armor can be).
    struct ArmorRow {
        std::int64_t id = 0;
        std::string name;
    };

    // Problems found while reading the game data (bad archives, unclosed blocks).
    struct WarningRow {
        std::int64_t id = 0;
        std::string text;
    };

    // The model shown in the preview. One row (id 1). `pose` holds the bone matrices of every
    // frame of the current animation (frame_count * bone_count column-major 4x4 floats) and
    // `visible` one byte per frame and bone; without an animation it is the bind pose (1 frame).
    struct ModelRow {
        int id = 1;
        std::string name;
        std::string state;  // "idle" | "loading" | "ready" | "error"
        std::string message;
        std::int64_t revision = 0;
        int boneCount = 0;
        std::string animation;
        int frameCount = 0;
        int frameRate = 30;
        std::vector<char> pose;
        std::vector<char> visible;
        double minX = 0, minY = 0, minZ = 0, maxX = 0, maxY = 0, maxZ = 0;
    };

    // Part of the model drawn with one texture. `vertices`: 36-byte records (position xyz,
    // normal xyz, uv, bone index as uint32); `indices`: uint32 triangle list.
    struct ModelPartRow {
        std::int64_t id = 0;
        std::string mesh;
        std::string texture;
        int bone = 0;
        bool skinned = false;
        bool twoSided = false;
        bool hidden = false;
        int blend = 0;  // 0 opaque, 1 alpha test, 2 alpha blend, 3 additive, 4 multiply
        int houseColor = 0;  // 0 none, 1 texture alpha marks player color, 2 whole part tinted
        std::vector<char> vertices;
        std::vector<char> indices;
    };

    struct ModelBoneRow {
        std::int64_t id = 0;
        int index = 0;
        std::string name;
        int parent = -1;
    };

    // RGBA8, rows top to bottom.
    struct ModelTextureRow {
        std::int64_t id = 0;
        std::string name;
        int width = 0;
        int height = 0;
        std::vector<char> rgba;
    };

    struct ModelAnimationRow {
        std::int64_t id = 0;
        std::string name;
        int frameCount = 0;
        int frameRate = 30;
    };

    // Maps the game folders hold (archives and loose Maps folders). `path` is what map.open takes.
    struct MapListRow {
        std::int64_t id = 0;
        std::string path;  // normalized ("maps/alpine assault/alpine assault.map")
        std::string name;  // folder name as written ("Alpine Assault")
        std::string source;  // archive file name or loose file path
        std::int64_t size = 0;
    };

    // The open map. One row (id 1). `heights`: width * height bytes, rows south to north (world
    // height = byte * 0.625, a cell is 10 units, vertex (i, j) is at ((i - border) * 10,
    // (j - border) * 10)). `lighting`: 18 floats: terrain ambient, diffuse, direction, then the
    // same for objects. Models load after the map is "ready"; model_revision grows as they come.
    struct MapRow {
        int id = 1;
        std::string path;
        std::string name;
        std::string state;  // "idle" | "loading" | "ready" | "error"
        std::string message;  // while loading: what is being done ("Objects 1200 of 3623")
        std::int64_t revision = 0;
        // How far the loading is, 0..1. It and the message change while loading without a new
        // revision (the rest of the row is the same), so a client reads them on every tick.
        double progress = 0;
        int width = 0;
        int height = 0;
        int border = 0;
        double playableX0 = 0, playableY0 = 0, playableX1 = 0, playableY1 = 0;
        int timeOfDay = 2;
        std::vector<char> lighting;
        std::vector<char> heights;
        int objectCount = 0;
        int modelCount = 0;
        int modelsLoaded = 0;
        std::int64_t modelRevision = 0;
        double waterR = 1, waterG = 1, waterB = 1, waterA = 0.5;
        double waterRepeat = 32;
        // Editing: object_revision grows whenever map_objects changes after the map opened;
        // last_object is the object the last edit, undo or redo changed; edited: changes since
        // opening or saving. edit_message: the last edit or save problem or result.
        std::int64_t objectRevision = 0;
        int undoCount = 0;
        int redoCount = 0;
        bool edited = false;
        std::int64_t lastObject = 0;
        std::string editMessage;
        std::string savedPath;
        // The name Save As offers: the map's own, or for one of END's official maps (they open read
        // only, one map is one copy) a new one, "<name> (my edit)".
        std::string saveName;
        // map.save_as found another map at its target: the path, until the next save or map change.
        std::string saveConflict;
        // The trigger tables (map_trigger_*) changed: grows with each change. trigger_errors: the
        // checker's errors over the whole set (Play refuses while there are any).
        std::int64_t triggerRevision = 0;
        int triggerErrors = 0;
        // The polygon trigger tables (map_polygons, map_polygon_points, map_water) changed: grows with
        // each change. last_polygon: the polygon trigger the last edit, undo or redo changed (0 none).
        std::int64_t polygonRevision = 0;
        int polygonCount = 0;
        std::int64_t lastPolygon = 0;
        // The map's properties (map_properties, map_world_info) or its strings (map_strings) changed:
        // grows with each change.
        std::int64_t propertiesRevision = 0;
        // The ground changed (a height tool, an undo or redo of one): grows with each change; the rows of
        // map_terrain built again have this revision, `heights` is the ground as it is now.
        std::int64_t terrainRevision = 0;
        // The terrain texture (map_textures "terrain") was made again: the map's texture classes changed (a
        // texture painted for the first time, its undo). Every map_terrain row is built again with it.
        std::int64_t atlasRevision = 0;
    };

    // Players of the open map's SidesList: what a placed object can be owned by (its team).
    struct MapPlayerRow {
        std::int64_t id = 0;
        std::string name;  // "" for the neutral player
        std::string displayName;
        std::string team;  // the player's default team, what originalOwner names
        int color = 0xFFFFFF;
        bool neutral = false;
        // A start position (1..: whoever starts there in the game owns the object), 0 a player of
        // the map's SidesList (map_document.h, MapPlayer::start).
        int start = 0;
    };

    // The open map's scripts (map_scripts.h), as WorldBuilder's script dialog shows them: a player,
    // its script groups, then its scripts outside a group. Written once when the map opens; the
    // editor does not change them.
    //
    // A player of the SidesList (its ScriptList is the one at the same index). `role` says what
    // the game does with its scripts: "neutral" (the player named ""), "player" (a mission: its
    // scripts run as it), and on a multiplayer map "civilian" (faction FactionCivilian: the game
    // keeps it), "skirmish" (its scripts are the template of the AIs of its side) or "unused"
    // (removed in a multiplayer game, its scripts are not used). `hint` says it in words.
    struct MapScriptPlayerRow {
        std::int64_t id = 0;
        int side = 0;  // index in the SidesList
        std::string name;  // playerName ("" neutral)
        std::string label;  // what the tree shows: the name, "(neutral)" like WorldBuilder
        std::string displayName;
        std::string faction;  // playerFaction
        std::string factionSide;  // its side in PlayerTemplate.ini ("America"), "" unknown
        bool human = false;  // playerIsHuman
        int groupCount = 0;
        int scriptCount = 0;  // in groups too
        int problemCount = 0;  // conditions and actions shown raw, parts that could not be read
        std::string role;
        std::string hint;  // what the game does with it, in plain words
        std::string hintSource;  // where the engine does it (for a tooltip, not the hint's text)
    };

    // A script group (kind "group", group_id 0) or a script (kind "script"; group_id its group,
    // 0 at the player's top level). `position` orders a player's (or a group's) rows as the tree
    // shows them: groups first, then scripts, each in file order.
    struct MapScriptRow {
        std::int64_t id = 0;
        std::int64_t playerId = 0;
        std::int64_t groupId = 0;
        std::string kind;  // "group" | "script"
        int position = 0;
        std::string name;
        // WorldBuilder's label in its tree: "[S|ns A|na D|nd] [E N H]" and the name (groups:
        // "[S|ns A|na]" and the name).
        std::string label;
        std::string comment;
        std::string conditionComment;
        std::string actionComment;
        bool active = true;
        bool oneShot = false;  // "Deactivate upon success"
        bool easy = true, normal = true, hard = true;
        bool subroutine = false;
        int delaySeconds = 0;  // "Evaluate every N seconds", 0 every frame
        int conditionCount = 0;  // conditions, over all OR clauses
        int orCount = 0;  // OR clauses
        int actionCount = 0;
        int falseActionCount = 0;
        int scriptCount = 0;  // of a group
        int problemCount = 0;
        std::string problem;  // what could not be read
        std::string searchText;  // name, comments and every line's text, lower case: what search finds
    };

    // A condition (section "if", in OR clause `clause`) or an action ("then", "else"), shown as
    // the sentence of its template with its parameters put in (map_script_parts).
    struct MapScriptLineRow {
        std::int64_t id = 0;
        std::int64_t scriptId = 0;
        std::string section;  // "if" | "then" | "else"
        int clause = 0;  // the OR clause of a condition (0..), 0 for actions
        int position = 0;  // in its clause or section
        int type = 0;  // the type code as stored
        std::string internalName;  // its template's ("TEAM_DESTROYED"), else the name it stores
        std::string templateName;  // what WorldBuilder lists it under (Scripts.ini, else the code)
        std::string status;  // "known" | "matched_by_name" | "unknown" | "parameter_count"
        std::string note;  // why it is not "known", what could not be read
        std::string text;  // the whole sentence
    };

    // The parts of a line's sentence: the template's text, or a parameter (value true).
    struct MapScriptPartRow {
        std::int64_t id = 0;
        std::int64_t lineId = 0;
        int position = 0;
        bool value = false;
        std::string text;
        std::string parameterType;  // "WAYPOINT"; "" for text, the code for a type the editor does not know
        std::string raw;  // what the parameter stores: its string, else its number
    };

    // Short notes where the original is not obvious: about the whole map (player_id and
    // script_id 0), a player or a script (the special names it uses, its flags).
    struct MapScriptHintRow {
        std::int64_t id = 0;
        std::int64_t playerId = 0;
        std::int64_t scriptId = 0;
        std::string topic;  // e.g. "<This Player>", "multiplayer", "subroutine", "empty"
        std::string text;  // plain words, no engine names
        std::string source;  // where the engine does it (for a tooltip), "" none
    };

    // Textures of the map view: "terrain" (the atlas of all texture classes) and "water". RGBA8,
    // rows top to bottom.
    struct MapTextureRow {
        std::int64_t id = 0;
        std::string name;
        int width = 0;
        int height = 0;
        std::vector<char> rgba;
    };

    // A square of terrain cells (x, y: first cell). `vertices`: 56-byte records (position xyz,
    // normal xyz, base uv, blend uv, extra uv, blend and extra weights); `indices`: uint32.
    struct MapTerrainRow {
        std::int64_t id = 0;
        int x = 0;
        int y = 0;
        std::vector<char> vertices;
        std::vector<char> indices;
        // The map row's terrain_revision when an edit built it again (0: as the map was opened).
        std::int64_t revision = 0;
        // The passability overlay: uint32 triangles into `vertices` (the same two as `indices`) of the cells
        // whose stored passability bit is set (impassable, what the game uses).
        std::vector<char> impassableIndices;
    };

    // A water area or river: `vertices` float x y z (world units), `indices` uint32 triangles.
    struct MapWaterRow {
        std::int64_t id = 0;
        std::string name;
        bool river = false;
        double height = 0;
        std::vector<char> vertices;
        std::vector<char> indices;
    };

    // A placed object. kind: "model", "marker", "waypoint", "road", "bridge". z is the world
    // height (ground + height), height the object's height above the ground. model_id: map_models
    // row, 0 when drawn as a marker. color: owner's player color 0xRRGGBB.
    struct MapObjectRow {
        std::int64_t id = 0;
        std::string templateName;
        std::string kind;
        double x = 0, y = 0, z = 0;
        double height = 0;
        double angle = 0;
        int flags = 0;
        std::int64_t modelId = 0;
        std::string owner;
        int color = 0xFFFFFF;  // the owner's color; a start waypoint's, its start position's
        int start = 0;  // a start waypoint ("Player_<n>_Start"): n, else 0
        // Its template's Scale and ColorTint on this map (the model is drawn scaled and tinted).
        double scale = 1;
        double tintR = 1, tintG = 1, tintB = 1;
        // The side it is for (its objectForSide property, "" every side), and whether the view's side filter
        // (view.side, map_editor's side_shown) hides it: a hidden object is not drawn and not picked.
        std::string side;
        bool hidden = false;
    };

    // The object's properties dictionary as the map stores it.
    struct MapPropertyRow {
        std::int64_t id = 0;
        std::int64_t objectId = 0;
        std::string key;
        std::string type;  // "bool" | "int" | "real" | "string" | "unicode"
        std::string value;
    };

    // A model used by the map's objects; state "pending" until it is loaded.
    struct MapModelRow {
        std::int64_t id = 0;
        std::string name;
        std::string state;  // "pending" | "ready" | "error"
        std::string message;
        double minX = 0, minY = 0, minZ = 0, maxX = 0, maxY = 0, maxZ = 0;
    };

    // A part of a map model in its bind pose (vertices already moved by their bones: 36-byte
    // records like model_parts, bone always 0).
    struct MapModelPartRow {
        std::int64_t id = 0;
        std::int64_t modelId = 0;
        std::string texture;
        int blend = 0;
        int houseColor = 0;
        bool twoSided = false;
        std::vector<char> vertices;
        std::vector<char> indices;
    };

    // Textures of the map models, by name (shared between models), at most 512 px a side.
    struct MapModelTextureRow {
        std::int64_t id = 0;
        std::string name;
        int width = 0;
        int height = 0;
        std::vector<char> rgba;
    };

    struct MapWarningRow {
        std::int64_t id = 0;
        std::string text;
    };

    // What the user is doing with the map (map_editor.h), one row (id 1); revision grows on every
    // change. tool: "object" | "waypoint" | "road" | "bridge"; template_name: the object a right
    // click places ("" none chosen); road_type: the road tools' Roads.ini name; team: owner of
    // placed objects; angle: degrees. picker: the client shows the object picker (a right click
    // with no object chosen, or placement.pick); pending: that right click's ground point, placed
    // once an object is chosen. road_start: the first point of a road or bridge. gesture: the
    // mouse press in progress: "press_pan", "press_move", "press_band", "press_orbit" (not moved
    // yet), "pan", "orbit" (the client moves its camera), "move" (the selection is dragged by
    // drag_dx, drag_dy: the client draws it there), "band" (the client draws its rectangle) or
    // "". note: what the user is told ("info" or "error"); it stays until the next note or the
    // next change of the map; note_serial grows with each. selection_revision grows when
    // map_selection changes.
    struct MapEditorRow {
        int id = 1;
        std::string tool = "object";
        std::string templateName;
        std::string roadType;
        std::string team;
        double angle = 0;
        bool picker = false;
        bool pending = false;
        double pendingX = 0, pendingY = 0;
        bool roadStart = false;
        double roadX = 0, roadY = 0;
        std::string gesture;
        double dragX = 0, dragY = 0;
        std::string note;
        std::string noteKind;
        std::int64_t noteSerial = 0;
        std::int64_t selectionRevision = 0;
        int selectionCount = 0;
        int clipboardCount = 0;
        // The polygon triggers: the layer shown (the checkbox), whether they are drawn (polygons_visible:
        // the layer or the polygon tool; the selected one is drawn either way), the selected one (polygon_selected, its trigger id
        // and selected point, -1 none), where a gesture on it started; the points being drawn are in
        // map_polygon_draft (draft_count of them).
        bool polygonsShown = false;
        bool polygonsVisible = false;
        bool polygonSelected = false;
        std::int64_t polygon = 0;
        int polygonPoint = -1;
        double polygonPressX = 0, polygonPressY = 0;
        int draftCount = 0;
        // The water tool (water/water_tool_state.h): whether the water areas' outlines are drawn
        // (water_areas_visible: every polygon trigger is, or the water tool is the tool), what its right
        // click does ("area" | "fill") and the height a new water area gets (whole world units).
        bool waterAreasVisible = false;
        std::string waterMode = "area";
        int waterHeight = 7;
        // The height tools (heights/height_tool_state.h), in world units: the brush ("round" | "square"),
        // its width and feather, raise and lower's strength, plateau's height, smooth's rate and radius
        // (samples), the ramp's width; the ramp being dragged (ramp_active: from ramp_x0, ramp_y0 to ramp_x1,
        // ramp_y1).
        std::string brushShape = "round";
        double brushWidth = 30;
        double brushFeather = 30;
        double heightStrength = 1.875;
        double heightTarget = 10;
        int smoothRate = 2;
        int smoothRadius = 1;
        double rampWidth = 40;
        bool rampActive = false;
        double rampX0 = 0, rampY0 = 0, rampX1 = 0, rampY1 = 0;
        // The texture tools (textures/texture_tool_state.h): the Terrain.ini texture Paint and Fill use.
        std::string texture;
        // The Passability brush (passability/passability_tool_state.h): what it paints ("passable" |
        // "impassable"), whether the overlay is switched on (terrain.passability_overlay) and whether it is
        // drawn (switched on, or the Passability brush is the tool): the map_terrain rows' impassable_indices.
        std::string passabilityMode = "impassable";
        bool passabilityShown = false;
        bool passabilityVisible = false;
        // view.side: the side whose objects the view shows ("" every side); the others are map_objects' hidden ones.
        std::string sideShown;
        std::int64_t revision = 0;
    };

    // The open map's polygon triggers (the engine's PolygonTrigger: map_file.h MapPolygon), in file
    // order (position). trigger_id: its id in the map (m_triggerID), what polygon.* commands take.
    // kind: "area" (scripts and triggers only), "water" (the water flag), "river" (water and river
    // flags). added, changed: not as the map was read (drawn purple). x0 y0 x1 y1: its bounds.
    // indices: uint32 triangles over its points (in position order), how the map view fills it.
    struct MapPolygonRow {
        std::int64_t id = 0;
        std::int64_t triggerId = 0;
        int position = 0;
        std::string name;
        std::string layer;
        std::string kind;
        bool water = false;
        bool river = false;
        int riverStart = 0;
        int pointCount = 0;
        bool added = false;
        bool changed = false;
        double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        std::vector<char> indices;
    };

    // A point of a polygon trigger, whole world units (z: its height).
    struct MapPolygonPointRow {
        std::int64_t id = 0;
        std::int64_t triggerId = 0;
        int position = 0;
        int x = 0, y = 0, z = 0;
    };

    // The points of the polygon trigger being drawn with the polygon tool, in order (world units).
    struct MapPolygonDraftRow {
        std::int64_t id = 0;
        double x = 0, y = 0;
    };

    // The "?" help of the polygon trigger terms (polygons/polygon_trigger_help.h).
    struct PolygonTriggerTermRow {
        std::int64_t id = 0;
        std::string term;
        std::string title;
        std::string help;
    };

    // The selected objects, in the order they were selected (id).
    struct MapSelectionRow {
        std::int64_t id = 0;
        std::int64_t objectId = 0;
    };

    // Lines the map view draws between objects: "waypoint" (a link of WaypointsList, from -> to),
    // "road" and "bridge" (a segment's two points).
    struct MapLinkRow {
        std::int64_t id = 0;
        std::string kind;
        std::int64_t fromId = 0;
        std::int64_t toId = 0;
    };

    // Road and bridge types of Roads.ini, what placement.road / placement.bridge take.
    struct RoadTypeRow {
        std::int64_t id = 0;
        std::string name;
        bool bridge = false;
    };

    // Playable factions of PlayerTemplate.ini (PlayableSide = Yes), what play.faction takes.
    struct FactionRow {
        std::int64_t id = 0;
        std::string name;  // e.g. "FactionAmerica"
        std::string side;  // e.g. "America"
    };

    // The player colors of Multiplayer.ini (MultiplayerColor), what play.color takes. `index` is
    // the game's color index (-testMapColor): the entries in the order the game reads them.
    struct PlayerColorRow {
        std::int64_t id = 0;
        int index = 0;
        std::string name;  // e.g. "ColorBlue"
        int rgb = 0xFFFFFF;  // RGBColor, 0xRRGGBB
    };

    // The Play button (map.play): its settings, kept across launches of the editor, and the
    // last test run. One row (id 1).
    struct PlayRow {
        int id = 1;
        std::string app;  // the game app (or executable) as chosen; "" uses the default
        std::string appResolved;  // what map.play starts: the chosen app or the default one
        std::string faction = "FactionAmerica";  // the local player's faction, or "Random"
        std::string color = "Random";  // the local player's color (a player_colors name), or "Random"
        int aiCount = 1;  // AI opponents (the game caps it at the map's start positions - 1)
        std::string aiDifficulty = "medium";  // "easy" | "medium" | "hard"
        int startPosition = 1;  // 1-based, 0 random
        // "idle" | "running" (the game started and runs) | "exited" (exit_code) | "error" (message)
        std::string state = "idle";
        std::string message;
        std::string mapPath;  // the test copy of the map the game was started on
        std::string command;  // what was started: the program and its arguments, tab separated
        std::string logPath;  // the game's output
        std::int64_t pid = 0;
        int exitCode = 0;
        std::int64_t runs = 0;  // grows with every map.play that started the game
        std::int64_t revision = 0;
    };

    // The core's connection writes; a reader (the cli, a client) opens the same store with
    // {.open_forever = true, .open_mode = sqlite_orm::db_open_mode::readonly}.
    inline auto makeStorage(const std::string& path, sqlite_orm::connection_control connection = {}) {
        using namespace sqlite_orm;
        return make_storage(path,
                            std::move(connection),
                            make_index("objects_name", &ObjectRow::name),
                            make_index("map_object_properties_object", &MapPropertyRow::objectId),
                            make_index("map_model_parts_model", &MapModelPartRow::modelId),
                            // The chunks an edit built again, without reading every chunk's blobs.
                            make_index("map_terrain_revision", &MapTerrainRow::revision),
                            make_index("command_sets_set", &CommandSetSlotRow::setName),
                            make_index("command_buttons_name", &CommandButtonRow::name),
                            make_index("map_script_lines_script", &MapScriptLineRow::scriptId),
                            make_index("map_script_parts_line", &MapScriptPartRow::lineId),
                            make_index("map_trigger_lines_trigger", &MapTriggerLineRow::triggerId),
                            make_index("map_trigger_parts_line", &MapTriggerPartRow::lineId),
                            make_table("status",
                                       make_column("id", &StatusRow::id, primary_key()),
                                       make_column("state", &StatusRow::state),
                                       make_column("message", &StatusRow::message),
                                       make_column("game_dir", &StatusRow::gameDir),
                                       make_column("object_count", &StatusRow::objectCount),
                                       make_column("revision", &StatusRow::revision),
                                       make_column("map_list_revision", &StatusRow::mapListRevision),
                                       make_column("objects_revision", &StatusRow::objectsRevision),
                                       make_column("texture_swatch_revision", &StatusRow::textureSwatchRevision),
                                       make_column("end_maps_note", &StatusRow::endMapsNote)),
                            make_table("objects",
                                       make_column("id", &ObjectRow::id, primary_key().autoincrement()),
                                       make_column("name", &ObjectRow::name),
                                       make_column("definition", &ObjectRow::definition),
                                       make_column("parent", &ObjectRow::parent),
                                       make_column("side", &ObjectRow::side),
                                       make_column("kind_of", &ObjectRow::kindOf),
                                       make_column("buildable", &ObjectRow::buildable),
                                       make_column("editor_sorting", &ObjectRow::editorSorting),
                                       make_column("display_name", &ObjectRow::displayName),
                                       make_column("model", &ObjectRow::model),
                                       make_column("muzzle_flashes", &ObjectRow::muzzleFlashes),
                                       make_column("hidden_sub_objects", &ObjectRow::hiddenSubObjects),
                                       make_column("source_file", &ObjectRow::sourceFile),
                                       make_column("line", &ObjectRow::line),
                                       make_column("layer", &ObjectRow::layer),
                                       make_column("display_text", &ObjectRow::displayText),
                                       make_column("command_set", &ObjectRow::commandSet),
                                       make_column("build_cost", &ObjectRow::buildCost),
                                       make_column("build_time", &ObjectRow::buildTime),
                                       make_column("scale", &ObjectRow::scale),
                                       make_column("tint_r", &ObjectRow::tintR),
                                       make_column("tint_g", &ObjectRow::tintG),
                                       make_column("tint_b", &ObjectRow::tintB),
                                       make_column("max_health", &ObjectRow::maxHealth),
                                       make_column("armor", &ObjectRow::armor),
                                       make_column("map_changed", &ObjectRow::mapChanged),
                                       make_column("changed_slots", &ObjectRow::changedSlots),
                                       make_column("weapon_primary", &ObjectRow::weaponPrimary),
                                       make_column("weapon_secondary", &ObjectRow::weaponSecondary),
                                       make_column("weapon_tertiary", &ObjectRow::weaponTertiary),
                                       make_column("damage_primary", &ObjectRow::damagePrimary),
                                       make_column("damage_secondary", &ObjectRow::damageSecondary),
                                       make_column("damage_tertiary", &ObjectRow::damageTertiary)),
                            make_table("layer",
                                       make_column("id", &LayerRow::id, primary_key()),
                                       make_column("revision", &LayerRow::revision),
                                       make_column("object_count", &LayerRow::objectCount),
                                       make_column("error_count", &LayerRow::errorCount),
                                       make_column("warning_count", &LayerRow::warningCount),
                                       make_column("edited", &LayerRow::edited),
                                       make_column("ini_text", &LayerRow::iniText),
                                       make_column("strings_text", &LayerRow::stringsText),
                                       make_column("message", &LayerRow::message)),
                            make_table("layer_weapons",
                                       make_column("id", &LayerWeaponRow::id, primary_key().autoincrement()),
                                       make_column("object", &LayerWeaponRow::object),
                                       make_column("slot", &LayerWeaponRow::slot),
                                       make_column("weapon", &LayerWeaponRow::weapon),
                                       make_column("damage", &LayerWeaponRow::damage),
                                       make_column("has_damage", &LayerWeaponRow::hasDamage),
                                       make_column("map_weapon", &LayerWeaponRow::mapWeapon)),
                            make_table("layer_notes",
                                       make_column("id", &LayerNoteRow::id, primary_key().autoincrement()),
                                       make_column("object", &LayerNoteRow::object),
                                       make_column("level", &LayerNoteRow::level),
                                       make_column("text", &LayerNoteRow::text)),
                            make_table("command_sets",
                                       make_column("id", &CommandSetSlotRow::id, primary_key().autoincrement()),
                                       make_column("set_name", &CommandSetSlotRow::setName),
                                       make_column("slot", &CommandSetSlotRow::slot),
                                       make_column("button", &CommandSetSlotRow::button),
                                       make_column("layer", &CommandSetSlotRow::layer)),
                            make_table("command_buttons",
                                       make_column("id", &CommandButtonRow::id, primary_key().autoincrement()),
                                       make_column("name", &CommandButtonRow::name),
                                       make_column("command", &CommandButtonRow::command),
                                       make_column("object", &CommandButtonRow::object),
                                       make_column("weapon_slot", &CommandButtonRow::weaponSlot),
                                       make_column("special_power", &CommandButtonRow::specialPower),
                                       make_column("text_label", &CommandButtonRow::textLabel),
                                       make_column("text", &CommandButtonRow::text),
                                       make_column("image", &CommandButtonRow::image),
                                       make_column("layer", &CommandButtonRow::layer)),
                            make_table("armors",
                                       make_column("id", &ArmorRow::id, primary_key().autoincrement()),
                                       make_column("name", &ArmorRow::name)),
                            make_table("warnings",
                                       make_column("id", &WarningRow::id, primary_key().autoincrement()),
                                       make_column("text", &WarningRow::text)),
                            make_table("model",
                                       make_column("id", &ModelRow::id, primary_key()),
                                       make_column("name", &ModelRow::name),
                                       make_column("state", &ModelRow::state),
                                       make_column("message", &ModelRow::message),
                                       make_column("revision", &ModelRow::revision),
                                       make_column("bone_count", &ModelRow::boneCount),
                                       make_column("animation", &ModelRow::animation),
                                       make_column("frame_count", &ModelRow::frameCount),
                                       make_column("frame_rate", &ModelRow::frameRate),
                                       make_column("pose", &ModelRow::pose),
                                       make_column("visible", &ModelRow::visible),
                                       make_column("min_x", &ModelRow::minX),
                                       make_column("min_y", &ModelRow::minY),
                                       make_column("min_z", &ModelRow::minZ),
                                       make_column("max_x", &ModelRow::maxX),
                                       make_column("max_y", &ModelRow::maxY),
                                       make_column("max_z", &ModelRow::maxZ)),
                            make_table("model_parts",
                                       make_column("id", &ModelPartRow::id, primary_key().autoincrement()),
                                       make_column("mesh", &ModelPartRow::mesh),
                                       make_column("texture", &ModelPartRow::texture),
                                       make_column("bone", &ModelPartRow::bone),
                                       make_column("skinned", &ModelPartRow::skinned),
                                       make_column("two_sided", &ModelPartRow::twoSided),
                                       make_column("hidden", &ModelPartRow::hidden),
                                       make_column("blend", &ModelPartRow::blend),
                                       make_column("house_color", &ModelPartRow::houseColor),
                                       make_column("vertices", &ModelPartRow::vertices),
                                       make_column("indices", &ModelPartRow::indices)),
                            make_table("model_bones",
                                       make_column("id", &ModelBoneRow::id, primary_key().autoincrement()),
                                       make_column("idx", &ModelBoneRow::index),
                                       make_column("name", &ModelBoneRow::name),
                                       make_column("parent", &ModelBoneRow::parent)),
                            make_table("model_textures",
                                       make_column("id", &ModelTextureRow::id, primary_key().autoincrement()),
                                       make_column("name", &ModelTextureRow::name),
                                       make_column("width", &ModelTextureRow::width),
                                       make_column("height", &ModelTextureRow::height),
                                       make_column("rgba", &ModelTextureRow::rgba)),
                            make_table("model_animations",
                                       make_column("id", &ModelAnimationRow::id, primary_key().autoincrement()),
                                       make_column("name", &ModelAnimationRow::name),
                                       make_column("frame_count", &ModelAnimationRow::frameCount),
                                       make_column("frame_rate", &ModelAnimationRow::frameRate)),
                            make_table("maps",
                                       make_column("id", &MapListRow::id, primary_key().autoincrement()),
                                       make_column("path", &MapListRow::path),
                                       make_column("name", &MapListRow::name),
                                       make_column("source", &MapListRow::source),
                                       make_column("size", &MapListRow::size)),
                            make_table("map",
                                       make_column("id", &MapRow::id, primary_key()),
                                       make_column("path", &MapRow::path),
                                       make_column("name", &MapRow::name),
                                       make_column("state", &MapRow::state),
                                       make_column("message", &MapRow::message),
                                       make_column("revision", &MapRow::revision),
                                       make_column("progress", &MapRow::progress),
                                       make_column("width", &MapRow::width),
                                       make_column("height", &MapRow::height),
                                       make_column("border", &MapRow::border),
                                       make_column("playable_x0", &MapRow::playableX0),
                                       make_column("playable_y0", &MapRow::playableY0),
                                       make_column("playable_x1", &MapRow::playableX1),
                                       make_column("playable_y1", &MapRow::playableY1),
                                       make_column("time_of_day", &MapRow::timeOfDay),
                                       make_column("lighting", &MapRow::lighting),
                                       make_column("heights", &MapRow::heights),
                                       make_column("object_count", &MapRow::objectCount),
                                       make_column("model_count", &MapRow::modelCount),
                                       make_column("models_loaded", &MapRow::modelsLoaded),
                                       make_column("model_revision", &MapRow::modelRevision),
                                       make_column("water_r", &MapRow::waterR),
                                       make_column("water_g", &MapRow::waterG),
                                       make_column("water_b", &MapRow::waterB),
                                       make_column("water_a", &MapRow::waterA),
                                       make_column("water_repeat", &MapRow::waterRepeat),
                                       make_column("object_revision", &MapRow::objectRevision),
                                       make_column("undo_count", &MapRow::undoCount),
                                       make_column("redo_count", &MapRow::redoCount),
                                       make_column("edited", &MapRow::edited),
                                       make_column("last_object", &MapRow::lastObject),
                                       make_column("edit_message", &MapRow::editMessage),
                                       make_column("saved_path", &MapRow::savedPath),
                                       make_column("save_conflict", &MapRow::saveConflict),
                                       make_column("save_name", &MapRow::saveName),
                                       make_column("trigger_revision", &MapRow::triggerRevision),
                                       make_column("trigger_errors", &MapRow::triggerErrors),
                                       make_column("polygon_revision", &MapRow::polygonRevision),
                                       make_column("polygon_count", &MapRow::polygonCount),
                                       make_column("last_polygon", &MapRow::lastPolygon),
                                       make_column("properties_revision", &MapRow::propertiesRevision),
                                       make_column("terrain_revision", &MapRow::terrainRevision),
                                       make_column("atlas_revision", &MapRow::atlasRevision)),
                            make_table("map_players",
                                       make_column("id", &MapPlayerRow::id, primary_key().autoincrement()),
                                       make_column("name", &MapPlayerRow::name),
                                       make_column("display_name", &MapPlayerRow::displayName),
                                       make_column("team", &MapPlayerRow::team),
                                       make_column("color", &MapPlayerRow::color),
                                       make_column("neutral", &MapPlayerRow::neutral),
                                       make_column("start", &MapPlayerRow::start)),
                            make_table("map_script_players",
                                       make_column("id", &MapScriptPlayerRow::id, primary_key().autoincrement()),
                                       make_column("side", &MapScriptPlayerRow::side),
                                       make_column("name", &MapScriptPlayerRow::name),
                                       make_column("label", &MapScriptPlayerRow::label),
                                       make_column("display_name", &MapScriptPlayerRow::displayName),
                                       make_column("faction", &MapScriptPlayerRow::faction),
                                       make_column("faction_side", &MapScriptPlayerRow::factionSide),
                                       make_column("human", &MapScriptPlayerRow::human),
                                       make_column("group_count", &MapScriptPlayerRow::groupCount),
                                       make_column("script_count", &MapScriptPlayerRow::scriptCount),
                                       make_column("problem_count", &MapScriptPlayerRow::problemCount),
                                       make_column("role", &MapScriptPlayerRow::role),
                                       make_column("hint", &MapScriptPlayerRow::hint),
                                       make_column("hint_source", &MapScriptPlayerRow::hintSource)),
                            make_table("map_scripts",
                                       make_column("id", &MapScriptRow::id, primary_key().autoincrement()),
                                       make_column("player_id", &MapScriptRow::playerId),
                                       make_column("group_id", &MapScriptRow::groupId),
                                       make_column("kind", &MapScriptRow::kind),
                                       make_column("position", &MapScriptRow::position),
                                       make_column("name", &MapScriptRow::name),
                                       make_column("label", &MapScriptRow::label),
                                       make_column("comment", &MapScriptRow::comment),
                                       make_column("condition_comment", &MapScriptRow::conditionComment),
                                       make_column("action_comment", &MapScriptRow::actionComment),
                                       make_column("active", &MapScriptRow::active),
                                       make_column("one_shot", &MapScriptRow::oneShot),
                                       make_column("easy", &MapScriptRow::easy),
                                       make_column("normal", &MapScriptRow::normal),
                                       make_column("hard", &MapScriptRow::hard),
                                       make_column("subroutine", &MapScriptRow::subroutine),
                                       make_column("delay_seconds", &MapScriptRow::delaySeconds),
                                       make_column("condition_count", &MapScriptRow::conditionCount),
                                       make_column("or_count", &MapScriptRow::orCount),
                                       make_column("action_count", &MapScriptRow::actionCount),
                                       make_column("false_action_count", &MapScriptRow::falseActionCount),
                                       make_column("script_count", &MapScriptRow::scriptCount),
                                       make_column("problem_count", &MapScriptRow::problemCount),
                                       make_column("problem", &MapScriptRow::problem),
                                       make_column("search_text", &MapScriptRow::searchText)),
                            make_table("map_script_lines",
                                       make_column("id", &MapScriptLineRow::id, primary_key().autoincrement()),
                                       make_column("script_id", &MapScriptLineRow::scriptId),
                                       make_column("section", &MapScriptLineRow::section),
                                       make_column("clause", &MapScriptLineRow::clause),
                                       make_column("position", &MapScriptLineRow::position),
                                       make_column("type", &MapScriptLineRow::type),
                                       make_column("internal_name", &MapScriptLineRow::internalName),
                                       make_column("template_name", &MapScriptLineRow::templateName),
                                       make_column("status", &MapScriptLineRow::status),
                                       make_column("note", &MapScriptLineRow::note),
                                       make_column("text", &MapScriptLineRow::text)),
                            make_table("map_script_parts",
                                       make_column("id", &MapScriptPartRow::id, primary_key().autoincrement()),
                                       make_column("line_id", &MapScriptPartRow::lineId),
                                       make_column("position", &MapScriptPartRow::position),
                                       make_column("value", &MapScriptPartRow::value),
                                       make_column("text", &MapScriptPartRow::text),
                                       make_column("parameter_type", &MapScriptPartRow::parameterType),
                                       make_column("raw", &MapScriptPartRow::raw)),
                            make_table("map_script_hints",
                                       make_column("id", &MapScriptHintRow::id, primary_key().autoincrement()),
                                       make_column("player_id", &MapScriptHintRow::playerId),
                                       make_column("script_id", &MapScriptHintRow::scriptId),
                                       make_column("topic", &MapScriptHintRow::topic),
                                       make_column("text", &MapScriptHintRow::text),
                                       make_column("source", &MapScriptHintRow::source)),
                            make_table("map_trigger_categories",
                                       make_column("id", &MapTriggerCategoryRow::id, primary_key().autoincrement()),
                                       make_column("position", &MapTriggerCategoryRow::position),
                                       make_column("name", &MapTriggerCategoryRow::name),
                                       make_column("trigger_count", &MapTriggerCategoryRow::triggerCount),
                                       make_column("purple", &MapTriggerCategoryRow::purple)),
                            make_table("map_triggers",
                                       make_column("id", &MapTriggerRow::id, primary_key().autoincrement()),
                                       make_column("position", &MapTriggerRow::position),
                                       make_column("name", &MapTriggerRow::name),
                                       make_column("category", &MapTriggerRow::category),
                                       make_column("enabled", &MapTriggerRow::enabled),
                                       make_column("initially_on", &MapTriggerRow::initiallyOn),
                                       make_column("comment", &MapTriggerRow::comment),
                                       make_column("text", &MapTriggerRow::text),
                                       make_column("error_count", &MapTriggerRow::errorCount),
                                       make_column("failed", &MapTriggerRow::failed),
                                       make_column("purple", &MapTriggerRow::purple),
                                       make_column("event_count", &MapTriggerRow::eventCount),
                                       make_column("condition_count", &MapTriggerRow::conditionCount),
                                       make_column("action_count", &MapTriggerRow::actionCount)),
                            make_table("map_trigger_lines",
                                       make_column("id", &MapTriggerLineRow::id, primary_key().autoincrement()),
                                       make_column("trigger_id", &MapTriggerLineRow::triggerId),
                                       make_column("position", &MapTriggerLineRow::position),
                                       make_column("section", &MapTriggerLineRow::section),
                                       make_column("kind", &MapTriggerLineRow::kind),
                                       make_column("path", &MapTriggerLineRow::path),
                                       make_column("drop_path", &MapTriggerLineRow::dropPath),
                                       make_column("add_path", &MapTriggerLineRow::addPath),
                                       make_column("depth", &MapTriggerLineRow::depth),
                                       make_column("enabled", &MapTriggerLineRow::enabled),
                                       make_column("text", &MapTriggerLineRow::text),
                                       make_column("phrase", &MapTriggerLineRow::phrase),
                                       make_column("error", &MapTriggerLineRow::error),
                                       make_column("run_error", &MapTriggerLineRow::runError),
                                       make_column("help", &MapTriggerLineRow::help)),
                            make_table("map_trigger_parts",
                                       make_column("id", &MapTriggerPartRow::id, primary_key().autoincrement()),
                                       make_column("line_id", &MapTriggerPartRow::lineId),
                                       make_column("position", &MapTriggerPartRow::position),
                                       make_column("text", &MapTriggerPartRow::text),
                                       make_column("path", &MapTriggerPartRow::path),
                                       make_column("value_type", &MapTriggerPartRow::valueType),
                                       make_column("slot", &MapTriggerPartRow::slot),
                                       make_column("text_form", &MapTriggerPartRow::textForm),
                                       make_column("depth", &MapTriggerPartRow::depth),
                                       make_column("help", &MapTriggerPartRow::help)),
                            make_table("map_trigger_errors",
                                       make_column("id", &MapTriggerErrorRow::id, primary_key().autoincrement()),
                                       make_column("trigger_id", &MapTriggerErrorRow::triggerId),
                                       make_column("subject", &MapTriggerErrorRow::subject),
                                       make_column("line_path", &MapTriggerErrorRow::linePath),
                                       make_column("line", &MapTriggerErrorRow::line),
                                       make_column("column", &MapTriggerErrorRow::column),
                                       make_column("length", &MapTriggerErrorRow::length),
                                       make_column("message", &MapTriggerErrorRow::message)),
                            make_table("map_trigger_run_errors",
                                       make_column("id", &MapTriggerRunErrorRow::id, primary_key().autoincrement()),
                                       make_column("trigger_id", &MapTriggerRunErrorRow::triggerId),
                                       make_column("line_id", &MapTriggerRunErrorRow::lineId),
                                       make_column("trigger_name", &MapTriggerRunErrorRow::triggerName),
                                       make_column("subject", &MapTriggerRunErrorRow::subject),
                                       make_column("line_path", &MapTriggerRunErrorRow::linePath),
                                       make_column("line", &MapTriggerRunErrorRow::line),
                                       make_column("column", &MapTriggerRunErrorRow::column),
                                       make_column("length", &MapTriggerRunErrorRow::length),
                                       make_column("frame", &MapTriggerRunErrorRow::frame),
                                       make_column("kind", &MapTriggerRunErrorRow::kind),
                                       make_column("message", &MapTriggerRunErrorRow::message)),
                            make_table("map_trigger_variables",
                                       make_column("id", &MapTriggerVariableRow::id, primary_key().autoincrement()),
                                       make_column("position", &MapTriggerVariableRow::position),
                                       make_column("name", &MapTriggerVariableRow::name),
                                       make_column("type", &MapTriggerVariableRow::type),
                                       make_column("initial_value", &MapTriggerVariableRow::initialValue),
                                       make_column("error", &MapTriggerVariableRow::error),
                                       make_column("purple", &MapTriggerVariableRow::purple)),
                            make_table("map_predefined_variables",
                                       make_column("id", &MapPredefinedVariableRow::id, primary_key().autoincrement()),
                                       make_column("name", &MapPredefinedVariableRow::name),
                                       make_column("display_name", &MapPredefinedVariableRow::displayName),
                                       make_column("reference", &MapPredefinedVariableRow::reference),
                                       make_column("label", &MapPredefinedVariableRow::label),
                                       make_column("value_type", &MapPredefinedVariableRow::valueType),
                                       make_column("default_value", &MapPredefinedVariableRow::defaultValue),
                                       make_column("initial_value", &MapPredefinedVariableRow::initialValue),
                                       make_column("error", &MapPredefinedVariableRow::error),
                                       make_column("purple", &MapPredefinedVariableRow::purple)),
                            make_table("trigger_functions",
                                       make_column("id", &TriggerFunctionRow::id, primary_key().autoincrement()),
                                       make_column("function_id", &TriggerFunctionRow::functionId),
                                       make_column("kind", &TriggerFunctionRow::kind),
                                       make_column("category", &TriggerFunctionRow::category),
                                       make_column("name", &TriggerFunctionRow::name),
                                       make_column("phrase", &TriggerFunctionRow::phrase),
                                       make_column("hint", &TriggerFunctionRow::hint),
                                       make_column("help", &TriggerFunctionRow::help),
                                       make_column("parameter_types", &TriggerFunctionRow::parameterTypes),
                                       make_column("return_type", &TriggerFunctionRow::returnType),
                                       make_column("default_text", &TriggerFunctionRow::defaultText),
                                       make_column("games", &TriggerFunctionRow::games)),
                            make_table("map_trigger_presets",
                                       make_column("id", &MapTriggerPresetRow::id, primary_key().autoincrement()),
                                       make_column("value_type", &MapTriggerPresetRow::valueType),
                                       make_column("label", &MapTriggerPresetRow::label),
                                       make_column("text_form", &MapTriggerPresetRow::textForm)),
                            make_table("map_trigger_apply",
                                       make_column("id", &MapTriggerApplyRow::id, primary_key()),
                                       make_column("serial", &MapTriggerApplyRow::serial),
                                       make_column("trigger_name", &MapTriggerApplyRow::triggerName),
                                       make_column("ok", &MapTriggerApplyRow::ok),
                                       make_column("line", &MapTriggerApplyRow::line),
                                       make_column("column", &MapTriggerApplyRow::column),
                                       make_column("length", &MapTriggerApplyRow::length),
                                       make_column("message", &MapTriggerApplyRow::message)),
                            make_table("map_textures",
                                       make_column("id", &MapTextureRow::id, primary_key().autoincrement()),
                                       make_column("name", &MapTextureRow::name),
                                       make_column("width", &MapTextureRow::width),
                                       make_column("height", &MapTextureRow::height),
                                       make_column("rgba", &MapTextureRow::rgba)),
                            make_table("map_terrain",
                                       make_column("id", &MapTerrainRow::id, primary_key().autoincrement()),
                                       make_column("x", &MapTerrainRow::x),
                                       make_column("y", &MapTerrainRow::y),
                                       make_column("vertices", &MapTerrainRow::vertices),
                                       make_column("indices", &MapTerrainRow::indices),
                                       make_column("revision", &MapTerrainRow::revision),
                                       make_column("impassable_indices", &MapTerrainRow::impassableIndices)),
                            make_table("map_terrain_data",
                                       make_column("id", &MapTerrainDataRow::id, primary_key()),
                                       make_column("height_map_version", &MapTerrainDataRow::heightMapVersion),
                                       make_column("blend_tile_version", &MapTerrainDataRow::blendTileVersion),
                                       make_column("bitmap_tile_count", &MapTerrainDataRow::bitmapTileCount),
                                       make_column("blend_tile_count", &MapTerrainDataRow::blendTileCount),
                                       make_column("cliff_info_count", &MapTerrainDataRow::cliffInfoCount),
                                       make_column("edge_tile_count", &MapTerrainDataRow::edgeTileCount),
                                       make_column("repaired_indices", &MapTerrainDataRow::repairedIndices),
                                       make_column("stored_cliff_cells", &MapTerrainDataRow::storedCliffCells),
                                       make_column("rule_cliff_cells", &MapTerrainDataRow::ruleCliffCells),
                                       make_column("painted_cells", &MapTerrainDataRow::paintedCells),
                                       make_column("tile_indexes", &MapTerrainDataRow::tileIndexes),
                                       make_column("blend_tile_indexes", &MapTerrainDataRow::blendTileIndexes),
                                       make_column("extra_blend_indexes", &MapTerrainDataRow::extraBlendTileIndexes),
                                       make_column("cliff_info_indexes", &MapTerrainDataRow::cliffInfoIndexes),
                                       make_column("cell_cliff_state", &MapTerrainDataRow::cellCliffState),
                                       make_column("blend_tile_tiles", &MapTerrainDataRow::blendTileTiles),
                                       make_column("cliff_info_tiles", &MapTerrainDataRow::cliffInfoTiles)),
                            make_table("map_terrain_classes",
                                       make_column("id", &MapTerrainClassRow::id, primary_key().autoincrement()),
                                       make_column("position", &MapTerrainClassRow::position),
                                       make_column("edge", &MapTerrainClassRow::edge),
                                       make_column("name", &MapTerrainClassRow::name),
                                       make_column("first_tile", &MapTerrainClassRow::firstTile),
                                       make_column("num_tiles", &MapTerrainClassRow::numTiles),
                                       make_column("width", &MapTerrainClassRow::width),
                                       make_column("cells", &MapTerrainClassRow::cells)),
                            make_table("map_terrain_boundaries",
                                       make_column("id", &MapTerrainBoundaryRow::id, primary_key().autoincrement()),
                                       make_column("position", &MapTerrainBoundaryRow::position),
                                       make_column("x", &MapTerrainBoundaryRow::x),
                                       make_column("y", &MapTerrainBoundaryRow::y)),
                            make_table("map_texture_usage",
                                       make_column("id", &MapTextureUsageRow::id, primary_key()),
                                       make_column("source_tiles", &MapTextureUsageRow::sourceTiles),
                                       make_column("texture_classes", &MapTextureUsageRow::textureClasses),
                                       make_column("atlas_slots", &MapTextureUsageRow::atlasSlots),
                                       make_column("atlas_area", &MapTextureUsageRow::atlasArea),
                                       make_column("atlas_area_total", &MapTextureUsageRow::atlasAreaTotal),
                                       make_column("atlas_percent", &MapTextureUsageRow::atlasPercent),
                                       make_column("atlas_fits", &MapTextureUsageRow::atlasFits),
                                       make_column("blend_tiles", &MapTextureUsageRow::blendTiles),
                                       make_column("closest_limit", &MapTextureUsageRow::closestLimit),
                                       make_column("closest_percent", &MapTextureUsageRow::closestPercent),
                                       make_column("closest_note", &MapTextureUsageRow::closestNote),
                                       make_column("revision", &MapTextureUsageRow::revision)),
                            make_table("map_texture_refusals",
                                       make_column("id", &MapTextureRefusalRow::id, primary_key().autoincrement()),
                                       make_column("name", &MapTextureRefusalRow::name),
                                       make_column("texture_limit", &MapTextureRefusalRow::textureLimit),
                                       make_column("note", &MapTextureRefusalRow::note)),
                            make_table("map_water",
                                       make_column("id", &MapWaterRow::id, primary_key().autoincrement()),
                                       make_column("name", &MapWaterRow::name),
                                       make_column("river", &MapWaterRow::river),
                                       make_column("height", &MapWaterRow::height),
                                       make_column("vertices", &MapWaterRow::vertices),
                                       make_column("indices", &MapWaterRow::indices)),
                            make_table("map_objects",
                                       make_column("id", &MapObjectRow::id, primary_key()),
                                       make_column("template_name", &MapObjectRow::templateName),
                                       make_column("kind", &MapObjectRow::kind),
                                       make_column("x", &MapObjectRow::x),
                                       make_column("y", &MapObjectRow::y),
                                       make_column("z", &MapObjectRow::z),
                                       make_column("height", &MapObjectRow::height),
                                       make_column("angle", &MapObjectRow::angle),
                                       make_column("flags", &MapObjectRow::flags),
                                       make_column("model_id", &MapObjectRow::modelId),
                                       make_column("owner", &MapObjectRow::owner),
                                       make_column("color", &MapObjectRow::color),
                                       make_column("start", &MapObjectRow::start),
                                       make_column("scale", &MapObjectRow::scale),
                                       make_column("tint_r", &MapObjectRow::tintR),
                                       make_column("tint_g", &MapObjectRow::tintG),
                                       make_column("tint_b", &MapObjectRow::tintB),
                                       make_column("side", &MapObjectRow::side, default_value("")),
                                       make_column("hidden", &MapObjectRow::hidden, default_value(false))),
                            make_table("map_object_properties",
                                       make_column("id", &MapPropertyRow::id, primary_key().autoincrement()),
                                       make_column("object_id", &MapPropertyRow::objectId),
                                       make_column("key", &MapPropertyRow::key),
                                       make_column("type", &MapPropertyRow::type),
                                       make_column("value", &MapPropertyRow::value)),
                            make_table("map_models",
                                       make_column("id", &MapModelRow::id, primary_key()),
                                       make_column("name", &MapModelRow::name),
                                       make_column("state", &MapModelRow::state),
                                       make_column("message", &MapModelRow::message),
                                       make_column("min_x", &MapModelRow::minX),
                                       make_column("min_y", &MapModelRow::minY),
                                       make_column("min_z", &MapModelRow::minZ),
                                       make_column("max_x", &MapModelRow::maxX),
                                       make_column("max_y", &MapModelRow::maxY),
                                       make_column("max_z", &MapModelRow::maxZ)),
                            make_table("map_model_parts",
                                       make_column("id", &MapModelPartRow::id, primary_key().autoincrement()),
                                       make_column("model_id", &MapModelPartRow::modelId),
                                       make_column("texture", &MapModelPartRow::texture),
                                       make_column("blend", &MapModelPartRow::blend),
                                       make_column("house_color", &MapModelPartRow::houseColor),
                                       make_column("two_sided", &MapModelPartRow::twoSided),
                                       make_column("vertices", &MapModelPartRow::vertices),
                                       make_column("indices", &MapModelPartRow::indices)),
                            make_table("map_model_textures",
                                       make_column("id", &MapModelTextureRow::id, primary_key().autoincrement()),
                                       make_column("name", &MapModelTextureRow::name),
                                       make_column("width", &MapModelTextureRow::width),
                                       make_column("height", &MapModelTextureRow::height),
                                       make_column("rgba", &MapModelTextureRow::rgba)),
                            make_table("map_warnings",
                                       make_column("id", &MapWarningRow::id, primary_key().autoincrement()),
                                       make_column("text", &MapWarningRow::text)),
                            make_table("map_editor",
                                       make_column("id", &MapEditorRow::id, primary_key()),
                                       make_column("tool", &MapEditorRow::tool),
                                       make_column("template_name", &MapEditorRow::templateName),
                                       make_column("road_type", &MapEditorRow::roadType),
                                       make_column("team", &MapEditorRow::team),
                                       make_column("angle", &MapEditorRow::angle),
                                       make_column("picker", &MapEditorRow::picker),
                                       make_column("pending", &MapEditorRow::pending),
                                       make_column("pending_x", &MapEditorRow::pendingX),
                                       make_column("pending_y", &MapEditorRow::pendingY),
                                       make_column("road_start", &MapEditorRow::roadStart),
                                       make_column("road_x", &MapEditorRow::roadX),
                                       make_column("road_y", &MapEditorRow::roadY),
                                       make_column("gesture", &MapEditorRow::gesture),
                                       make_column("drag_dx", &MapEditorRow::dragX),
                                       make_column("drag_dy", &MapEditorRow::dragY),
                                       make_column("note", &MapEditorRow::note),
                                       make_column("note_kind", &MapEditorRow::noteKind),
                                       make_column("note_serial", &MapEditorRow::noteSerial),
                                       make_column("selection_revision", &MapEditorRow::selectionRevision),
                                       make_column("selection_count", &MapEditorRow::selectionCount),
                                       make_column("clipboard_count", &MapEditorRow::clipboardCount),
                                       make_column("polygons_shown", &MapEditorRow::polygonsShown),
                                       make_column("polygons_visible", &MapEditorRow::polygonsVisible),
                                       make_column("polygon_selected", &MapEditorRow::polygonSelected),
                                       make_column("polygon", &MapEditorRow::polygon),
                                       make_column("polygon_point", &MapEditorRow::polygonPoint),
                                       make_column("polygon_press_x", &MapEditorRow::polygonPressX),
                                       make_column("polygon_press_y", &MapEditorRow::polygonPressY),
                                       make_column("draft_count", &MapEditorRow::draftCount),
                                       make_column("water_areas_visible", &MapEditorRow::waterAreasVisible),
                                       make_column("water_mode", &MapEditorRow::waterMode),
                                       make_column("water_height", &MapEditorRow::waterHeight),
                                       make_column("brush_shape", &MapEditorRow::brushShape),
                                       make_column("brush_width", &MapEditorRow::brushWidth),
                                       make_column("brush_feather", &MapEditorRow::brushFeather),
                                       make_column("height_strength", &MapEditorRow::heightStrength),
                                       make_column("height_target", &MapEditorRow::heightTarget),
                                       make_column("smooth_rate", &MapEditorRow::smoothRate),
                                       make_column("smooth_radius", &MapEditorRow::smoothRadius),
                                       make_column("ramp_width", &MapEditorRow::rampWidth),
                                       make_column("ramp_active", &MapEditorRow::rampActive),
                                       make_column("ramp_x0", &MapEditorRow::rampX0),
                                       make_column("ramp_y0", &MapEditorRow::rampY0),
                                       make_column("ramp_x1", &MapEditorRow::rampX1),
                                       make_column("ramp_y1", &MapEditorRow::rampY1),
                                       make_column("texture", &MapEditorRow::texture),
                                       make_column("passability_mode", &MapEditorRow::passabilityMode),
                                       make_column("passability_shown", &MapEditorRow::passabilityShown),
                                       make_column("passability_visible", &MapEditorRow::passabilityVisible),
                                       make_column("side_shown", &MapEditorRow::sideShown, default_value("")),
                                       make_column("revision", &MapEditorRow::revision)),
                            make_table("map_selection",
                                       make_column("id", &MapSelectionRow::id, primary_key().autoincrement()),
                                       make_column("object_id", &MapSelectionRow::objectId)),
                            make_table("map_polygons",
                                       make_column("id", &MapPolygonRow::id, primary_key().autoincrement()),
                                       make_column("trigger_id", &MapPolygonRow::triggerId),
                                       make_column("position", &MapPolygonRow::position),
                                       make_column("name", &MapPolygonRow::name),
                                       make_column("layer", &MapPolygonRow::layer),
                                       make_column("kind", &MapPolygonRow::kind),
                                       make_column("water", &MapPolygonRow::water),
                                       make_column("river", &MapPolygonRow::river),
                                       make_column("river_start", &MapPolygonRow::riverStart),
                                       make_column("point_count", &MapPolygonRow::pointCount),
                                       make_column("added", &MapPolygonRow::added),
                                       make_column("changed", &MapPolygonRow::changed),
                                       make_column("x0", &MapPolygonRow::x0),
                                       make_column("y0", &MapPolygonRow::y0),
                                       make_column("x1", &MapPolygonRow::x1),
                                       make_column("y1", &MapPolygonRow::y1),
                                       make_column("indices", &MapPolygonRow::indices)),
                            make_table("map_polygon_points",
                                       make_column("id", &MapPolygonPointRow::id, primary_key().autoincrement()),
                                       make_column("trigger_id", &MapPolygonPointRow::triggerId),
                                       make_column("position", &MapPolygonPointRow::position),
                                       make_column("x", &MapPolygonPointRow::x),
                                       make_column("y", &MapPolygonPointRow::y),
                                       make_column("z", &MapPolygonPointRow::z)),
                            make_table("map_polygon_draft",
                                       make_column("id", &MapPolygonDraftRow::id, primary_key().autoincrement()),
                                       make_column("x", &MapPolygonDraftRow::x),
                                       make_column("y", &MapPolygonDraftRow::y)),
                            make_table("polygon_trigger_terms",
                                       make_column("id", &PolygonTriggerTermRow::id, primary_key().autoincrement()),
                                       make_column("term", &PolygonTriggerTermRow::term),
                                       make_column("title", &PolygonTriggerTermRow::title),
                                       make_column("help", &PolygonTriggerTermRow::help)),
                            make_table("map_properties",
                                       make_column("id", &MapPropertiesRow::id, primary_key()),
                                       make_column("map_name", &MapPropertiesRow::mapName),
                                       make_column("list_name", &MapPropertiesRow::listName),
                                       make_column("list_name_source", &MapPropertiesRow::listNameSource),
                                       make_column("start_positions", &MapPropertiesRow::startPositions),
                                       make_column("purple", &MapPropertiesRow::purple)),
                            // The open map's slot rules (LayerFiles, END map's map_slots and map_rules), the same
                            // columns as in the END map file, and what SlotRulesCheck says of them.
                            make_table("map_slot_rules",
                                       make_column("position", &end_map::MapSlotRow::position, primary_key()),
                                       make_column("controller", &end_map::MapSlotRow::controller),
                                       make_column("controller_locked", &end_map::MapSlotRow::controllerLocked),
                                       make_column("factions", &end_map::MapSlotRow::factions),
                                       make_column("faction_hidden", &end_map::MapSlotRow::factionHidden),
                                       make_column("difficulty", &end_map::MapSlotRow::difficulty),
                                       make_column("difficulty_locked", &end_map::MapSlotRow::difficultyLocked),
                                       make_column("start_positions", &end_map::MapSlotRow::startPositions),
                                       make_column("teams", &end_map::MapSlotRow::teams),
                                       make_column("starting_objects", &end_map::MapSlotRow::startingObjects),
                                       make_column("starting_money",
                                                   &end_map::MapSlotRow::startingMoney,
                                                   default_value(""))),
                            make_table("map_rules",
                                       make_column("key", &end_map::MapRuleRow::key, primary_key()),
                                       make_column("value", &end_map::MapRuleRow::value)),
                            make_table("map_slot_rules_check",
                                       make_column("id", &MapSlotRulesCheckRow::id, primary_key()),
                                       make_column("problem", &MapSlotRulesCheckRow::problem)),
                            make_table("map_world_info",
                                       make_column("id", &MapWorldInfoRow::id, primary_key().autoincrement()),
                                       make_column("position", &MapWorldInfoRow::position),
                                       make_column("key", &MapWorldInfoRow::key),
                                       make_column("type", &MapWorldInfoRow::type),
                                       make_column("value", &MapWorldInfoRow::value)),
                            make_table("map_strings",
                                       make_column("id", &MapStringEntryRow::id, primary_key().autoincrement()),
                                       make_column("position", &MapStringEntryRow::position),
                                       make_column("label", &MapStringEntryRow::label),
                                       make_column("text", &MapStringEntryRow::text),
                                       make_column("game_label", &MapStringEntryRow::gameLabel),
                                       make_column("used_by", &MapStringEntryRow::usedBy)),
                            make_table("editor_terms",
                                       make_column("id", &EditorTermRow::id, primary_key().autoincrement()),
                                       make_column("subject", &EditorTermRow::subject),
                                       make_column("term", &EditorTermRow::term),
                                       make_column("title", &EditorTermRow::title),
                                       make_column("help", &EditorTermRow::help)),
                            make_table("map_links",
                                       make_column("id", &MapLinkRow::id, primary_key().autoincrement()),
                                       make_column("kind", &MapLinkRow::kind),
                                       make_column("from_id", &MapLinkRow::fromId),
                                       make_column("to_id", &MapLinkRow::toId)),
                            make_table("road_types",
                                       make_column("id", &RoadTypeRow::id, primary_key().autoincrement()),
                                       make_column("name", &RoadTypeRow::name),
                                       make_column("bridge", &RoadTypeRow::bridge)),
                            make_table("factions",
                                       make_column("id", &FactionRow::id, primary_key().autoincrement()),
                                       make_column("name", &FactionRow::name),
                                       make_column("side", &FactionRow::side)),
                            make_table("terrain_textures",
                                       make_column("id", &TerrainTextureRow::id, primary_key().autoincrement()),
                                       make_column("name", &TerrainTextureRow::name),
                                       make_column("texture", &TerrainTextureRow::texture),
                                       make_column("terrain_class", &TerrainTextureRow::terrainClass),
                                       make_column("blend_edges", &TerrainTextureRow::blendEdges),
                                       make_column("restrict_construction", &TerrainTextureRow::restrictConstruction),
                                       make_column("available", &TerrainTextureRow::available),
                                       make_column("tiles", &TerrainTextureRow::tiles),
                                       make_column("tile_width", &TerrainTextureRow::tileWidth),
                                       make_column("color", &TerrainTextureRow::color),
                                       make_column("thumbnail", &TerrainTextureRow::thumbnail),
                                       make_column("help", &TerrainTextureRow::help)),
                            make_table("new_map",
                                       make_column("id", &NewMapRow::id, primary_key()),
                                       make_column("width", &NewMapRow::width),
                                       make_column("height", &NewMapRow::height),
                                       make_column("border", &NewMapRow::border),
                                       make_column("base_height", &NewMapRow::baseHeight),
                                       make_column("texture", &NewMapRow::texture),
                                       make_column("start_positions", &NewMapRow::startPositions),
                                       make_column("water_height", &NewMapRow::waterHeight),
                                       make_column("sides", &NewMapRow::sides),
                                       make_column("largest_side", &NewMapRow::largestSide),
                                       make_column("size_presets", &NewMapRow::sizePresets),
                                       make_column("transfer_limit", &NewMapRow::transferLimit)),
                            make_table("player_colors",
                                       make_column("id", &PlayerColorRow::id, primary_key().autoincrement()),
                                       make_column("idx", &PlayerColorRow::index),
                                       make_column("name", &PlayerColorRow::name),
                                       make_column("rgb", &PlayerColorRow::rgb)),
                            make_table("play",
                                       make_column("id", &PlayRow::id, primary_key()),
                                       make_column("app", &PlayRow::app),
                                       make_column("app_resolved", &PlayRow::appResolved),
                                       make_column("faction", &PlayRow::faction),
                                       make_column("color", &PlayRow::color),
                                       make_column("ai_count", &PlayRow::aiCount),
                                       make_column("ai_difficulty", &PlayRow::aiDifficulty),
                                       make_column("start_position", &PlayRow::startPosition),
                                       make_column("state", &PlayRow::state),
                                       make_column("message", &PlayRow::message),
                                       make_column("map_path", &PlayRow::mapPath),
                                       make_column("command", &PlayRow::command),
                                       make_column("log_path", &PlayRow::logPath),
                                       make_column("pid", &PlayRow::pid),
                                       make_column("exit_code", &PlayRow::exitCode),
                                       make_column("runs", &PlayRow::runs),
                                       make_column("revision", &PlayRow::revision)));
    }

    using Storage = decltype(makeStorage(""));
}
