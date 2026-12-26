#include "agent/request_parser.h"

#include "commands.h"

#include <charconv>
#include <cmath>
#include <optional>
#include <vector>

namespace end_editor::agent {

    namespace {
        Refusal refuse(int status, std::string_view error, std::string message) {
            return Refusal{status, std::string(error), std::move(message)};
        }

        int hexDigit(char character) {
            if (character >= '0' && character <= '9') {
                return character - '0';
            }
            if (character >= 'a' && character <= 'f') {
                return character - 'a' + 10;
            }
            if (character >= 'A' && character <= 'F') {
                return character - 'A' + 10;
            }
            return -1;
        }

        // A query value or a path part: "%XX" and, in a query, '+' for a space. None when a "%" is
        // not followed by two hex digits.
        std::optional<std::string> decode(std::string_view text, bool query) {
            std::string result;
            result.reserve(text.size());
            for (std::size_t index = 0; index < text.size(); ++index) {
                const char character = text.at(index);
                if (character == '%') {
                    if (index + 2 >= text.size()) {
                        return std::nullopt;
                    }
                    const int high = hexDigit(text.at(index + 1));
                    const int low = hexDigit(text.at(index + 2));
                    if (high < 0 || low < 0) {
                        return std::nullopt;
                    }
                    result += char(high * 16 + low);
                    index += 2;
                } else if (character == '+' && query) {
                    result += ' ';
                } else {
                    result += character;
                }
            }
            return result;
        }

        // The query's "name=value" pairs, read one by one.
        class Query {
          public:
            explicit Query(std::string_view text) : rest(text) {}

            // The next pair; false at the end. A pair without "=" has an empty value.
            bool next(std::string_view& name, std::string_view& value) {
                while (!this->rest.empty()) {
                    const auto amp = this->rest.find('&');
                    const auto pair = this->rest.substr(0, amp);
                    this->rest = amp == std::string_view::npos ? std::string_view() : this->rest.substr(amp + 1);
                    if (pair.empty()) {
                        continue;
                    }
                    const auto equals = pair.find('=');
                    name = pair.substr(0, equals);
                    value = equals == std::string_view::npos ? std::string_view() : pair.substr(equals + 1);
                    return true;
                }
                return false;
            }

          private:
            std::string_view rest;
        };

        std::optional<Until> parseUntil(std::string_view text, bool allowNone) {
            if (text == "work") {
                return Until::work;
            }
            if (text == "models") {
                return Until::models;
            }
            if (text == "none" && allowNone) {
                return Until::none;
            }
            return std::nullopt;
        }

        std::optional<std::chrono::milliseconds> parseTimeout(std::string_view text) {
            std::int64_t milliseconds = 0;
            const auto end = text.data() + text.size();
            const auto [last, error] = std::from_chars(text.data(), end, milliseconds);
            if (text.empty() || error != std::errc() || last != end || milliseconds < 0 ||
                milliseconds > maxTimeout.count()) {
                return std::nullopt;
            }
            return std::chrono::milliseconds(milliseconds);
        }

        // ?wait= (a command) or ?until= (GET /wait) and ?timeout=; any other name is refused.
        std::optional<Refusal> readWaiting(std::string_view query,
                                           std::string_view untilName,
                                           bool allowNone,
                                           Until& until,
                                           std::chrono::milliseconds& timeout) {
            Query pairs(query);
            std::string_view name;
            std::string_view value;
            while (pairs.next(name, value)) {
                if (name == untilName) {
                    const auto parsed = parseUntil(value, allowNone);
                    if (!parsed) {
                        return refuse(400,
                                      "bad_query",
                                      std::string(untilName) +
                                          (allowNone ? " is none, work or models" : " is work or models"));
                    }
                    until = *parsed;
                } else if (name == "timeout") {
                    const auto parsed = parseTimeout(value);
                    if (!parsed) {
                        return refuse(400, "bad_query", "timeout is a whole number of milliseconds, 0 to 600000");
                    }
                    timeout = *parsed;
                } else {
                    return refuse(400, "bad_query", "unknown query parameter " + std::string(name));
                }
            }
            return std::nullopt;
        }

        // The one parameter of a list (?template= or ?search=), percent decoded.
        std::variant<std::string, Refusal> readFilter(std::string_view query, std::string_view filterName) {
            std::string filter;
            Query pairs(query);
            std::string_view name;
            std::string_view value;
            while (pairs.next(name, value)) {
                if (name != filterName) {
                    return refuse(400, "bad_query", "unknown query parameter " + std::string(name));
                }
                auto decoded = decode(value, true);
                if (!decoded) {
                    return refuse(400, "bad_query", "bad percent encoding in " + std::string(name));
                }
                filter = std::move(*decoded);
            }
            return filter;
        }

        // ?x=<x>&y=<y> of GET /map/terrain/at: both, numbers in world units.
        std::variant<Request, Refusal> readTerrainPoint(std::string_view query) {
            std::optional<double> x;
            std::optional<double> y;
            Query pairs(query);
            std::string_view name;
            std::string_view value;
            while (pairs.next(name, value)) {
                if (name != "x" && name != "y") {
                    return refuse(400, "bad_query", "unknown query parameter " + std::string(name));
                }
                const auto number = commands::parseNumber(value);
                if (!number) {
                    return refuse(400, "bad_query", std::string(name) + " is a number of world units");
                }
                (name == "x" ? x : y) = number;
            }
            if (!x || !y) {
                return refuse(400, "bad_query", "x and y are both needed: world units from the playable area's corner");
            }
            return Request{GetTerrainPoint{*x, *y}};
        }

        // ?layers=<list>&grid=<cells>&region=x0,y0,x1,y1 of GET /map/snapshot: the layers comma separated,
        // each a built one (none: all of them); grid 1..1024 cells; the region four numbers, world units.
        std::variant<Request, Refusal> readMapSnapshot(std::string_view query) {
            GetMapSnapshot getMapSnapshot;
            bool layersGiven = false;
            Query pairs(query);
            std::string_view name;
            std::string_view value;
            while (pairs.next(name, value)) {
                if (name == "grid") {
                    const auto grid = commands::parseNumber(value);
                    if (!grid || *grid < 1 || *grid > 1024 || std::floor(*grid) != *grid) {
                        return refuse(400, "bad_query", "grid is a whole number of cells from 1 to 1024");
                    }
                    getMapSnapshot.grid = int(*grid);
                    continue;
                }
                if (name == "region") {
                    std::vector<double> numbers;
                    auto rest = value;
                    while (!rest.empty() || numbers.empty()) {
                        const auto comma = rest.find(',');
                        const auto number = commands::parseNumber(rest.substr(0, comma));
                        if (!number) {
                            return refuse(400, "bad_query", "region is x0,y0,x1,y1 in world units");
                        }
                        numbers.push_back(*number);
                        rest.remove_prefix(comma == std::string_view::npos ? rest.size() : comma + 1);
                    }
                    if (numbers.size() != 4 || numbers.at(0) >= numbers.at(2) || numbers.at(1) >= numbers.at(3)) {
                        return refuse(400, "bad_query", "region is x0,y0,x1,y1 in world units, x0 < x1 and y0 < y1");
                    }
                    getMapSnapshot.snapshotRegion =
                        SnapshotRegion{numbers.at(0), numbers.at(1), numbers.at(2), numbers.at(3)};
                    continue;
                }
                if (name != "layers") {
                    return refuse(400, "bad_query", "unknown query parameter " + std::string(name));
                }
                layersGiven = true;
                while (!value.empty()) {
                    const auto comma = value.find(',');
                    const auto layer = value.substr(0, comma);
                    value.remove_prefix(comma == std::string_view::npos ? value.size() : comma + 1);
                    if (layer == "water") {
                        getMapSnapshot.snapshotLayers.push_back(SnapshotLayer::water);
                    } else if (layer == "heights") {
                        getMapSnapshot.snapshotLayers.push_back(SnapshotLayer::heights);
                    } else if (layer == "passability") {
                        getMapSnapshot.snapshotLayers.push_back(SnapshotLayer::passability);
                    } else if (layer == "textures") {
                        getMapSnapshot.snapshotLayers.push_back(SnapshotLayer::textures);
                    } else if (layer == "areas" || layer == "objects" || layer == "starts" || layer == "players") {
                        return refuse(
                            400,
                            "layer_not_built",
                            "the " + std::string(layer) +
                                " layer comes with a later terrain phase; built so far: water, heights, "
                                "passability, textures (the areas are at GET /map/polygons, the objects at GET "
                                "/map/objects)");
                    } else if (!layer.empty()) {
                        return refuse(400,
                                      "bad_query",
                                      "no layer " + std::string(layer) +
                                          ": built so far: water, heights, passability, textures");
                    }
                }
            }
            if (!layersGiven) {
                getMapSnapshot.snapshotLayers = {SnapshotLayer::water,
                                                 SnapshotLayer::heights,
                                                 SnapshotLayer::passability,
                                                 SnapshotLayer::textures};
            }
            return Request{std::move(getMapSnapshot)};
        }

        template<class Get>
        std::variant<Request, Refusal> filtered(std::string_view query, std::string_view name) {
            auto filter = readFilter(query, name);
            if (auto* refusal = std::get_if<Refusal>(&filter)) {
                return std::move(*refusal);
            }
            return Request{Get{std::get<std::string>(std::move(filter))}};
        }

        std::variant<Request, Refusal> methodNotAllowed(std::string_view allowed) {
            return refuse(405, "method_not_allowed", "use " + std::string(allowed));
        }
    }

    std::variant<Request, Refusal>
    RequestParser::parse(Method method, std::string_view target, std::string_view body) const {
        const auto mark = target.find('?');
        const auto path = target.substr(0, mark);
        const auto query = mark == std::string_view::npos ? std::string_view() : target.substr(mark + 1);
        const bool get = method == Method::get;
        const bool noQuery = query.empty();

        if (path == "/command") {
            if (method != Method::post) {
                return methodNotAllowed("POST");
            }
            RunCommand run;
            if (auto refusal = readWaiting(query, "wait", true, run.until, run.timeout)) {
                return std::move(*refusal);
            }
            // One command line; a final line break (curl --data-binary from a file, echo) is not part of it.
            if (!body.empty() && body.back() == '\n') {
                body.remove_suffix(1);
                if (!body.empty() && body.back() == '\r') {
                    body.remove_suffix(1);
                }
            }
            if (body.empty()) {
                return refuse(400, "missing_command", "the body is one command line, e.g. map.undo");
            }
            if (body.find_first_of("\r\n") != std::string_view::npos) {
                return refuse(400,
                              "one_command",
                              "one command per request, on one line: write a line break inside an argument as \\n "
                              "(a tab as \\t, a backslash as \\\\)");
            }
            run.text = body;
            return Request{run};
        }
        if (path == "/wait") {
            if (!get) {
                return methodNotAllowed("GET");
            }
            Wait wait;
            if (auto refusal = readWaiting(query, "until", false, wait.until, wait.timeout)) {
                return std::move(*refusal);
            }
            return Request{wait};
        }
        if (!get) {
            const bool known = path == "/" || path == "/state" || path == "/map/objects" || path == "/map/selection" ||
                               path == "/map/players" || path == "/map/layer" || path == "/maps" ||
                               path == "/map/properties" || path == "/map/slots" || path == "/map/strings" ||
                               path == "/map/polygons" || path.substr(0, 14) == "/map/polygons/" ||
                               path == "/templates" || path.substr(0, 13) == "/map/objects/" ||
                               path == "/map/scripts" || path.substr(0, 13) == "/map/scripts/" ||
                               path == "/map/triggers" || path.substr(0, 14) == "/map/triggers/" ||
                               path == "/map/triggers.etg" || path == "/map/cameos" ||
                               path.substr(0, 12) == "/map/cameos/" || path == "/triggers/functions" ||
                               path == "/map/terrain" || path == "/map/terrain/at" || path == "/map/snapshot" ||
                               path == "/terrain/textures" || path == "/new_map";
            if (known) {
                return methodNotAllowed("GET");
            }
            return refuse(404, "not_found", "no such path: GET / lists them");
        }
        if (path == "/map/objects") {
            return filtered<GetMapObjects>(query, "template");
        }
        if (path == "/maps") {
            return filtered<GetMaps>(query, "search");
        }
        if (path == "/map/polygons") {
            return filtered<GetPolygonTriggers>(query, "search");
        }
        if (path == "/map/scripts") {
            return filtered<GetScripts>(query, "search");
        }
        if (path == "/templates") {
            return filtered<GetTemplates>(query, "search");
        }
        if (path == "/terrain/textures") {
            return filtered<GetTerrainTextures>(query, "search");
        }
        if (path == "/triggers/functions") {
            return filtered<GetTriggerFunctions>(query, "search");
        }
        if (path == "/map/terrain/at") {
            return readTerrainPoint(query);
        }
        if (path == "/map/snapshot") {
            return readMapSnapshot(query);
        }
        if (!noQuery) {
            if (path == "/" || path == "/state" || path == "/map/selection" || path == "/map/players" ||
                path == "/map/layer" || path == "/map/properties" || path == "/map/slots" || path == "/map/strings" ||
                path.substr(0, 13) == "/map/objects/" || path.substr(0, 14) == "/map/polygons/" ||
                path.substr(0, 13) == "/map/scripts/" || path == "/map/triggers" ||
                path.substr(0, 14) == "/map/triggers/" || path == "/map/triggers.etg" || path == "/map/terrain" ||
                path == "/map/cameos" || path.substr(0, 12) == "/map/cameos/" || path == "/new_map") {
                return refuse(400, "bad_query", "this path takes no query");
            }
        }
        if (path == "/") {
            return Request{GetHelp{}};
        }
        if (path == "/state") {
            return Request{GetState{}};
        }
        if (path == "/map/selection") {
            return Request{GetSelection{}};
        }
        if (path == "/map/players") {
            return Request{GetPlayers{}};
        }
        if (path == "/map/layer") {
            return Request{GetLayer{}};
        }
        if (path == "/map/properties") {
            return Request{GetMapProperties{}};
        }
        if (path == "/map/slots") {
            return Request{GetMapSlotRules{}};
        }
        if (path == "/map/strings") {
            return Request{GetMapStrings{}};
        }
        if (path == "/map/terrain") {
            return Request{GetTerrain{}};
        }
        if (path == "/new_map") {
            return Request{GetNewMapDefaults{}};
        }
        if (path == "/map/triggers") {
            return Request{GetTriggers{}};
        }
        if (path == "/map/cameos") {
            return Request{GetMapCameos{}};
        }
        if (path.substr(0, 12) == "/map/cameos/") {
            auto name = decode(path.substr(12), false);
            if (!name || name->empty()) {
                return refuse(400, "bad_name", "an image's name, percent encoded");
            }
            return Request{GetMapCameo{std::move(*name)}};
        }
        if (path == "/map/triggers.etg") {
            return Request{GetTriggerSet{}};
        }
        if (path.substr(0, 14) == "/map/triggers/") {
            auto name = decode(path.substr(14), false);
            if (!name || name->empty()) {
                return refuse(400, "bad_name", "a trigger's name, percent encoded");
            }
            return Request{GetTrigger{std::move(*name)}};
        }
        if (path.substr(0, 13) == "/map/objects/") {
            const auto text = path.substr(13);
            std::int64_t id = 0;
            const auto end = text.data() + text.size();
            const auto [last, error] = std::from_chars(text.data(), end, id);
            if (text.empty() || error != std::errc() || last != end || id <= 0) {
                return refuse(400, "bad_id", "an object id is a positive whole number (map_objects id)");
            }
            return Request{GetMapObject{id}};
        }
        if (path.substr(0, 14) == "/map/polygons/") {
            const auto text = path.substr(14);
            std::int64_t id = 0;
            const auto end = text.data() + text.size();
            const auto [last, error] = std::from_chars(text.data(), end, id);
            if (text.empty() || error != std::errc() || last != end) {
                return refuse(400, "bad_id", "a polygon trigger id is a whole number (its id in the map)");
            }
            return Request{GetPolygonTrigger{id}};
        }
        if (path.substr(0, 13) == "/map/scripts/") {
            const auto text = path.substr(13);
            std::int64_t id = 0;
            const auto end = text.data() + text.size();
            const auto [last, error] = std::from_chars(text.data(), end, id);
            if (text.empty() || error != std::errc() || last != end || id <= 0) {
                return refuse(400, "bad_id", "a script id is a positive whole number (map_scripts id)");
            }
            return Request{GetScript{id}};
        }
        return refuse(404, "not_found", "no such path: GET / lists them");
    }
}
