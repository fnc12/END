#include "agent/json/trigger_json.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    void to_json(Json& json, const TriggerCategory& triggerCategory) {
        json = Json::object();
        json["name"] = triggerCategory.name;
        json["triggers"] = triggerCategory.triggers;
        json["purple"] = triggerCategory.purple;
    }

    void from_json(const Json& json, TriggerCategory& triggerCategory) {
        json.at("name").get_to(triggerCategory.name);
        json.at("triggers").get_to(triggerCategory.triggers);
        json.at("purple").get_to(triggerCategory.purple);
    }

    void to_json(Json& json, const TriggerSummary& triggerSummary) {
        json = Json::object();
        json["name"] = triggerSummary.name;
        json["category"] = triggerSummary.category;
        json["enabled"] = triggerSummary.enabled;
        json["initially_on"] = triggerSummary.initiallyOn;
        json["comment"] = triggerSummary.comment;
        json["events"] = triggerSummary.events;
        json["conditions"] = triggerSummary.conditions;
        json["actions"] = triggerSummary.actions;
        json["errors"] = triggerSummary.errors;
        json["purple"] = triggerSummary.purple;
        json["failed"] = triggerSummary.failed;
        json["run_order"] = triggerSummary.runOrder;
    }

    void from_json(const Json& json, TriggerSummary& triggerSummary) {
        json.at("name").get_to(triggerSummary.name);
        json.at("category").get_to(triggerSummary.category);
        json.at("enabled").get_to(triggerSummary.enabled);
        json.at("initially_on").get_to(triggerSummary.initiallyOn);
        json.at("comment").get_to(triggerSummary.comment);
        json.at("events").get_to(triggerSummary.events);
        json.at("conditions").get_to(triggerSummary.conditions);
        json.at("actions").get_to(triggerSummary.actions);
        json.at("errors").get_to(triggerSummary.errors);
        json.at("purple").get_to(triggerSummary.purple);
        json.at("failed").get_to(triggerSummary.failed);
        json.at("run_order").get_to(triggerSummary.runOrder);
    }

    void to_json(Json& json, const TriggerVariable& triggerVariable) {
        json = Json::object();
        json["name"] = triggerVariable.name;
        json["type"] = triggerVariable.type;
        json["initial_value"] = triggerVariable.initialValue;
        json["error"] = triggerVariable.error;
        json["purple"] = triggerVariable.purple;
    }

    void from_json(const Json& json, TriggerVariable& triggerVariable) {
        json.at("name").get_to(triggerVariable.name);
        json.at("type").get_to(triggerVariable.type);
        json.at("initial_value").get_to(triggerVariable.initialValue);
        json.at("error").get_to(triggerVariable.error);
        json.at("purple").get_to(triggerVariable.purple);
    }

    void to_json(Json& json, const PredefinedVariable& predefinedVariable) {
        json = Json::object();
        json["reference"] = predefinedVariable.reference;
        json["label"] = predefinedVariable.label;
        json["default_value"] = predefinedVariable.defaultValue;
        json["initial_value"] = predefinedVariable.initialValue;
        json["error"] = predefinedVariable.error;
        json["purple"] = predefinedVariable.purple;
    }

    void from_json(const Json& json, PredefinedVariable& predefinedVariable) {
        json.at("reference").get_to(predefinedVariable.reference);
        json.at("label").get_to(predefinedVariable.label);
        json.at("default_value").get_to(predefinedVariable.defaultValue);
        json.at("initial_value").get_to(predefinedVariable.initialValue);
        json.at("error").get_to(predefinedVariable.error);
        json.at("purple").get_to(predefinedVariable.purple);
    }

    void to_json(Json& json, const TriggerSetError& triggerSetError) {
        json = Json::object();
        json["subject"] = triggerSetError.subject;
        json["line_path"] = triggerSetError.linePath;
        json["line"] = triggerSetError.line;
        json["column"] = triggerSetError.column;
        json["message"] = triggerSetError.message;
    }

    void from_json(const Json& json, TriggerSetError& triggerSetError) {
        json.at("subject").get_to(triggerSetError.subject);
        json.at("line_path").get_to(triggerSetError.linePath);
        json.at("line").get_to(triggerSetError.line);
        json.at("column").get_to(triggerSetError.column);
        json.at("message").get_to(triggerSetError.message);
    }

    void to_json(Json& json, const TriggerRunError& triggerRunError) {
        json = Json::object();
        json["trigger"] = triggerRunError.trigger;
        json["subject"] = triggerRunError.subject;
        json["line_path"] = triggerRunError.linePath;
        json["line"] = triggerRunError.line;
        json["column"] = triggerRunError.column;
        json["length"] = triggerRunError.length;
        json["frame"] = triggerRunError.frame;
        json["kind"] = triggerRunError.kind;
        json["message"] = triggerRunError.message;
    }

    void from_json(const Json& json, TriggerRunError& triggerRunError) {
        json.at("trigger").get_to(triggerRunError.trigger);
        json.at("subject").get_to(triggerRunError.subject);
        json.at("line_path").get_to(triggerRunError.linePath);
        json.at("line").get_to(triggerRunError.line);
        json.at("column").get_to(triggerRunError.column);
        json.at("length").get_to(triggerRunError.length);
        json.at("frame").get_to(triggerRunError.frame);
        json.at("kind").get_to(triggerRunError.kind);
        json.at("message").get_to(triggerRunError.message);
    }

    void to_json(Json& json, const TriggerOverview& triggerOverview) {
        json = Json::object();
        json["categories"] = triggerOverview.triggerCategories;
        json["triggers"] = triggerOverview.triggerSummaries;
        json["variables"] = triggerOverview.triggerVariables;
        json["predefined"] = triggerOverview.predefinedVariables;
        json["errors"] = triggerOverview.triggerSetErrors;
        json["run_errors"] = triggerOverview.triggerRunErrors;
    }

    void from_json(const Json& json, TriggerOverview& triggerOverview) {
        json.at("categories").get_to(triggerOverview.triggerCategories);
        json.at("triggers").get_to(triggerOverview.triggerSummaries);
        json.at("variables").get_to(triggerOverview.triggerVariables);
        json.at("predefined").get_to(triggerOverview.predefinedVariables);
        json.at("errors").get_to(triggerOverview.triggerSetErrors);
        json.at("run_errors").get_to(triggerOverview.triggerRunErrors);
    }

    void to_json(Json& json, const TriggerPart& triggerPart) {
        json = Json::object();
        json["text"] = triggerPart.text;
        if (!triggerPart.path.empty()) {
            json["path"] = triggerPart.path;
            json["type"] = triggerPart.valueType;
            json["slot"] = triggerPart.slot;
            json["text_form"] = triggerPart.textForm;
        }
    }

    void from_json(const Json& json, TriggerPart& triggerPart) {
        json.at("text").get_to(triggerPart.text);
        triggerPart.path.clear();
        triggerPart.valueType.clear();
        triggerPart.slot.clear();
        triggerPart.textForm.clear();
        if (json.contains("path")) {
            json.at("path").get_to(triggerPart.path);
            json.at("type").get_to(triggerPart.valueType);
            json.at("slot").get_to(triggerPart.slot);
            json.at("text_form").get_to(triggerPart.textForm);
        }
    }

    void to_json(Json& json, const TriggerLine& triggerLine) {
        json = Json::object();
        json["kind"] = triggerLine.kind;
        json["section"] = triggerLine.section;
        json["path"] = triggerLine.path;
        json["depth"] = triggerLine.depth;
        json["enabled"] = triggerLine.enabled;
        json["text"] = triggerLine.text;
        json["phrase"] = triggerLine.phrase;
        json["error"] = triggerLine.error;
        json["run_error"] = triggerLine.runError;
        json["parts"] = triggerLine.triggerParts;
    }

    void from_json(const Json& json, TriggerLine& triggerLine) {
        json.at("kind").get_to(triggerLine.kind);
        json.at("section").get_to(triggerLine.section);
        json.at("path").get_to(triggerLine.path);
        json.at("depth").get_to(triggerLine.depth);
        json.at("enabled").get_to(triggerLine.enabled);
        json.at("text").get_to(triggerLine.text);
        json.at("phrase").get_to(triggerLine.phrase);
        json.at("error").get_to(triggerLine.error);
        json.at("run_error").get_to(triggerLine.runError);
        json.at("parts").get_to(triggerLine.triggerParts);
    }

    void to_json(Json& json, const TriggerLineError& triggerLineError) {
        json = Json::object();
        json["line_path"] = triggerLineError.linePath;
        json["line"] = triggerLineError.line;
        json["column"] = triggerLineError.column;
        json["length"] = triggerLineError.length;
        json["message"] = triggerLineError.message;
    }

    void from_json(const Json& json, TriggerLineError& triggerLineError) {
        json.at("line_path").get_to(triggerLineError.linePath);
        json.at("line").get_to(triggerLineError.line);
        json.at("column").get_to(triggerLineError.column);
        json.at("length").get_to(triggerLineError.length);
        json.at("message").get_to(triggerLineError.message);
    }

    void to_json(Json& json, const TriggerDetail& triggerDetail) {
        json = Json::object();
        json["name"] = triggerDetail.name;
        json["category"] = triggerDetail.category;
        json["enabled"] = triggerDetail.enabled;
        json["initially_on"] = triggerDetail.initiallyOn;
        json["comment"] = triggerDetail.comment;
        json["text"] = triggerDetail.text;
        json["errors"] = triggerDetail.errors;
        json["lines"] = triggerDetail.triggerLines;
        json["error_list"] = triggerDetail.triggerLineErrors;
        json["failed"] = triggerDetail.failed;
        json["run_errors"] = triggerDetail.triggerRunErrors;
    }

    void from_json(const Json& json, TriggerDetail& triggerDetail) {
        json.at("name").get_to(triggerDetail.name);
        json.at("category").get_to(triggerDetail.category);
        json.at("enabled").get_to(triggerDetail.enabled);
        json.at("initially_on").get_to(triggerDetail.initiallyOn);
        json.at("comment").get_to(triggerDetail.comment);
        json.at("text").get_to(triggerDetail.text);
        json.at("errors").get_to(triggerDetail.errors);
        json.at("lines").get_to(triggerDetail.triggerLines);
        json.at("error_list").get_to(triggerDetail.triggerLineErrors);
        json.at("failed").get_to(triggerDetail.failed);
        json.at("run_errors").get_to(triggerDetail.triggerRunErrors);
    }
}
