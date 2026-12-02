#pragma once

#include "agent/json/json.h"
#include "agent/model/endpoint.h"
#include "agent/model/failure.h"
#include "agent/model/wait_answer.h"

// The answers that are not a read of the store: GET /'s endpoints, a refusal, a command's or a
// wait's answer.
namespace end_editor::agent {

    // "query" and "body" only when it has them.
    void to_json(Json& json, const Endpoint& endpoint);

    void from_json(const Json& json, Endpoint& endpoint);

    // "ok": false, "error", then "message" and "note" when it has them.
    void to_json(Json& json, const Failure& failure);

    void from_json(const Json& json, Failure& failure);

    // "ok", "done", then "error", "note" and "object" when it has them, "state".
    void to_json(Json& json, const WaitAnswer& waitAnswer);

    void from_json(const Json& json, WaitAnswer& waitAnswer);
}
