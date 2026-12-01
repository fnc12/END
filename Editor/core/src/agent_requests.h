#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <variant>

// The agent server's requests as typed values (README "Agent server"). An HTTP request is read once,
// at the server's boundary, into one of these; the core then answers it. A command is sent as the
// same tab separated text the clients send (commands.h parses it), so there is no second protocol.
namespace end_editor::agent {

    inline constexpr std::uint16_t defaultPort = 47800;
    inline constexpr std::chrono::milliseconds defaultTimeout{30000};
    inline constexpr std::chrono::milliseconds maxTimeout{600000};

    enum class Method { get, post, other };

    // What an answer waits for: nothing (202 at once), the work in the foreground (queued commands,
    // a map being opened; the map's models may still load) or all of it, the map's models too.
    enum class Until { none, work, models };

    // POST /command[?wait=none|work|models][&timeout=<ms>], the body one command line.
    struct RunCommand {
        std::string_view text;  // the request's body; sent before the request is dropped
        Until until = Until::work;
        std::chrono::milliseconds timeout = defaultTimeout;
    };
    // GET /wait[?until=work|models][&timeout=<ms>]: the state once the work is done.
    struct Wait {
        Until until = Until::work;
        std::chrono::milliseconds timeout = defaultTimeout;
    };
    struct GetHelp {};  // GET /
    struct GetState {};  // GET /state
    struct GetMapObjects {  // GET /map/objects[?template=<name>]
        std::string templateName;  // "" all
    };
    struct GetMapObject {  // GET /map/objects/<id>: with its properties
        std::int64_t id = 0;
    };
    struct GetSelection {};  // GET /map/selection
    struct GetPlayers {};  // GET /map/players
    struct GetLayer {};  // GET /map/layer: the map's own objects, its map.ini and map.str, notes
    struct GetScripts {  // GET /map/scripts[?search=<text>]: players, groups, scripts (no lines)
        std::string search;  // "" all; else the scripts whose name, comments or lines have it
    };
    struct GetScript {  // GET /map/scripts/<id>: one script or group with its lines and hints
        std::int64_t id = 0;
    };
    // The END triggers (END-TRIGGERS-DESIGN.md 12.2).
    struct GetTriggers {};  // GET /map/triggers: categories, triggers, variables, predefined, errors
    struct GetTrigger {  // GET /map/triggers/<name>: its text, lines with paths, phrases and parts
        std::string name;  // percent decoded
    };
    struct GetTriggerSet {};  // GET /map/triggers.etg: the whole set as etg text
    struct GetTriggerFunctions {  // GET /triggers/functions[?search=<text>]
        std::string search;
    };
    struct GetMaps {  // GET /maps[?search=<text>]
        std::string search;
    };
    struct GetTemplates {  // GET /templates[?search=<text>]
        std::string search;
    };
    using Request = std::variant<RunCommand,
                                 Wait,
                                 GetHelp,
                                 GetState,
                                 GetMapObjects,
                                 GetMapObject,
                                 GetSelection,
                                 GetPlayers,
                                 GetLayer,
                                 GetScripts,
                                 GetScript,
                                 GetTriggers,
                                 GetTrigger,
                                 GetTriggerSet,
                                 GetTriggerFunctions,
                                 GetMaps,
                                 GetTemplates>;

    // A request that cannot be read: its HTTP status, error code and what is wrong.
    struct Refusal {
        int status = 400;
        std::string error;
        std::string message;
    };

    // Reads a request: the method, its target ("/path?query", percent encoded) and its body.
    std::variant<Request, Refusal> parseRequest(Method method, std::string_view target, std::string_view body);
}
