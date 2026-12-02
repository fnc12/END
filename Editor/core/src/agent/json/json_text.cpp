#include "agent/json/json_text.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    std::string jsonText(const Json& json) {
        return json.dump(-1, ' ', false, Json::error_handler_t::replace);
    }
}
