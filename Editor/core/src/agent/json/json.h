#pragma once

#include <nlohmann/json_fwd.hpp>

namespace end_editor::agent {

    // The agent server's JSON value: nlohmann's, with an object's keys in the order they were set
    // (an answer reads in the order the serializers write it). Headers name it through
    // json_fwd.hpp; only .cpp files include the whole json.hpp.
    using Json = nlohmann::ordered_json;
}
