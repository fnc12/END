// The agent server: requests read into typed values, and real HTTP over loopback against a core
// that is only ticked (update()), never run on a thread of its own (the JSON and the router have
// tests of their own: agent_json_tests.cpp, agent_router_tests.cpp). The
// test's client is non-blocking and lives on the test's thread too: everything the server does
// happens inside an update, so a request that needs several updates (map.open a slice per update)
// is answered only after them, and other requests are answered meanwhile.
#include "agent/request_parser.h"
#include "compression.h"
#include "editor_core.h"
#include "end_editor/editor_core_c.h"
#include "temporary_folder.h"
#include "test_commands.h"
#include "test_big_writer.h"
#include "test_map_writer.h"
#include "test_w3d_writer.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <chrono>
#include <cstdlib>
#include <optional>
#include <string_view>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

using namespace end_editor;
using namespace end_editor_tests;

namespace {
#ifdef _WIN32
    using Socket = SOCKET;
    constexpr Socket noSocket = INVALID_SOCKET;
    void closeSocket(Socket s) {
        closesocket(s);
    }
    bool wouldBlock() {
        return WSAGetLastError() == WSAEWOULDBLOCK;
    }
#else
    using Socket = int;
    constexpr Socket noSocket = -1;
    void closeSocket(Socket s) {
        close(s);
    }
    bool wouldBlock() {
        return errno == EAGAIN || errno == EWOULDBLOCK;
    }
#endif

    struct Response {
        int status = 0;
        std::string head;
        std::string body;
        bool has(std::string_view text) const {
            return this->body.find(text) != std::string::npos;
        }
    };

    // A non-blocking HTTP client on the test's thread: what it sends waits in the socket until an
    // update of the core reads it.
    class Client {
      public:
        explicit Client(std::uint16_t port) {
#ifdef _WIN32
            WSADATA data;
            WSAStartup(MAKEWORD(2, 2), &data);
#endif
            this->socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            REQUIRE(this->socket != noSocket);
            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_port = htons(port);
            address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            // The system completes the connection from the listen queue; the server accepts it in
            // an update later.
            this->connected = ::connect(this->socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0;
#ifdef _WIN32
            u_long nonBlocking = 1;
            ioctlsocket(this->socket, FIONBIO, &nonBlocking);
#else
            fcntl(this->socket, F_SETFL, fcntl(this->socket, F_GETFL) | O_NONBLOCK);
#endif
        }
        ~Client() {
            closeSocket(this->socket);
        }

        void sendRaw(const std::string& text) {
            REQUIRE(::send(this->socket, text.data(), int(text.size()), 0) == int(text.size()));
        }
        void request(const std::string& method,
                     const std::string& target,
                     const std::string& body = "",
                     const std::string& headers = "") {
            this->sendRaw(method + " " + target + " HTTP/1.1\r\nHost: 127.0.0.1\r\n" + headers +
                          "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body);
        }

        // A whole response if one has come (no update runs here).
        std::optional<Response> poll() {
            std::array<char, 65536> chunk;
            for (;;) {
                const auto got = ::recv(this->socket, chunk.data(), int(chunk.size()), 0);
                if (got > 0) {
                    this->received.append(chunk.data(), std::size_t(got));
                    continue;
                }
                if (got == 0) {
                    this->peerClosed = true;
                }
                break;  // closed, or nothing more now (would block)
            }
            const auto headEnd = this->received.find("\r\n\r\n");
            if (headEnd == std::string::npos) {
                return std::nullopt;
            }
            Response response;
            response.head = this->received.substr(0, headEnd);
            response.status = std::atoi(response.head.c_str() + 9);  // "HTTP/1.1 200 OK"
            const auto lengthAt = response.head.find("Content-Length: ");
            REQUIRE(lengthAt != std::string::npos);
            const auto length = std::size_t(std::atoll(response.head.c_str() + lengthAt + 16));
            if (this->received.size() < headEnd + 4 + length) {
                return std::nullopt;
            }
            response.body = this->received.substr(headEnd + 4, length);
            this->received.erase(0, headEnd + 4 + length);
            return response;
        }

        // Updates the core until the response has come; `updates` says how many it took.
        Response await(EditorCore& core, int* updates = nullptr, int maxUpdates = 2000) {
            for (int i = 1; i <= maxUpdates; ++i) {
                core.update();
                if (auto response = this->poll()) {
                    if (updates) {
                        *updates = i;
                    }
                    return *response;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            FAIL("no response after " << maxUpdates << " updates");
            return {};
        }

        // Whether the server closed the connection (after its updates).
        bool closedBy(EditorCore& core) {
            for (int i = 0; i < 50 && !this->peerClosed; ++i) {
                core.update();
                this->poll();
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            return this->peerClosed;
        }

        bool connected = false;

      private:
        Socket socket = noSocket;
        std::string received;
        bool peerClosed = false;
    };

    std::vector<std::uint8_t> pixels(std::size_t count, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
        std::vector<std::uint8_t> result;
        for (std::size_t i = 0; i < count; ++i) {
            result.insert(result.end(), {b, g, r, 255});
        }
        return result;
    }

    // The test map in an archive, its terrain, and a tree object with a model.
    void makeGameFolder(const std::filesystem::path& folder) {
        const std::string tree = squareMesh("TRUNK", "TTREE", "TTree.tga") +
                                 hierarchy("TTREE",
                                           {TestPivot{"ROOTTRANSFORM", 0xFFFFFFFFu, {0, 0, 0}, {0, 0, 0, 1}},
                                            TestPivot{"TOP", 0, {0, 0, 10}, {0, 0, 0, 1}}}) +
                                 hlod("TTREE", "TTREE", {{1, "TTREE.TRUNK"}});
        writeBig(folder / "MapsZH.big", {{"Maps\\Test Map\\Test Map.map", refPack(testMap())}});
        writeBig(folder / "TerrainZH.big",
                 {{"Art\\Terrain\\TGrass.tga", tga(64, 64, pixels(64 * 64, 0, 200, 0))},
                  {"Art\\Terrain\\TRock.tga", tga(128, 128, pixels(128 * 128, 120, 120, 120))}});
        writeBig(folder / "W3DZH.big",
                 {{"Art\\W3D\\TTree.w3d", tree}, {"Art\\Textures\\TTree.tga", tga(1, 1, {0, 128, 0, 255})}});
        writeBig(folder / "INIZH.big",
                 {{"Data\\INI\\Terrain.ini",
                   "Terrain TestGrass\n  Texture = TGrass.tga\n  Class = GRASS\nEnd\n"
                   "Terrain TestRock\n  Texture = TRock.tga\nEnd\n"},
                  {"Data\\INI\\Object\\Trees.ini",
                   "Object TestTree\n  Draw = W3DModelDraw M\n"
                   "    DefaultConditionState\n      Model = TTree\n    End\n  End\nEnd\n"}});
    }

    template<class T>
    T request(agent::Method method, std::string_view target, std::string_view body = {}) {
        const agent::RequestParser requestParser;
        auto parsed = requestParser.parse(method, target, body);
        INFO(target);
        REQUIRE(std::holds_alternative<agent::Request>(parsed));
        auto& request = std::get<agent::Request>(parsed);
        REQUIRE(std::holds_alternative<T>(request));
        return std::get<T>(request);
    }
    agent::Refusal refusal(agent::Method method, std::string_view target, std::string_view body = {}) {
        const agent::RequestParser requestParser;
        auto parsed = requestParser.parse(method, target, body);
        INFO(target);
        REQUIRE(std::holds_alternative<agent::Refusal>(parsed));
        return std::get<agent::Refusal>(parsed);
    }
}

TEST_CASE("Agent requests are read once into typed values") {
    using agent::Method, agent::Until;
    const auto run = request<agent::RunCommand>(Method::post, "/command", "map.place\tTestTree\t1\t2\t0\t\n");
    CHECK(run.text == "map.place\tTestTree\t1\t2\t0\t");  // the final line break is not part of it
    CHECK(run.until == Until::work);
    CHECK(run.timeout == agent::defaultTimeout);
    const auto quick = request<agent::RunCommand>(Method::post, "/command?wait=none&timeout=5", "map.undo\r\n");
    CHECK(quick.text == "map.undo");
    CHECK(quick.until == Until::none);
    CHECK(quick.timeout == std::chrono::milliseconds(5));
    CHECK(request<agent::RunCommand>(Method::post, "/command?wait=models", "map.redo").until == Until::models);
    CHECK(refusal(Method::get, "/command").status == 405);
    CHECK(refusal(Method::post, "/command", "").error == "missing_command");
    CHECK(refusal(Method::post, "/command", "map.undo\nmap.redo").error == "one_command");
    CHECK(refusal(Method::post, "/command?wait=later", "map.undo").error == "bad_query");
    CHECK(refusal(Method::post, "/command?timeout=600001", "map.undo").error == "bad_query");
    CHECK(refusal(Method::post, "/command?timeout=-1", "map.undo").error == "bad_query");
    CHECK(refusal(Method::post, "/command?colour=red", "map.undo").error == "bad_query");

    const auto wait = request<agent::Wait>(Method::get, "/wait?until=models&timeout=100");
    CHECK(wait.until == Until::models);
    CHECK(wait.timeout == std::chrono::milliseconds(100));
    CHECK(refusal(Method::get, "/wait?until=none").status == 400);  // a wait waits for something
    CHECK(refusal(Method::post, "/wait").status == 405);

    request<agent::GetHelp>(Method::get, "/");
    request<agent::GetState>(Method::get, "/state");
    request<agent::GetSelection>(Method::get, "/map/selection");
    request<agent::GetPlayers>(Method::get, "/map/players");
    CHECK(request<agent::GetMapObjects>(Method::get, "/map/objects").templateName.empty());
    CHECK(request<agent::GetMapObjects>(Method::get, "/map/objects?template=TestTree").templateName == "TestTree");
    CHECK(request<agent::GetMapObject>(Method::get, "/map/objects/42").id == 42);
    CHECK(refusal(Method::get, "/map/objects/0").error == "bad_id");
    CHECK(refusal(Method::get, "/map/objects/4x").error == "bad_id");
    CHECK(request<agent::GetMaps>(Method::get, "/maps?search=tournament+desert").search == "tournament desert");
    CHECK(request<agent::GetMaps>(Method::get, "/maps?search=%D0%94%25").search == "\xD0\x94%");
    CHECK(refusal(Method::get, "/maps?search=%G0").error == "bad_query");
    CHECK(refusal(Method::get, "/maps?search=%4").error == "bad_query");
    CHECK(request<agent::GetTemplates>(Method::get, "/templates?search=Tank").search == "Tank");
    CHECK(request<agent::GetTerrainTextures>(Method::get, "/terrain/textures?search=Grass").search == "Grass");
    request<agent::GetNewMapDefaults>(Method::get, "/new_map");
    CHECK(refusal(Method::get, "/new_map?x=1").error == "bad_query");
    CHECK(refusal(Method::post, "/terrain/textures").status == 405);
    CHECK(request<agent::GetPolygonTriggers>(Method::get, "/map/polygons").search.empty());
    CHECK(request<agent::GetPolygonTriggers>(Method::get, "/map/polygons?search=Strait").search == "Strait");
    CHECK(request<agent::GetPolygonTrigger>(Method::get, "/map/polygons/12").id == 12);
    CHECK(refusal(Method::get, "/map/polygons/x").error == "bad_id");
    CHECK(refusal(Method::get, "/map/polygons/12?x=1").error == "bad_query");
    CHECK(refusal(Method::post, "/map/polygons").status == 405);
    request<agent::GetMapProperties>(Method::get, "/map/properties");
    request<agent::GetMapStrings>(Method::get, "/map/strings");
    CHECK(refusal(Method::get, "/map/strings?x=1").error == "bad_query");
    CHECK(refusal(Method::post, "/map/properties").status == 405);
    request<agent::GetMapSlotRules>(Method::get, "/map/slots");
    CHECK(refusal(Method::get, "/map/slots?x=1").error == "bad_query");
    CHECK(refusal(Method::post, "/map/slots").status == 405);
    request<agent::GetTerrain>(Method::get, "/map/terrain");
    CHECK(refusal(Method::get, "/map/terrain?x=1").error == "bad_query");
    const auto terrainPoint = request<agent::GetTerrainPoint>(Method::get, "/map/terrain/at?x=12.5&y=-3");
    CHECK(terrainPoint.x == 12.5);
    CHECK(terrainPoint.y == -3);
    CHECK(refusal(Method::get, "/map/terrain/at?x=1").error == "bad_query");
    CHECK(refusal(Method::get, "/map/terrain/at?x=1&y=north").error == "bad_query");
    CHECK(refusal(Method::get, "/map/terrain/at?x=1&y=2&z=3").error == "bad_query");
    CHECK(refusal(Method::post, "/map/terrain/at?x=1&y=2").status == 405);
    // The snapshot: the layers built so far (water, heights, passability), every one when none is named;
    // the grid in cells and the region in world units.
    CHECK(request<agent::GetMapSnapshot>(Method::get, "/map/snapshot?layers=water").snapshotLayers ==
          std::vector<agent::SnapshotLayer>{agent::SnapshotLayer::water});
    CHECK(request<agent::GetMapSnapshot>(Method::get, "/map/snapshot").snapshotLayers ==
          std::vector<agent::SnapshotLayer>{agent::SnapshotLayer::water,
                                            agent::SnapshotLayer::heights,
                                            agent::SnapshotLayer::passability,
                                            agent::SnapshotLayer::textures});
    CHECK(request<agent::GetMapSnapshot>(Method::get, "/map/snapshot?layers=").snapshotLayers.empty());
    const auto gridded =
        request<agent::GetMapSnapshot>(Method::get,
                                       "/map/snapshot?layers=heights,passability&grid=40&region=0,0,800,600.5");
    CHECK(gridded.snapshotLayers ==
          std::vector<agent::SnapshotLayer>{agent::SnapshotLayer::heights, agent::SnapshotLayer::passability});
    CHECK(gridded.grid == 40);
    CHECK(gridded.snapshotRegion == agent::SnapshotRegion{0, 0, 800, 600.5});
    CHECK(request<agent::GetMapSnapshot>(Method::get, "/map/snapshot?layers=textures").snapshotLayers ==
          std::vector<agent::SnapshotLayer>{agent::SnapshotLayer::textures});
    CHECK(refusal(Method::get, "/map/snapshot?layers=areas").error == "layer_not_built");
    CHECK(refusal(Method::get, "/map/snapshot?layers=water,lava").error == "bad_query");
    CHECK(refusal(Method::get, "/map/snapshot?grid=0").error == "bad_query");
    CHECK(refusal(Method::get, "/map/snapshot?grid=2.5").error == "bad_query");
    CHECK(refusal(Method::get, "/map/snapshot?region=0,0,10").error == "bad_query");
    CHECK(refusal(Method::get, "/map/snapshot?region=10,0,0,10").error == "bad_query");
    CHECK(refusal(Method::get, "/map/snapshot?depth=4").error == "bad_query");
    CHECK(refusal(Method::post, "/map/snapshot").status == 405);
    CHECK(refusal(Method::get, "/state?x=1").error == "bad_query");
    CHECK(refusal(Method::post, "/state").status == 405);
    CHECK(refusal(Method::get, "/nothing").status == 404);
    CHECK(refusal(Method::other, "/nothing").status == 404);
}

TEST_CASE("Agent server: real requests over loopback, answered by updates only, async across them") {
    const TemporaryFolder temporaryFolder("agent-server");
    const auto& folder = temporaryFolder.path();
    makeGameFolder(folder);
    const auto dbPath = (folder / "store.sqlite").string();
    EditorCore core(dbPath);
    core.setSliceBudget(std::chrono::milliseconds(0));  // one step per update: map.open takes several

    CHECK(core.agentPort() == 0);  // off by default
    CHECK(core.send("agent.start\tx") == "error:bad_argument");
    CHECK(core.send("agent.start\t70000") == "error:bad_argument");
    REQUIRE(core.send("agent.start\t0").empty());  // a free port
    const auto port = core.agentPort();
    REQUIRE(port != 0);

    Client client(port);
    REQUIRE(client.connected);

    // GET / lists the endpoints.
    client.request("GET", "/");
    auto response = client.await(core);
    CHECK(response.status == 200);
    CHECK(response.has(R"("path":"/command")"));
    CHECK(response.head.find("Content-Type: application/json") != std::string::npos);

    // A command the core refuses at once: 400 with its error code and the editor's note.
    client.request("POST", "/command", "map.place\tTestTree\t10\t10\t0\t");
    response = client.await(core);
    CHECK(response.status == 400);
    CHECK(response.has(R"("error":"error:no_map")"));
    CHECK(response.has(R"("note":"No map is open")"));
    client.request("POST", "/command", "map.fly");
    CHECK(client.await(core).has(R"("error":"error:unknown_command")"));
    // The agent does not stop or move its own server.
    client.request("POST", "/command", "agent.stop");
    CHECK(client.await(core).has(R"("error":"error:agent_command")"));
    CHECK(core.agentPort() == port);

    // game.open: answered once its work is done.
    client.request("POST", "/command", "game.open\t" + argument(folder));
    response = client.await(core);
    CHECK(response.status == 200);
    CHECK(response.has(R"("ok":true,"done":true)"));
    CHECK(response.has(R"("state":"ready")"));

    client.request("GET", "/maps?search=test");
    response = client.await(core);
    CHECK(response.has(R"("path":"maps/test map/test map.map")"));
    client.request("GET", "/templates?search=tree");
    CHECK(client.await(core).has(R"("name":"TestTree")"));

    // map.open is written into the store a slice per update. The answer comes when the map is
    // ready, several updates later; another connection is answered meanwhile, at once.
    client.request("POST", "/command", "map.open\tmaps/test map/test map.map");
    core.update();  // reads the request and starts the map
    CHECK_FALSE(client.poll());
    Client other(port);
    other.request("GET", "/state");
    int updates = 0;
    response = other.await(core, &updates);
    CHECK(updates <= 2);  // accepted and read in one update, or the next when its bytes came late
    CHECK(response.status == 200);
    CHECK(response.has(R"("state":"loading")"));
    CHECK_FALSE(client.poll());
    response = client.await(core, &updates);
    CHECK(updates > 1);
    CHECK(response.status == 200);
    CHECK(response.has(R"("path":"maps/test map/test map.map")"));
    CHECK(response.has(R"("map":{"path":"maps/test map/test map.map","name":"Test Map","state":"ready")"));

    client.request("GET", "/map/players");
    response = client.await(core);
    CHECK(response.status == 200);
    CHECK(response.has(R"("players":[)"));

    // The map's END triggers: made with the triggers.* commands, read back as an agent reads them.
    for (const auto* command: {"triggers.category.add\tOil",
                               "triggers.add\tOil\tOil income",
                               "triggers.variable.add\tTension\tinteger\t0",
                               "triggers.line.add\tOil income\tevents/0\ttime.every(5)",
                               "triggers.line.add\tOil income\tactions/0\tset Tension = Tension + 1",
                               "triggers.add\t\t100% + more"}) {
        client.request("POST", "/command", command);
        response = client.await(core);
        INFO(command);
        CHECK(response.status == 200);
    }
    client.request("GET", "/map/triggers");
    response = client.await(core);
    CHECK(response.status == 200);
    CHECK(response.has(R"("categories":[{"name":"Oil","triggers":1,"purple":false}])"));
    CHECK(response.has(R"({"name":"Oil income","category":"Oil","enabled":true,"initially_on":true,)"));
    CHECK(response.has(R"("variables":[{"name":"Tension","type":"integer","initial_value":"0",)"));
    client.request("GET", "/map/triggers/Oil%20income");
    response = client.await(core);
    CHECK(response.status == 200);
    // Raw strings holding \" stay out of the CHECK macro: the preprocessor of older MSVC (14.42) breaks them there.
    const std::string_view oilIncomeEveryFiveSeconds =
        R"("text":"trigger \"Oil income\" category \"Oil\" {\n  events {\n    time.every(5)\n)";
    CHECK(response.has(oilIncomeEveryFiveSeconds));
    CHECK(response.has(R"("phrase":"Every 5 seconds of game time")"));
    CHECK(response.has(R"({"text":"5","path":"events/0/argument/0","type":"integer",)"));
    client.request("GET", "/map/triggers/100%25%20%2B%20more");  // "%" and "+" in a name
    response = client.await(core);
    CHECK(response.status == 200);
    CHECK(response.has(R"("name":"100% + more")"));
    client.request("GET", "/map/triggers/Nope");
    response = client.await(core);
    CHECK(response.status == 404);
    CHECK(response.has(R"("error":"no_trigger")"));
    client.request("GET", "/map/triggers.etg");
    response = client.await(core);
    CHECK(response.status == 200);
    const std::string_view wholeFileStart =
        R"({"ok":true,"text":"etg 2\n\ncategory \"Oil\"\n\nvariable integer Tension = 0\n)";
    CHECK(response.has(wholeFileStart));
    // A whole trigger in one request: its line breaks written \n in the one command line, and a
    // name with a backslash written \\. A line break as it is stays refused.
    client.request("POST",
                   "/command",
                   "triggers.set_text\tOil income\t"
                   R"(trigger "Oil income" category "Oil" {\n  events {\n    )"
                   R"(time.every(7)\n  }\n  actions {\n    set Tension = Tension + 2\n    // two lines\n  }\n}\n)");
    response = client.await(core);
    CHECK(response.status == 200);
    client.request("GET", "/map/triggers/Oil%20income");
    response = client.await(core);
    const std::string_view oilIncomeEverySevenSeconds =
        R"("text":"trigger \"Oil income\" category \"Oil\" {\n  events {\n    time.every(7)\n  }\n  )"
        R"(actions {\n    set Tension = Tension + 2\n    // two lines\n  }\n}\n")";
    CHECK(response.has(oilIncomeEverySevenSeconds));
    client.request("POST",
                   "/command",
                   "triggers.add\tOil\t"
                   R"(Back\\slash)");
    CHECK(client.await(core).status == 200);
    client.request("GET", "/map/triggers/Back%5Cslash");
    response = client.await(core);
    CHECK(response.status == 200);
    CHECK(response.has(R"("name":"Back\\slash")"));
    client.request("POST",
                   "/command",
                   "triggers.add\tOil\t"
                   R"(Back\slash)");
    response = client.await(core);
    CHECK(response.status == 400);
    CHECK(response.has(R"("error":"error:bad_argument")"));
    client.request("POST", "/command", "triggers.comment\tOil income\tone\ntwo");
    response = client.await(core);
    CHECK(response.status == 400);
    CHECK(response.has(R"("error":"one_command")"));
    client.request("POST", "/command", "triggers.delete\tBack\\\\slash");
    CHECK(client.await(core).status == 200);
    // The search finds a function by its phrase too; its parameter types are a list.
    client.request("GET", "/triggers/functions?search=game+time");
    response = client.await(core);
    CHECK(response.status == 200);
    CHECK(response.has(R"({"id":"time.every","kind":"event",)"));
    CHECK(response.has(R"("parameters":["integer"],"returns":"",)"));
    client.request("GET", "/triggers/functions?search=income+of");
    response = client.await(core);
    CHECK(response.has(R"("parameters":["object_type","integer"],)"));
    client.request("GET", "/triggers/functions?search=map+init");
    response = client.await(core);
    CHECK(response.has(R"("parameters":[],)"));
    // The radar event: its "?" help and its parameter types, for an agent as for the pickers.
    client.request("GET", "/triggers/functions?search=radar");
    response = client.await(core);
    CHECK(response.has(R"({"id":"radar.create_event","kind":"action",)"));
    CHECK(response.has(R"("parameters":["object","radar_event_type"],)"));
    CHECK(response.has("OBJECT_CREATE_RADAR_EVENT"));
    CHECK(response.has(R"({"id":"radar_event_type","kind":"call",)"));

    // map.place: done in the next update; the answer names the new object.
    client.request("POST", "/command", "map.place\tTestTree\t12.5\t7\t0\t");
    response = client.await(core);
    CHECK(response.status == 200);
    CHECK(response.has(R"("ok":true,"done":true)"));
    const auto objectAt = response.body.find(R"("object":)");
    REQUIRE(objectAt != std::string::npos);
    const auto placed = std::atoll(response.body.c_str() + objectAt + 9);
    REQUIRE(placed > 0);
    client.request("GET", "/map/objects/" + std::to_string(placed));
    response = client.await(core);
    CHECK(response.status == 200);
    CHECK(response.has(R"("template":"TestTree")"));
    CHECK(response.has(R"("x":12.5,"y":7.0,)"));
    CHECK(response.has(R"("properties":[)"));
    client.request("GET", "/map/objects?template=TestTree");
    CHECK(client.await(core).has(R"("id":)" + std::to_string(placed) + ","));
    client.request("GET", "/map/objects/999999");
    CHECK(client.await(core).status == 404);

    // An edit the editor refuses when it runs: 409 with the note.
    client.request("POST", "/command", "map.move\t999999\t1\t1");
    response = client.await(core);
    CHECK(response.status == 409);
    CHECK(response.has(R"("error":"error:refused")"));
    CHECK(response.has(R"("note":"No such object")"));

    // Selection through the inspector's command, read back.
    client.request("POST", "/command", "selection.set\t" + std::to_string(placed));
    CHECK(client.await(core).status == 200);
    client.request("GET", "/map/selection");
    CHECK(client.await(core).has(R"("ids":[)" + std::to_string(placed) + "]"));

    // wait=none: 202 at once; GET /wait waits for the map's models too.
    client.request("POST", "/command?wait=none", "map.undo");
    response = client.await(core, &updates);
    CHECK(response.status == 202);
    CHECK(response.has(R"("done":false)"));
    client.request("GET", "/wait?until=models");
    response = client.await(core);
    CHECK(response.status == 200);
    CHECK(response.has(R"("done":true)"));
    CHECK(response.has(R"("pending_jobs":0)"));
    CHECK_FALSE(core.hasPendingWork());

    // A wait whose time is up: 202, not done; the work goes on.
    client.request("POST", "/command?timeout=1", "map.open\tmaps/test map/test map.map");
    core.update();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    response = client.await(core);
    CHECK(response.status == 202);
    CHECK(response.has(R"("done":false)"));
    CHECK(core.hasPendingWork());
    client.request("GET", "/wait");
    CHECK(client.await(core).has(R"("state":"ready")"));

    // Keep-alive with pipelining: two requests sent at once, two answers in order.
    client.request("GET", "/map/selection");
    client.request("POST", "/command", "map.redo");
    CHECK(client.await(core).has(R"("ids":)"));
    CHECK(client.await(core).has(R"("done":true)"));

    // A client that gives up while it waits: its wait is dropped.
    {
        Client leaving(port);
        leaving.request("POST", "/command", "map.open\tmaps/test map/test map.map");
        core.update();
    }
    while (core.hasPendingWork()) {
        core.update();
    }
    client.request("GET", "/state");
    CHECK(client.await(core).status == 200);

    // Browsers are refused: an Origin header (a web page) or another host name (DNS rebinding).
    Client page(port);
    page.request("POST", "/command", "map.undo", "Origin: http://example.com\r\n");
    response = page.await(core);
    CHECK(response.status == 403);
    CHECK(page.closedBy(core));
    Client rebound(port);
    rebound.sendRaw("GET /state HTTP/1.1\r\nHost: evil.example:47800\r\n\r\n");
    CHECK(rebound.await(core).status == 403);
    Client local(port);
    local.sendRaw("GET /state HTTP/1.1\r\nHost: localhost:47800\r\n\r\n");
    CHECK(local.await(core).status == 200);
    // Malformed: no Host, chunked body, a huge body.
    Client noHost(port);
    noHost.sendRaw("GET /state HTTP/1.1\r\n\r\n");
    CHECK(noHost.await(core).status == 400);
    Client chunked(port);
    chunked.sendRaw("POST /command HTTP/1.1\r\nHost: 127.0.0.1\r\nTransfer-Encoding: chunked\r\n\r\n");
    CHECK(chunked.await(core).status == 501);
    Client huge(port);
    huge.sendRaw("POST /command HTTP/1.1\r\nHost: 127.0.0.1\r\nContent-Length: 99999999\r\n\r\n");
    CHECK(huge.await(core).status == 413);
    // HTTP/1.0 closes after its answer.
    Client old(port);
    old.sendRaw("GET /state HTTP/1.0\r\n\r\n");
    CHECK(old.await(core).status == 200);
    CHECK(old.closedBy(core));

    // agent.stop closes it; a new connection is refused.
    REQUIRE(core.send("agent.stop").empty());
    CHECK(core.agentPort() == 0);
    Client late(port);
    CHECK_FALSE(late.connected);
}

TEST_CASE("Agent server: a map's slot rules over loopback, made with commands and read back") {
    const TemporaryFolder temporaryFolder("agent-server-slot-rules");
    const auto& folder = temporaryFolder.path();
    makeGameFolder(folder);
    writeBig(folder / "MapsZH.big", {{"Maps\\Test Map\\Test Map.map", refPack(testMap(2))}});
    const auto dbPath = (folder / "store.sqlite").string();
    EditorCore core(dbPath);
    REQUIRE(core.send("agent.start\t0").empty());
    Client client(core.agentPort());
    REQUIRE(client.connected);
    for (const auto& command: {"game.open\t" + argument(folder), std::string("map.open\tmaps/test map/test map.map")}) {
        client.request("POST", "/command", command);
        REQUIRE(client.await(core).status == 200);
    }

    client.request("GET", "/map/slots");
    auto response = client.await(core);
    CHECK(response.status == 200);
    CHECK(response.body == R"({"ok":true,"slot_rules":{"slots":[],"rules":[],"problem":""}})");

    for (const auto* command: {"map.slots.add",
                               "map.slots.add",
                               "map.slots.add",
                               "map.slots.set\t0\tcontroller\thuman",
                               "map.slots.set\t0\tstart_positions\tnone",
                               "map.slots.set\t1\tcontroller\tmap",
                               "map.slots.set\t2\tcontroller\tmap",
                               "map.slots.set\t2\tcontroller_locked\t1",
                               "map.slots.set\t2\tfactions\tFactionAmerica;FactionChina;FactionGLA",
                               "map.slots.set\t2\tdifficulty\thard",
                               "map.slots.set\t2\tstart_positions\t1;2",
                               "map.slots.set\t2\tteams\t2",
                               "map.slots.set\t2\tstarting_objects\tnone",
                               "map.slots.set\t2\tstarting_money\t0",
                               "map.rules.set\tgeneral_powers\toff",
                               "map.rules.set\tvictory\ttriggers"}) {
        client.request("POST", "/command", command);
        response = client.await(core);
        INFO(command);
        CHECK(response.status == 200);
    }
    client.request("GET", "/map/slots");
    response = client.await(core);
    CHECK(response.status == 200);
    CHECK(response.has(
        R"({"position":2,"controller":"map","controller_locked":true,)"
        R"("factions":"FactionAmerica;FactionChina;FactionGLA","faction_hidden":false,"difficulty":"hard",)"
        R"("difficulty_locked":false,"start_positions":"1;2","teams":"2","starting_objects":"none",)"
        R"("starting_money":"0"})"));
    CHECK(response.has(
        R"("rules":[{"key":"general_powers","value":"off"},{"key":"victory","value":"triggers"}],"problem":""})"));

    // A rule the map cannot play: kept, and the answer says why.
    client.request("POST", "/command", "map.slots.set\t0\tcontroller\tcomputer");
    CHECK(client.await(core).status == 200);
    client.request("GET", "/map/slots");
    CHECK(client.await(core).has(R"("problem":"map_slots: no slot a human may take")"));

    // One that is not read: a 400 with the parser's code.
    client.request("POST", "/command", "map.slots.set\t0\tcontroller\trobot");
    response = client.await(core);
    CHECK(response.status == 400);
    CHECK(response.has(R"("error":"error:bad_argument")"));
}

TEST_CASE("Agent server: END_EDITOR_AGENT starts it through the C ABI") {
    const TemporaryFolder temporaryFolder("agent-env");
    const auto& folder = temporaryFolder.path();
    const auto dbPath = (folder / "store.sqlite").string();
    // A port of its own: another run of the tests (another checkout) may hold the first one tried.
    std::uint16_t port = 0;
    for (std::uint16_t candidate = 47911; candidate < 47961 && port == 0; ++candidate) {
        const auto setting = std::to_string(candidate);
#ifdef _WIN32
        _putenv_s("END_EDITOR_AGENT", setting.c_str());
#else
        setenv("END_EDITOR_AGENT", setting.c_str(), 1);
#endif
        REQUIRE(end_editor_initialize(dbPath.c_str()));
#ifdef _WIN32
        _putenv_s("END_EDITOR_AGENT", "");
#else
        unsetenv("END_EDITOR_AGENT");
#endif
        if (end_editor_agent_port() == candidate) {
            port = candidate;
        } else {
            end_editor_shutdown();  // the port is taken: the core started without its server
        }
    }
    REQUIRE(port != 0);
    Client client(port);
    REQUIRE(client.connected);
    client.request("GET", "/state");
    std::optional<Response> response;
    for (int i = 0; i < 200 && !response; ++i) {
        end_editor_update();  // the clients' tick, idle
        response = client.poll();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE(response);
    CHECK(response->status == 200);
    CHECK(response->has(R"("status":{"state":"idle")"));
    CHECK(std::string(end_editor_send("agent.stop")).empty());
    end_editor_shutdown();
}
