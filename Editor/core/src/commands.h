#pragma once

#include "agent/agent_defaults.h"
#include "data_chunk.h"
#include "heights/commands/height_edit.h"
#include "passability/commands/passability_edit.h"
#include "textures/commands/texture_edit.h"
#include "play/read_play_log.h"
#include "map_properties/commands/delete_map_string.h"
#include "map_properties/commands/set_map_ini.h"
#include "map_properties/commands/set_map_string.h"
#include "map_properties/commands/set_world_info.h"
#include "scripts_import/commands/import_scripts.h"
#include "map_audio/commands/map_audio_edit.h"
#include "slot_rules/commands/slot_rules_edit.h"
#include "map_properties/commands/unset_world_info.h"
#include "new_map/commands/new_map.h"
#include "new_map/commands/start_position_edit.h"
#include "polygons/commands/polygon_trigger_edit.h"
#include "triggers/commands/trigger_edit.h"
#include "water/commands/water_edit.h"

#include "end_triggers/source_span.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// The client's commands as typed values. A command arrives as tab separated text through the C ABI
// (editor_core_c.h: "name\targ\targ..."); parse() reads and checks all of it once, so the work that
// runs later gets values that are known to be complete and well formed. What depends on the core's
// state (a game or a map being open, a template or road type existing) is checked by
// EditorCore::send after parsing; what depends on the map at the moment an edit runs (a team, an
// object id) by MapEditor.
namespace end_editor::commands {

    using Ids = std::vector<std::int64_t>;  // map_objects ids
    using Point = PolygonPoint;  // a ground point (world units)

    // "game.open\t<Zero Hour folder>[\t<base Generals folder>]"
    struct OpenGame {
        std::string folder;
        std::optional<std::string> baseFolder;
    };
    // "model.open\t<model>[\t<muzzle flashes>\t<hidden sub-objects>]" (what the object's Draw
    // module hides while idle)
    struct OpenModel {
        std::string name;
        std::string muzzleFlashes;
        std::string hiddenSubObjects;
    };
    // "model.animation[\t<name>]": "" the bind pose
    struct PlayAnimation {
        std::string name;
    };
    // "map.open\t<path>": a path of the maps table or a .map file
    struct OpenMap {
        std::string path;
    };
    // "maps.user[\t<folder>]": the game's user Maps folder, "" none
    struct SetUserMaps {
        std::string folder;
    };
    // "end.game[\t<app>]": END, the game the client found next to the editor (the release's END
    // folder: <END>\Game beside <END>\Editor; macOS END.app beside the editor or in /Applications),
    // "" none. The game Play starts when none is chosen, and where END's official maps are.
    struct SetEndGame {
        std::string app;
    };
    // "map.save\t<file>": an END map; the file's name ends in .endmap (an EA .map is never written)
    struct SaveMap {
        std::string file;
    };
    // "map.save_as\t<name>[\treplace]": an END map of that name in the user Maps folder
    // (<name>/<name>.endmap)
    struct SaveMapAs {
        std::string name;
        bool replace = false;
    };
    // "map.play"
    struct PlayMap {};

    // The Play button's settings, "play.*".
    struct SetPlayApp {  // "play.app[\t<app>]": "" the default
        std::string app;
    };
    struct SetPlayFaction {  // "play.faction\t<PlayerTemplate name | Random>"
        std::string faction;
    };
    struct SetPlayColor {  // "play.color\t<MultiplayerColor name | Random>"
        std::string color;
    };
    struct SetPlayAiCount {  // "play.ai\t<0..7>"
        int count = 0;
    };
    struct SetPlayStart {  // "play.start\t<0..7>": 0 any
        int position = 0;
    };
    struct SetPlayDifficulty {  // "play.difficulty\t<easy | medium | hard>"
        std::string difficulty;
    };
    struct StopPlay {};  // "play.stop"
    using PlaySetting = std::
        variant<SetPlayApp, SetPlayFaction, SetPlayColor, SetPlayAiCount, SetPlayStart, SetPlayDifficulty, StopPlay>;

    // The local agent server (README "Agent server"): "agent.start[\t<port>]" listens on
    // 127.0.0.1:<port> (47800 when none, 0 a free port), "agent.stop" closes it.
    struct StartAgent {
        std::uint16_t port = agent::defaultPort;
    };
    struct StopAgent {};
    using AgentControl = std::variant<StartAgent, StopAgent>;

    // Edits of the open map and the editing state (MapEditor::run).
    // Direct edits (scripts and checks): "map.place\t<template>\t<x>\t<y>\t<angle>\t<team>",
    // "map.move\t<id>\t<x>\t<y>", "map.rotate\t<id>\t<angle>", "map.delete\t<id>" (radians).
    struct PlaceObject {
        std::string templateName;
        float x = 0, y = 0, angle = 0;
        std::string team;
    };
    struct MoveObject {
        std::int64_t id = 0;
        float x = 0, y = 0;
    };
    struct RotateObject {
        std::int64_t id = 0;
        float angle = 0;
    };
    struct DeleteObject {
        std::int64_t id = 0;
    };
    struct Undo {};  // "map.undo"
    struct Redo {};  // "map.redo"
    // Input as the client sees it: <x> <y> the ground point under the cursor (both empty off the
    // map), hits the objects under it, nearest first ("1,5,3").
    struct Modifiers {  // "shift,alt,cmd"
        bool shift = false, alt = false, cmd = false;
    };
    // How near (world units) a point or an edge of a polygon trigger counts as under the cursor
    // when the client does not say (the optional last argument of map.press and map.click_right:
    // the client's few pixels at the cursor, in world units).
    inline constexpr float defaultPickRadius = 10;
    struct Press {  // "map.press\t<x>\t<y>\t<modifiers>\t<hits>[\t<pick radius>]"
        std::optional<Point> at;
        Modifiers modifiers;
        Ids hits;
        float pickRadius = defaultPickRadius;
    };
    struct Drag {  // "map.drag\t<x>\t<y>"
        std::optional<Point> at;
    };
    struct Release {  // "map.release\t<ids inside the rubber band>"
        Ids band;
    };
    struct RightClick {  // "map.click_right\t<x>\t<y>\t<hits>[\t<pick radius>]"
        std::optional<Point> at;
        Ids hits;
        float pickRadius = defaultPickRadius;
    };
    struct DeleteSelection {};  // "edit.delete"
    struct RotateSelection {  // "edit.rotate\t<degrees>"
        double degrees = 0;
    };
    struct Copy {};  // "edit.copy"
    struct Paste {  // "edit.paste[\t<x>\t<y>]": none, the middle of the map
        std::optional<Point> at;
    };
    struct Duplicate {};  // "edit.duplicate"
    struct Cancel {};  // "edit.cancel"
    struct SelectAll {};  // "edit.select_all"
    // The placement tool (these need no open map).
    struct UseObjectTool {};  // "placement.object"
    struct ChooseTemplate {  // "placement.template\t<template>"
        std::string templateName;
    };
    struct UseWaypointTool {};  // "placement.waypoint"
    struct UseRoadTool {  // "placement.road[\t<type>]", "placement.bridge[\t<type>]": "" the last or first
        bool bridge = false;
        std::string type;
    };
    struct SetPlacementOwner {  // "placement.owner\t<team>"
        std::string team;
    };
    struct SetPlacementAngle {  // "placement.angle\t<degrees>"
        double degrees = 0;
    };
    struct ShowPicker {};  // "placement.pick"
    struct CancelPlacement {};  // "placement.cancel"
    struct ClearNote {};  // "note.clear"
    // The inspector: the whole selection, one undo step.
    struct SetSelection {  // "selection.set\t<ids>"
        Ids ids;
    };
    struct SetOwner {  // "selection.owner\t<team>"
        std::string team;
    };
    struct SetHeight {  // "selection.height\t<z>"
        float z = 0;
    };
    struct SetAngle {  // "selection.angle\t<degrees>"
        double degrees = 0;
    };
    struct SetProperty {  // "selection.property\t<key>\t<bool | int | real | string | unicode>\t<value>"
        DictValue value;
    };
    struct UnsetProperty {  // "selection.unset\t<key>"
        std::string key;
    };
    struct LinkWaypoints {};  // "waypoint.link"
    // "view.side[\t<side>]": the map view shows only the objects for that side (a PlayerTemplate Side such as
    // "America") and the objects for every side, those without objectForSide; "" (or none) shows every object.
    // Objects it hides are drawn, picked and selected by nobody until it changes.
    struct ShowSide {
        std::string side;

        bool operator==(const ShowSide&) const = default;
    };
    using Edit = std::variant<PlaceObject,
                              MoveObject,
                              RotateObject,
                              DeleteObject,
                              Undo,
                              Redo,
                              Press,
                              Drag,
                              Release,
                              RightClick,
                              DeleteSelection,
                              RotateSelection,
                              Copy,
                              Paste,
                              Duplicate,
                              Cancel,
                              SelectAll,
                              UseObjectTool,
                              ChooseTemplate,
                              UseWaypointTool,
                              UseRoadTool,
                              SetPlacementOwner,
                              SetPlacementAngle,
                              ShowPicker,
                              CancelPlacement,
                              ClearNote,
                              SetSelection,
                              SetOwner,
                              SetHeight,
                              SetAngle,
                              SetProperty,
                              UnsetProperty,
                              LinkWaypoints,
                              ShowSide,
                              SetWorldInfo,
                              UnsetWorldInfo,
                              ImportScripts,
                              PolygonTriggerEdit,
                              WaterEdit,
                              StartPositionEdit,
                              HeightEdit,
                              TextureEdit,
                              PassabilityEdit>;
    // False for the placement tool and note.clear, which work with no map open.
    bool needsMap(const Edit& edit);

    // The open map's own objects (its map.ini and map.str; MapLayer, map_layer.h), "mapobj.*".
    struct CopyObject {  // "mapobj.copy\t<original>\t<new name>"
        std::string original, name;
    };
    struct OverrideObject {  // "mapobj.override\t<name>": a game object, edited for this map
        std::string name;
    };
    struct RemoveObject {  // "mapobj.delete\t<name>": a copy or the map's own object
        std::string name;
    };
    struct RevertObject {  // "mapobj.revert\t<name>": a game object back to the game's
        std::string name;
    };
    // "mapobj.set\t<name>\t<field>\t<value>", field: display_name, scale, build_cost, build_time,
    // max_health, armor.
    struct SetDisplayName {
        std::string name, text;
    };
    struct SetScale {
        std::string name;
        float scale = 1;
    };
    struct SetBuildCost {
        std::string name;
        int cost = 0;
    };
    struct SetBuildTime {
        std::string name;
        float seconds = 0;
    };
    struct SetMaxHealth {
        std::string name;
        float health = 0;
    };
    struct SetArmor {
        std::string name, armor;
    };
    struct SetTint {  // "mapobj.tint\t<name>\t<r>\t<g>\t<b>": color multipliers, 1 none
        std::string name;
        std::array<float, 3> tint{1, 1, 1};
    };
    struct SetWeaponDamage {  // "mapobj.damage\t<name>\t<PRIMARY|SECONDARY|TERTIARY>\t<damage>"
        std::string name;
        int slot = 0;
        float damage = 0;
    };
    struct SetButton {  // "mapobj.button\t<name>\t<slot 1-18>[\t<button>]": no button empties it
        std::string name;
        int slot = 1;
        std::string button;
    };
    struct SwapButtons {  // "mapobj.swap\t<name>\t<slot>\t<slot>"
        std::string name;
        int first = 1, second = 1;
    };
    struct CopyAbility {  // "mapobj.ability\t<name>\t<source object>\t<button>[\t<slot>]"
        std::string name, source, button;
        int slot = 0;  // 0: the first free one
    };
    struct AddBuildButton {  // "mapobj.build\t<building>\t<unit>[\t<slot>]"
        std::string building, unit;
        int slot = 0;
    };
    // The command set's "+": a button into the object's next free slot (1-12, then 13-14).
    struct TrainUnit {  // "mapobj.train\t<object>\t<unit>": the unit's build button
        std::string building, unit;
    };
    struct AddButton {  // "mapobj.add\t<object>\t<button>": any command button as it is
        std::string name, button;
    };
    // "mapobj.cameo\t<name>[\t<yaw>\t<pitch>\t<zoom>\t<Water|Ground|None>]": the object's button image and portrait
    // drawn from its models (two ModelCameo blocks, <name>Button and <name>Portrait), named by the object and by
    // the map's build buttons of it.
    struct SetCameo {
        std::string name;
        float yaw = 30.0f;
        float pitch = 25.0f;
        float zoom = 1.0f;
        std::string background = "Water";
    };
    using LayerEdit = std::variant<CopyObject,
                                   OverrideObject,
                                   RemoveObject,
                                   RevertObject,
                                   SetDisplayName,
                                   SetScale,
                                   SetBuildCost,
                                   SetBuildTime,
                                   SetMaxHealth,
                                   SetArmor,
                                   SetTint,
                                   SetWeaponDamage,
                                   SetButton,
                                   SwapButtons,
                                   CopyAbility,
                                   AddBuildButton,
                                   TrainUnit,
                                   AddButton,
                                   SetCameo,
                                   SetMapString,
                                   DeleteMapString,
                                   SetMapIni>;

    using Command = std::variant<OpenGame,
                                 OpenModel,
                                 PlayAnimation,
                                 OpenMap,
                                 NewMap,
                                 SetUserMaps,
                                 SetEndGame,
                                 SaveMap,
                                 SaveMapAs,
                                 PlayMap,
                                 PlaySetting,
                                 ReadPlayLog,
                                 AgentControl,
                                 Edit,
                                 LayerEdit,
                                 TriggerEdit,
                                 SlotRulesEdit,
                                 MapAudioEdit>;

    // A command that cannot be read: the code send() returns ("error:missing_argument",
    // "error:bad_argument", "error:unknown_command") and, for the map editor's commands, the note
    // the user sees ("" none).
    struct Error {
        std::string code;
        std::string note;
        // Where in a text argument it is (triggers.set_text, a line or an expression that does not
        // parse): the text view shows the error there.
        std::optional<etg::SourceSpan> sourceSpan;
        std::string sourceMessage;  // the error there, without where
        bool operator==(const Error&) const = default;
    };

    // Reads one command: its name, then its arguments, all checked.
    std::variant<Command, Error> parse(std::string_view text);

    // A number of a command: the whole text in the C locale's format ("-12.5", "1e-05"), finite.
    std::optional<double> parseNumber(std::string_view text);
}
