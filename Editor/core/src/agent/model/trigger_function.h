#pragma once

#include <string>
#include <vector>

namespace end_editor::agent {

    // A function of the trigger function table (trigger_functions): GET /triggers/functions.
    struct TriggerFunction {
        std::string id;
        std::string kind;
        std::string category;
        std::string name;
        std::string phrase;
        std::string hint;
        std::string help;  // the "?" of an engine term, "" none
        std::vector<std::string> parameters;
        std::string returns;
        std::string defaultText;

        bool operator==(const TriggerFunction&) const = default;
    };
}
