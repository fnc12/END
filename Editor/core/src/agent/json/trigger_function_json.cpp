#include "agent/json/trigger_function_json.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    void to_json(Json& json, const TriggerFunction& triggerFunction) {
        json = Json::object();
        json["id"] = triggerFunction.id;
        json["kind"] = triggerFunction.kind;
        json["category"] = triggerFunction.category;
        json["name"] = triggerFunction.name;
        json["phrase"] = triggerFunction.phrase;
        json["hint"] = triggerFunction.hint;
        json["help"] = triggerFunction.help;
        json["parameters"] = triggerFunction.parameters;
        json["returns"] = triggerFunction.returns;
        json["default"] = triggerFunction.defaultText;
    }

    void from_json(const Json& json, TriggerFunction& triggerFunction) {
        json.at("id").get_to(triggerFunction.id);
        json.at("kind").get_to(triggerFunction.kind);
        json.at("category").get_to(triggerFunction.category);
        json.at("name").get_to(triggerFunction.name);
        json.at("phrase").get_to(triggerFunction.phrase);
        json.at("hint").get_to(triggerFunction.hint);
        json.at("help").get_to(triggerFunction.help);
        json.at("parameters").get_to(triggerFunction.parameters);
        json.at("returns").get_to(triggerFunction.returns);
        json.at("default").get_to(triggerFunction.defaultText);
    }
}
