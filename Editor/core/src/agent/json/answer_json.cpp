#include "agent/json/answer_json.h"

#include "agent/json/state_json.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    void to_json(Json& json, const Endpoint& endpoint) {
        json = Json::object();
        json["method"] = endpoint.method;
        json["path"] = endpoint.path;
        if (!endpoint.query.empty()) {
            json["query"] = endpoint.query;
        }
        if (!endpoint.body.empty()) {
            json["body"] = endpoint.body;
        }
    }

    void from_json(const Json& json, Endpoint& endpoint) {
        json.at("method").get_to(endpoint.method);
        json.at("path").get_to(endpoint.path);
        endpoint.query = json.value("query", std::string());
        endpoint.body = json.value("body", std::string());
    }

    void to_json(Json& json, const Failure& failure) {
        json = Json::object();
        json["ok"] = false;
        json["error"] = failure.error;
        if (failure.message) {
            json["message"] = *failure.message;
        }
        if (failure.note) {
            json["note"] = *failure.note;
        }
    }

    void from_json(const Json& json, Failure& failure) {
        json.at("error").get_to(failure.error);
        failure.message.reset();
        failure.note.reset();
        if (json.contains("message")) {
            failure.message = json.at("message").get<std::string>();
        }
        if (json.contains("note")) {
            failure.note = json.at("note").get<std::string>();
        }
    }

    void to_json(Json& json, const WaitAnswer& waitAnswer) {
        json = Json::object();
        json["ok"] = waitAnswer.ok;
        json["done"] = waitAnswer.done;
        if (waitAnswer.error) {
            json["error"] = *waitAnswer.error;
        }
        if (waitAnswer.note) {
            json["note"] = *waitAnswer.note;
        }
        if (waitAnswer.object) {
            json["object"] = *waitAnswer.object;
        }
        if (waitAnswer.polygonTrigger) {
            json["polygon_trigger"] = *waitAnswer.polygonTrigger;
        }
        json["state"] = waitAnswer.editorState;
    }

    void from_json(const Json& json, WaitAnswer& waitAnswer) {
        json.at("ok").get_to(waitAnswer.ok);
        json.at("done").get_to(waitAnswer.done);
        waitAnswer.error.reset();
        waitAnswer.note.reset();
        waitAnswer.object.reset();
        waitAnswer.polygonTrigger.reset();
        if (json.contains("error")) {
            waitAnswer.error = json.at("error").get<std::string>();
        }
        if (json.contains("note")) {
            waitAnswer.note = json.at("note").get<std::string>();
        }
        if (json.contains("object")) {
            waitAnswer.object = json.at("object").get<std::int64_t>();
        }
        if (json.contains("polygon_trigger")) {
            waitAnswer.polygonTrigger = json.at("polygon_trigger").get<std::int64_t>();
        }
        json.at("state").get_to(waitAnswer.editorState);
    }
}
