#include "agent/json/state_json.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    void to_json(Json& json, const StatusState& statusState) {
        json = Json::object();
        json["state"] = statusState.state;
        json["message"] = statusState.message;
        json["game_dir"] = statusState.gameDir;
        json["object_count"] = statusState.objectCount;
        json["revision"] = statusState.revision;
    }

    void from_json(const Json& json, StatusState& statusState) {
        json.at("state").get_to(statusState.state);
        json.at("message").get_to(statusState.message);
        json.at("game_dir").get_to(statusState.gameDir);
        json.at("object_count").get_to(statusState.objectCount);
        json.at("revision").get_to(statusState.revision);
    }

    void to_json(Json& json, const MapState& mapState) {
        json = Json::object();
        json["path"] = mapState.path;
        json["name"] = mapState.name;
        json["state"] = mapState.state;
        json["message"] = mapState.message;
        json["progress"] = mapState.progress;
        json["width"] = mapState.width;
        json["height"] = mapState.height;
        json["object_count"] = mapState.objectCount;
        json["model_count"] = mapState.modelCount;
        json["models_loaded"] = mapState.modelsLoaded;
        json["object_revision"] = mapState.objectRevision;
        json["undo_count"] = mapState.undoCount;
        json["redo_count"] = mapState.redoCount;
        json["edited"] = mapState.edited;
        json["last_object"] = mapState.lastObject;
        json["edit_message"] = mapState.editMessage;
        json["saved_path"] = mapState.savedPath;
        json["save_conflict"] = mapState.saveConflict;
        json["polygon_revision"] = mapState.polygonRevision;
        json["polygon_count"] = mapState.polygonCount;
        json["last_polygon"] = mapState.lastPolygon;
    }

    void from_json(const Json& json, MapState& mapState) {
        json.at("path").get_to(mapState.path);
        json.at("name").get_to(mapState.name);
        json.at("state").get_to(mapState.state);
        json.at("message").get_to(mapState.message);
        json.at("progress").get_to(mapState.progress);
        json.at("width").get_to(mapState.width);
        json.at("height").get_to(mapState.height);
        json.at("object_count").get_to(mapState.objectCount);
        json.at("model_count").get_to(mapState.modelCount);
        json.at("models_loaded").get_to(mapState.modelsLoaded);
        json.at("object_revision").get_to(mapState.objectRevision);
        json.at("undo_count").get_to(mapState.undoCount);
        json.at("redo_count").get_to(mapState.redoCount);
        json.at("edited").get_to(mapState.edited);
        json.at("last_object").get_to(mapState.lastObject);
        json.at("edit_message").get_to(mapState.editMessage);
        json.at("saved_path").get_to(mapState.savedPath);
        json.at("save_conflict").get_to(mapState.saveConflict);
        json.at("polygon_revision").get_to(mapState.polygonRevision);
        json.at("polygon_count").get_to(mapState.polygonCount);
        json.at("last_polygon").get_to(mapState.lastPolygon);
    }

    void to_json(Json& json, const MapEditorState& mapEditorState) {
        json = Json::object();
        json["tool"] = mapEditorState.tool;
        json["template"] = mapEditorState.templateName;
        json["road_type"] = mapEditorState.roadType;
        json["team"] = mapEditorState.team;
        json["angle"] = mapEditorState.angle;
        json["picker"] = mapEditorState.picker;
        json["pending"] = mapEditorState.pending;
        json["note"] = mapEditorState.note;
        json["note_kind"] = mapEditorState.noteKind;
        json["note_serial"] = mapEditorState.noteSerial;
        json["selection_count"] = mapEditorState.selectionCount;
        json["clipboard_count"] = mapEditorState.clipboardCount;
        json["polygons_shown"] = mapEditorState.polygonsShown;
        json["polygons_visible"] = mapEditorState.polygonsVisible;
        if (mapEditorState.polygon) {
            json["polygon"] = *mapEditorState.polygon;
        } else {
            json["polygon"] = nullptr;
        }
        json["polygon_point"] = mapEditorState.polygonPoint;
        json["draft_count"] = mapEditorState.draftCount;
        json["water_areas_visible"] = mapEditorState.waterAreasVisible;
        json["water_mode"] = mapEditorState.waterMode;
        json["water_height"] = mapEditorState.waterHeight;
        json["brush_shape"] = mapEditorState.brushShape;
        json["brush_width"] = mapEditorState.brushWidth;
        json["brush_feather"] = mapEditorState.brushFeather;
        json["height_strength"] = mapEditorState.heightStrength;
        json["height_target"] = mapEditorState.heightTarget;
        json["smooth_rate"] = mapEditorState.smoothRate;
        json["smooth_radius"] = mapEditorState.smoothRadius;
        json["ramp_width"] = mapEditorState.rampWidth;
        json["texture"] = mapEditorState.texture;
        json["passability_mode"] = mapEditorState.passabilityMode;
        json["passability_shown"] = mapEditorState.passabilityShown;
        json["passability_visible"] = mapEditorState.passabilityVisible;
        json["side_shown"] = mapEditorState.sideShown;
    }

    void from_json(const Json& json, MapEditorState& mapEditorState) {
        json.at("tool").get_to(mapEditorState.tool);
        json.at("template").get_to(mapEditorState.templateName);
        json.at("road_type").get_to(mapEditorState.roadType);
        json.at("team").get_to(mapEditorState.team);
        json.at("angle").get_to(mapEditorState.angle);
        json.at("picker").get_to(mapEditorState.picker);
        json.at("pending").get_to(mapEditorState.pending);
        json.at("note").get_to(mapEditorState.note);
        json.at("note_kind").get_to(mapEditorState.noteKind);
        json.at("note_serial").get_to(mapEditorState.noteSerial);
        json.at("selection_count").get_to(mapEditorState.selectionCount);
        json.at("clipboard_count").get_to(mapEditorState.clipboardCount);
        json.at("polygons_shown").get_to(mapEditorState.polygonsShown);
        json.at("polygons_visible").get_to(mapEditorState.polygonsVisible);
        mapEditorState.polygon.reset();
        if (!json.at("polygon").is_null()) {
            mapEditorState.polygon = json.at("polygon").get<std::int64_t>();
        }
        json.at("polygon_point").get_to(mapEditorState.polygonPoint);
        json.at("draft_count").get_to(mapEditorState.draftCount);
        json.at("water_areas_visible").get_to(mapEditorState.waterAreasVisible);
        json.at("water_mode").get_to(mapEditorState.waterMode);
        json.at("water_height").get_to(mapEditorState.waterHeight);
        json.at("brush_shape").get_to(mapEditorState.brushShape);
        json.at("brush_width").get_to(mapEditorState.brushWidth);
        json.at("brush_feather").get_to(mapEditorState.brushFeather);
        json.at("height_strength").get_to(mapEditorState.heightStrength);
        json.at("height_target").get_to(mapEditorState.heightTarget);
        json.at("smooth_rate").get_to(mapEditorState.smoothRate);
        json.at("smooth_radius").get_to(mapEditorState.smoothRadius);
        json.at("ramp_width").get_to(mapEditorState.rampWidth);
        json.at("texture").get_to(mapEditorState.texture);
        json.at("passability_mode").get_to(mapEditorState.passabilityMode);
        json.at("passability_shown").get_to(mapEditorState.passabilityShown);
        json.at("passability_visible").get_to(mapEditorState.passabilityVisible);
        json.at("side_shown").get_to(mapEditorState.sideShown);
    }

    void to_json(Json& json, const ModelState& modelState) {
        json = Json::object();
        json["name"] = modelState.name;
        json["state"] = modelState.state;
        json["message"] = modelState.message;
        json["animation"] = modelState.animation;
    }

    void from_json(const Json& json, ModelState& modelState) {
        json.at("name").get_to(modelState.name);
        json.at("state").get_to(modelState.state);
        json.at("message").get_to(modelState.message);
        json.at("animation").get_to(modelState.animation);
    }

    void to_json(Json& json, const PlayState& playState) {
        json = Json::object();
        json["state"] = playState.state;
        json["message"] = playState.message;
        json["map_path"] = playState.mapPath;
        json["exit_code"] = playState.exitCode;
        json["runs"] = playState.runs;
    }

    void from_json(const Json& json, PlayState& playState) {
        json.at("state").get_to(playState.state);
        json.at("message").get_to(playState.message);
        json.at("map_path").get_to(playState.mapPath);
        json.at("exit_code").get_to(playState.exitCode);
        json.at("runs").get_to(playState.runs);
    }

    void to_json(Json& json, const EditorState& editorState) {
        json = Json::object();
        if (editorState.statusState) {
            json["status"] = *editorState.statusState;
        }
        if (editorState.mapState) {
            json["map"] = *editorState.mapState;
        }
        if (editorState.mapEditorState) {
            json["editor"] = *editorState.mapEditorState;
        }
        if (editorState.modelState) {
            json["model"] = *editorState.modelState;
        }
        if (editorState.playState) {
            json["play"] = *editorState.playState;
        }
        json["pending_jobs"] = editorState.pendingJobs;
    }

    void from_json(const Json& json, EditorState& editorState) {
        editorState = EditorState{};
        if (json.contains("status")) {
            editorState.statusState = json.at("status").get<StatusState>();
        }
        if (json.contains("map")) {
            editorState.mapState = json.at("map").get<MapState>();
        }
        if (json.contains("editor")) {
            editorState.mapEditorState = json.at("editor").get<MapEditorState>();
        }
        if (json.contains("model")) {
            editorState.modelState = json.at("model").get<ModelState>();
        }
        if (json.contains("play")) {
            editorState.playState = json.at("play").get<PlayState>();
        }
        json.at("pending_jobs").get_to(editorState.pendingJobs);
    }
}
