#ifndef END_EDITOR_CORE_C_H
#define END_EDITOR_CORE_C_H

/* C ABI of the END editor core. One core per process.
 *
 * OUTBOUND (core -> client): the SQLite file at end_editor_db_path(). The core is its only writer;
 * the client opens its own read connection and reads it each tick. Tables:
 *   status  (one row, id = 1): state ("idle" | "loading" | "ready" | "error"), message, game_dir,
 *           object_count, revision (grows by one on every change, so a client can skip re-reading),
 *           map_list_revision (grows when only the maps table was listed again), end_maps_note (why
 *           maps has none of END's official maps, "" when it has them)
 *   objects: one row per object template of the opened game
 *   warnings: problems found while reading the game data
 *   model   (one row, id = 1): the model in the preview: name, state, message, revision,
 *           bone_count, animation, frame_count, frame_rate, pose (frame_count * bone_count
 *           column-major 4x4 float matrices), visible (one byte per frame and bone), bounds
 *   model_parts: pieces of the model with one texture each: vertices (36-byte records: position,
 *           normal, uv, uint32 bone), indices (uint32 triangle list), hidden, two_sided, blend,
 *           house_color
 *   model_bones, model_textures (RGBA8, rows top to bottom), model_animations
 *   maps    : the maps of the opened game (.map and .endmap in its archives and loose Maps folders),
 *           END's official maps (the EndMaps*.big of the game chosen for Play, else of end.game) and
 *           the maps of the user maps folder (maps.user): path, name, source; two maps of one
 *           name carry where they are in it ("Bay of Pigs (Official)", "Bay of Pigs (My map)")
 *   map     (one row, id = 1): the open map: path, name, state, message, revision, progress (0..1
 *           while it is "loading": it and the message change without a new revision), size, border,
 *           playable area, lighting, heights, object/model counts, model_revision (grows while
 *           the map's models load after it is "ready"), water color; editing: object_revision
 *           (grows when map_objects changes), undo_count, redo_count, edited, last_object (what
 *           the last edit, undo or redo changed), edit_message, saved_path, save_name (the name
 *           Save As offers: "<name> (my edit)" for one of END's official maps, they open read only)
 *   map_players: players of the map's SidesList with their default team (what map.place takes)
 *           terrain_revision (grows when the ground changed: the map_terrain rows built again carry it
 *           as their revision, heights is the ground as it is now)
 *   map_textures ("terrain" atlas, "water"), map_terrain (mesh chunks), map_water, map_objects
 *           (with height above the ground; start: a start waypoint's number, its color that start
 *           position's, also the color of the objects it owns), map_object_properties, map_models, map_model_parts
 *           (bind pose), map_model_textures, map_warnings
 *   map_editor (one row, id = 1): what the user is doing (src/map_editor.h): tool, template_name,
 *           road_type, team, angle, picker (show the object picker), pending (a right click
 *           waiting for an object), road_start, gesture and drag_dx/dy (a mouse press in progress),
 *           note and note_kind (what to tell the user; it stays until the next note or map change),
 *           selection_revision, clipboard_count, revision
 *   map_selection: the selected objects in order; map_links: waypoint links and road and bridge
 *           segments (two object ids); road_types: Roads.ini's road and bridge types
 * Column details: src/storage.h.
 *
 * INBOUND (client -> core): commands through end_editor_send(), one line of text each: the name,
 * then its arguments, separated by tabs. Inside an argument a line break is written \n, a tab \t
 * and a backslash \\ (a Windows path "C:\\Maps\\x.endmap", a trigger's text "trigger \"T\" {\n...");
 * any other backslash, and a line break as it is, is refused (error:bad_argument, the note says
 * what to write). The escapes are decoded once, when the command is read (src/commands.h,
 * CommandArgumentCodec), so the core works with the plain text; a client escapes every argument
 * it sends (macOS editorCommand, Windows CommandText.Of). The agent server takes the same lines.
 *   "game.open\t<Zero Hour folder>[\t<base Generals folder>]"
 *       the base game's archives hold most of the models; the first folder wins on clashes
 *   "model.open\t<model name>"        e.g. the Model of an object ("AVLeopard")
 *   "model.animation\t<name>"         one of model_animations, or "" for the bind pose
 *   "map.open\t<path>"                a path from maps ("maps/x/x.map"), a .map file on disk, or an END
 *                                     map (.endmap: its chunks, map.ini and strings are inside it)
 *   "maps.user\t<folder>"             the game's user Maps folder (<folder>/<name>/<name>.map), listed
 *                                     in maps; send it before game.open or any time after
 *   "end.game\t<app>"                 END next to the editor (<END>\Game beside <END>\Editor, END.app
 *                                     beside the editor or in /Applications): the default game app and
 *                                     where END's official maps are; send it before game.open
 *   "map.place\t<template>\t<x>\t<y>\t<angle>\t<team>"   a new object on the ground (world units,
 *                                     radians), owned by a team (map_players.team)
 *   "map.move\t<id>\t<x>\t<y>", "map.rotate\t<id>\t<angle>", "map.delete\t<id>"   (map_objects ids)
 *   "map.undo", "map.redo"
 *   "map.save\t<file.endmap>"         writes the map with its edits as an END map: one file with the EA
 *                                     .map bytes (every chunk it did not change byte for byte), map.ini,
 *                                     map.str and the preview inside; never into the game folders. Save
 *                                     always writes an END map: a <file> not ending in .endmap (an EA
 *                                     .map) is refused (error:bad_argument). An opened .endmap is the
 *                                     map's saved_path (Save writes over it), an opened EA map and
 *                                     END's official maps (EndMaps*.big) have none. No save but over
 *                                     saved_path takes an official map's name (edit_message says why)
 *   "map.save_as\t<name>[\treplace]"  <user Maps>/<name>/<name>.endmap (map_row.save_conflict until
 *                                     "replace")
 *   Input, as the client sees it (<x> <y>: the ground point under the cursor, both empty when it is
 *   off the map; <hits>: ids of the objects under the cursor, nearest first, comma separated):
 *   "map.press\t<x>\t<y>\t<modifiers>\t<hits>[\t<pick radius>]"   left button down; modifiers:
 *                                     shift,alt,cmd; pick radius: a few view pixels at the cursor in
 *                                     world units, what counts as on a polygon trigger's point or edge
 *   "map.drag\t<x>\t<y>", "map.release\t<ids inside the rubber band>"
 *   "map.click_right\t<x>\t<y>\t<hits>[\t<pick radius>]"  (also ⌃-click)
 *   "edit.delete", "edit.rotate\t<degrees>", "edit.copy", "edit.paste[\t<x>\t<y>]", "edit.duplicate",
 *   "edit.cancel", "edit.select_all"
 *   Tool: "placement.object", "placement.template\t<name>", "placement.waypoint",
 *   "placement.road[\t<type>]", "placement.bridge[\t<type>]", "placement.owner\t<team>",
 *   "placement.angle\t<degrees>", "placement.pick", "placement.cancel", "note.clear"
 *   Inspector (the whole selection, one undo step): "selection.set\t<ids>", "selection.owner\t<team>",
 *   "selection.height\t<z>", "selection.angle\t<degrees>",
 *   "selection.property\t<key>\t<bool|int|real|string|unicode>\t<value>", "selection.unset\t<key>",
 *   "waypoint.link"
 *   The open map's polygon triggers (README "step 12"; the engine's PolygonTrigger; <id> its id in
 *   the map, <points> "x,y;x,y;x,y" world units; one undo step each): "polygon.create\t<name>\t<points>"
 *   ("" names it "Area <id>"), "polygon.points\t<id>\t<points>", "polygon.move_point\t<id>\t<index>\t<x>\t<y>",
 *   "polygon.insert_point\t<id>\t<index>\t<x>\t<y>", "polygon.delete_point\t<id>\t<index>",
 *   "polygon.move\t<id>\t<dx>\t<dy>", "polygon.rename\t<id>\t<name>", "polygon.delete\t<id>",
 *   "polygon.select[\t<id>[\t<point>]]", "polygon.show\t<1|0>" (the layer), "polygon.close" (the
 *   polygon tool's points made into one), "placement.polygon" (the tool: right clicks add points);
 *   tables map_polygons, map_polygon_points, map_polygon_draft, polygon_trigger_terms;
 *   map.polygon_revision grows when they change
 *   The open map's water (README "step 15"; a water area is a polygon trigger with the water flag and
 *   its height on every point, whole world units; one undo step each): "water.area\t<name>\t<height>\t
 *   <polygon:x,y;x,y;x,y | rect:x0,y0,x1,y1>" (made, or the outline and height of the water area of that
 *   name replaced; "" names it "Water Area <id>"), "water.fill\t<name>\t<x>,<y>\t<height>[\t<spacing>]"
 *   (WorldBuilder's fill: the outline traced where the water meets the ground), "water.height\t<name>\t
 *   <height>"; heights 0..159.375; the water tool "terrain.tool\twater" (right clicks add points of a
 *   water area, or fill), "water.mode\t<area|fill>", "water.tool_height\t<height>" (map_editor's
 *   water_areas_visible, water_mode, water_height)
 *   A new map (README "step 16"; END-TERRAIN-EDITOR-DESIGN.md T1): "map.new\t<name>\t<width>\t<height>\t
 *   <border>\t<base height>\t<texture>\t<start positions 2..8>[\treplace]" (playable cells, border cells on each
 *   side, world units 0..159.375, a Terrain.ini type; written as <user Maps>/<name>/<name>.endmap with the game's
 *   defaults, the skirmish sides and WorldBuilder's Default Water, then opened; error:map_exists without
 *   replace, error:unknown_texture, error:no_user_maps; sizes over the 16 MB .endmap transfer limit refused);
 *   start positions (the waypoints Player_<n>_Start, one undo step each): "map.start\t<n>\t<x>,<y>" (moves it, or
 *   places the next number), "map.starts\t<count 0..8>"; tables terrain_textures, new_map; Save and Play of a map
 *   of fewer than two start positions leave a note of kind "warning"
 *   The heights (README "step 17"; END-TERRAIN-EDITOR-DESIGN.md T2; WorldBuilder's tools in integers, every
 *   changed sample's four cells get their passability bit by the engine's rule): the height tools
 *   "terrain.tool	<raise|lower|plateau|smooth|ramp>" (a map.press on the ground starts a stroke, gesture
 *   "brush", the brush applied there and at every map.drag, one undo step at map.release; the ramp's
 *   press and release are its ends, gesture "ramp"), "terrain.brush	<round|square>	<width>	<feather>"
 *   (world units, rounded to samples of 10: 1..51 and 0..20), "terrain.strength	<0.625..13.125>" (raise
 *   and lower per application, every 60 ms), "terrain.target	<height>" (plateau), "terrain.smoothing	
 *   <rate 1..10>[	<radius 1..5>]", "terrain.ramp_width	<width>" (map_editor's brush_shape,
 *   brush_width, brush_feather, height_strength, height_target, smooth_rate, smooth_radius, ramp_width,
 *   ramp_active, ramp_x0..ramp_y1); the shape commands, one undo step each (a shape is
 *   disc:x,y,radius, rect:x0,y0,x1,y1, polygon:x,y;x,y;x,y... or path:width;x,y;x,y...):
 *   "terrain.height	<shape>	<set|raise|lower|at_least|at_most>	<value>[	<feather>]",
 *   "terrain.smooth	<shape>	<strength 0..1>[	<radius>]", "terrain.ramp	<x0>,<y0>[,<z0>]	<x1>,<y1>
 *   [,<z1>]	<width>", "terrain.heights	<x0>,<y0>	<spacing>	<columns>	<rows>	<values>" (a grid of
 *   heights, row by row from the south, interpolated onto the samples)
 *   The open map's own objects (its map.ini + map.str, written next to the map on save; README
 *   "Map objects"): "mapobj.copy\t<original>\t<new name>" (a new object of this map),
 *   "mapobj.override\t<name>" (a game object, edited for this map), "mapobj.delete\t<name>",
 *   "mapobj.revert\t<name>", "mapobj.set\t<name>\t<display_name|scale|build_cost|build_time|
 *   max_health|armor>\t<value>", "mapobj.tint\t<name>\t<r>\t<g>\t<b>" (ColorTint multipliers),
 *   "mapobj.cameo\t<name>[\t<yaw>\t<pitch>\t<zoom>\t<Water|Ground|None>]" (its button image and portrait drawn
 *   from its models by the game: ModelCameo blocks <name>Button and <name>Portrait),
 *   "mapobj.damage\t<name>\t<PRIMARY|SECONDARY|TERTIARY>\t<damage>" (a map copy of the weapon),
 *   "mapobj.button\t<name>\t<slot 1-18>[\t<button>]", "mapobj.swap\t<name>\t<slot>\t<slot>",
 *   "mapobj.ability\t<name>\t<source object>\t<button>[\t<slot>]" (the button and what it needs:
 *   its weapon, the modules of its special power), "mapobj.build\t<building>\t<unit>[\t<slot>]";
 *   tables objects (layer, display_text, the edited fields), layer, layer_weapons, layer_notes,
 *   command_sets, command_buttons, armors; status.objects_revision grows when they change
 *   "map.ini.set\t<text>" (the whole map.ini replaced by the text, line breaks written \n; its objects
 *   are worked out again, so map.place of one works at once; one undo step)
 *   Scripts (README "Importing scripts"; WorldBuilder's Script dialog Import, one undo step):
 *   "scripts.import\t<file.scb>[\t<player>]" (each script list of the file in front of the list of the map's
 *   player of its name, or of <player> for a file of one list; its teams after the map's, those of a name the
 *   map has skipped; refused, nothing changed, for a player or team owner the map lacks and for objects,
 *   polygon triggers or waypoint links in the file); the SidesList is written again on save
 *   The open map's WorldInfo (its world dictionary, the WorldInfo chunk; one undo step each):
 *   "map.world_info.set\t<key>\t<bool|int|real|string|unicode>\t<value>", "map.world_info.unset\t<key>";
 *   mapName is the label of the string the game's map list shows (a string of plain ASCII); tables
 *   map_world_info, map_properties (mapName, the name the map list shows and where it comes from:
 *   map.str, the game's strings, missing, or the file name)
 *   The open map's strings, its map.str (inside an END map; one undo step each): "map.str.set\t<label>\t<text>"
 *   (adds the entry or changes its text; labels are compared without case; the text is the rest of the
 *   line, a line break in it written \n), "map.str.delete\t<label>"; table map_strings (each entry, whether
 *   the game's string table has its label too, what of the map uses it), the "?" help in editor_terms;
 *   map.properties_revision grows when they change
 *   The open map's slot rules (README "Slot rules"; the END map's map_slots and map_rules; one undo step each):
 *   "map.slots.add" (a slot any player may take, after the others), "map.slots.delete\t<position>" (the
 *   slots after it move up), "map.slots.set\t<position>\t<column>\t<value>" (controller human|computer|map|any,
 *   controller_locked 1|0, factions, faction_hidden 1|0, difficulty easy|medium|hard|"", difficulty_locked 1|0,
 *   start_positions, teams, starting_objects faction|none, starting_money a number from 0 or "" the lobby's),
 *   "map.slots.clear", "map.rules.set\tvictory\t<engine|triggers>", "map.rules.set\tgeneral_powers\t<on|off>",
 *   "map.rules.set\tradar\t<normal|on>"; rules the game cannot play are kept while they are made and
 *   refused by map.save; tables map_slot_rules, map_rules, map_slot_rules_check (why the game cannot play them),
 *   written with the map's properties (map.properties_revision)
 *   The open map's own audio (README "Map audio"; the END map's map_files audio/sounds/<event>.wav and
 *   audio/music/<event>.mp3|.wav, not undo steps): "map.audio.add\t<event>\t<sound|music>\t<file path>" (a mono
 *   .wav sound or a .mp3/.wav track, checked as the END map checks it; an event of that name in any case is
 *   replaced), "map.audio.delete\t<event>"
 *   The open map's END triggers (README "Triggers", END-TRIGGERS-DESIGN.md 12; one undo step each,
 *   saved in an .endmap only): "triggers.category.add|delete\t<name>",
 *   "triggers.category.rename\t<name>\t<new name>", "triggers.add\t<category>\t<name>" (runs last),
 *   "triggers.rename\t<name>\t<new name>", "triggers.delete\t<name>",
 *   "triggers.move\t<name>\t<category>\t<index>" (among its category's triggers, so its run order changes
 *   too), "triggers.run_order\t<name>\t<position>" (its place in the run order, 0 first: one list for the
 *   map, the order the game runs triggers in; its category stays), "triggers.flags\t<name>\t<enabled 0|1>\t<initially on 0|1>",
 *   "triggers.comment\t<name>\t<text>", "triggers.set_text\t<name>\t<text form>" (the text view's Apply;
 *   map_trigger_apply answers), "triggers.set_all_text\t<etg text>" (the whole set as
 *   GET /map/triggers.etg gives it, its triggers in their written order), "triggers.line.add|set\t<name>\t<path>\t<line>" (paths "events/0",
 *   "actions/2/then/0"), "triggers.line.move\t<name>\t<from path>\t<to path>",
 *   "triggers.line.delete\t<name>\t<path>", "triggers.line.enable\t<name>\t<path>\t<0|1>",
 *   "triggers.arg.set\t<name>\t<argument path>\t<expression>" ("actions/1/value/left"),
 *   "triggers.variable.add\t<name>\t<type>\t<initial>", "triggers.variable.set\t<name>\t<new name>\t<type>\t<initial>",
 *   "triggers.variable.delete\t<name>", "triggers.initial.set\t<predefined variable with keys>\t<value>",
 *   "triggers.initial.clear\t<predefined variable with keys>"; the last argument is the rest of the
 *   line (tabs too); a whole trigger text is one argument with its line breaks written \n; tables map_trigger_categories, map_triggers, map_trigger_lines,
 *   map_trigger_parts, map_trigger_errors, map_trigger_variables, map_predefined_variables,
 *   map_trigger_presets, map_trigger_apply, trigger_functions; map.trigger_revision grows when they change
 *   The last test play's END trigger runtime errors (END-TRIGGERS-DESIGN.md 10.4): map.play follows
 *   the game's play.log and reads its TRIGGER_ERROR lines; "play.read_log\t<path>" reads those of any
 *   game output file instead (error:no_such_file); tables map_trigger_run_errors,
 *   map_triggers.failed, map_trigger_lines.run_error; a new play, play.read_log or map clears them
 *   The agent server (README "Agent server"): "agent.start[\t<port>]" (127.0.0.1, 47800 by default, 0 a
 *   free port), "agent.stop"; error:agent_listen when the port cannot be had, error:agent_command
 *   when the agent itself sends one of them
 * A command is read whole when it is sent (src/commands.h): numbers in the C locale's format, ids
 * positive whole numbers, modifiers among shift, alt and cmd, a property value of its type. A
 * malformed one is refused right there and changes nothing.
 * Errors: error:missing_argument, error:unknown_command, error:no_game (model or map before game),
 * error:no_map (an edit without a map), error:bad_argument (not a number, not an id list, a value
 * not of its type), error:unknown_template, error:unknown_road, error:unknown_faction,
 * error:no_user_maps; a refused edit also leaves its note in map_editor. Edits run in the next
 * end_editor_update(), all queued ones at once.
 * Work runs in end_editor_update(), which the client calls once per tick. Long work is done a slice
 * (about 40 ms, a few MB of the store) per update: map.open reads and builds the map in the first
 * update and writes it into the store in the next ones (the map row "loading" with its progress
 * until the last), then the map's models; a newer map.open or game.open drops a map being opened,
 * and a model.open or model.animation sent meanwhile goes first. The core is not thread safe: a
 * client calls all these functions from one thread of its own (both clients: a core thread, not
 * the UI thread, so the UI never waits for the core).
 *
 * Text is UTF-8, paths too. Windows: the core is end_editor_core_c.dll (these functions, cdecl);
 * it opens files with narrow paths, so the host process runs with the UTF-8 code page (an app
 * manifest with <activeCodePage>UTF-8</activeCodePage>, Windows 10 1903 and later). map.play
 * starts the game with CreateProcessW in a Job object of its own; play.stop and Play again close
 * its windows (WM_CLOSE) and end the whole job when it has not quit after 3 s. */

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/* Library version (static string). */
const char* end_editor_get_version(void);

/* The SQLite release the core is built with (static string, "3.54.1"): the project's pinned
 * amalgamation (cmake/sqlite.cmake). A client reading the store checks at start-up that its own
 * connection's sqlite3_libversion() is this one. */
const char* end_editor_sqlite_version(void);

/* Opens (creates) the SQLite store at db_path. NULL or "" uses a file in the temp folder.
 * Returns false if the core is already initialized, the store cannot be opened, or the SQLite
 * linked is not the pinned build (the reason goes to stderr). */
bool end_editor_initialize(const char* db_path);

/* Closes the store. */
void end_editor_shutdown(void);

/* Path of the SQLite file the client reads. Valid until end_editor_shutdown(). */
const char* end_editor_db_path(void);

/* Queues a command. Returns "" when accepted or "error:<code>"; the string stays valid until the
 * next call. */
const char* end_editor_send(const char* command);

/* Runs queued work. Call once per client tick. */
void end_editor_update(void);

/* Number of queued jobs (0 when idle). Headless tools call end_editor_update() until it is 0. */
int end_editor_pending_work(void);

/* The agent server's port (127.0.0.1), 0 when it is off. It is started by the environment variable
 * END_EDITOR_AGENT when the core is initialized ("1" or "on": port 47800, a number: that port; unset,
 * "0" or "off": off) or by "agent.start[\t<port>]", stopped by "agent.stop". It has no thread: it
 * is served inside end_editor_update(), so while it is on the client keeps calling end_editor_update()
 * a few times a second even when nothing else happens (README "Agent server"). */
int end_editor_agent_port(void);

/* For END's map builders only (end-editor-cli --build-official-maps): map.save and Save As write
 * under the name of one of END's official maps, which the apps refuse (official maps open read
 * only). The apps never call it; no command turns it on. */
void end_editor_allow_official_map_saves(void);

/* The colors of the END trigger text form, for a text view's syntax highlighting (the text tab of the
 * trigger editor on every client). One tokenizer for all clients: the parser's own lexer
 * (Core/Libraries/Source/EndTriggers, etg::Highlighter), read line by line and never stopping at an
 * error, so a half-typed text is colored too. Names are told apart by the function table. A token's
 * place is given in three units, each client takes its own: UTF-8 bytes, UTF-16 code units (NSString,
 * .NET) and Unicode characters (GtkTextBuffer offsets). Spaces, tabs and line breaks are in no token;
 * tokens come in order and do not overlap. A line's colors depend only on that line (a text or a
 * comment ends with its line, a name's kind looks only at its own line), so a client may tokenize
 * just the lines an edit touched, with the offsets counted from that line's start. */
typedef enum EndEditorTriggerTokenKind {
    END_EDITOR_TOKEN_KEYWORD = 0, /* etg trigger events conditions actions set if else and or not true false ... */
    END_EDITOR_TOKEN_TYPE = 1, /* variable <integer> X = 0 */
    END_EDITOR_TOKEN_EVENT = 2, /* an event of the function table: object.did_die */
    END_EDITOR_TOKEN_CONDITION = 3, /* a call that gives a boolean */
    END_EDITOR_TOKEN_ACTION = 4, /* an action: message.all */
    END_EDITOR_TOKEN_FUNCTION = 5, /* a call that gives another value: object_type, event.object */
    END_EDITOR_TOKEN_PREDEFINED_VARIABLE = 6, /* DepositAmount */
    END_EDITOR_TOKEN_VARIABLE = 7, /* a map variable (any other name) */
    END_EDITOR_TOKEN_TEXT = 8, /* "a text", quotes included */
    END_EDITOR_TOKEN_NUMBER = 9,
    END_EDITOR_TOKEN_COMMENT = 10, /* "//" to the end of the line */
    END_EDITOR_TOKEN_OPERATOR = 11, /* = == != < <= > >= + - * / % &+ &- &* */
    END_EDITOR_TOKEN_PUNCTUATION = 12, /* ( ) [ ] { } , ; */
    END_EDITOR_TOKEN_ERROR = 13 /* a stray character, an unclosed text, a bad escape, an unknown function */
} EndEditorTriggerTokenKind;

typedef struct EndEditorTriggerToken {
    uint32_t kind; /* EndEditorTriggerTokenKind */
    uint32_t byte_start, byte_length;
    uint32_t utf16_start, utf16_length;
    uint32_t character_start, character_length;
} EndEditorTriggerToken;

/* Tokenizes text (UTF-8, length bytes; NULL or length <= 0: no tokens) into tokens[0..capacity) and
 * returns how many the whole text has: when that is more than capacity, call again with a bigger
 * array. A pure function: it needs no end_editor_initialize() and may be called from any thread at
 * any time (the UI thread while typing: about a microsecond per token). */
int end_editor_trigger_tokens(const char* text, int length, EndEditorTriggerToken* tokens, int capacity);

/* The kind's name ("keyword", "type", "event", "condition", "action", "function",
 * "predefined_variable", "variable", "text", "number", "comment", "operator", "punctuation",
 * "error"), "" for a number that is no kind (static string). */
const char* end_editor_trigger_token_kind_name(int kind);

#ifdef __cplusplus
}
#endif

#endif /* END_EDITOR_CORE_C_H */
