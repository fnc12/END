// Headless harness: drives the core through the C ABI, the way a client does, and prints what
// the store holds.
//   end-editor-cli <game folder> [--base <base Generals folder>] [--db <path>]
//                  [--model <name> | --object <object name>] [--anim <animation>] [--all-models]
//                  [--map <path>] [--all-maps]
// --object opens the object's model with what its Draw module hides when idle, like the app.
// --all-models opens the model of every object and prints a summary of what failed.
// --map opens one map (a path from the maps table or a .map file) and waits for its models.
// --all-maps opens every listed map (without models) and counts errors and warnings, and sums up
//                  their scripts (map_scripts...: players, groups, scripts, conditions and actions,
//                  those without a template or with other parameters than it; each one printed).
// --roundtrip-maps <folder> opens every listed map, saves it unchanged into the folder (map.save, an
//                  END map) and compares the EA .map bytes inside it (map_chunks) with the unpacked
//                  original, byte for byte.
// --reencode-terrain  reads every listed map's terrain (HeightMapData, BlendTileData) into the core's
//                  model and encodes it again (terrain/terrain_encoder.h): a map in the versions the
//                  encoder writes (4 and 8) must come out byte for byte, an older one (BlendTileData 6,
//                  7) written in them must read back to the same terrain; prints the versions met and
//                  every difference.
// --edit-maps <folder> opens every listed map, moves, turns, deletes and places objects (with an
//                  undo and a redo), raises one and edits its properties, copies and pastes it,
//                  places a linked pair of waypoints and a road, draws a polygon trigger (moves a
//                  point of it, renames it), saves, opens the saved file and checks what it holds
//                  (an END map; and that its preview .tga is inside it). First, on the map as opened:
//                  a raise stroke (lower where the ground is high) of the mouse commands (map.press,
//                  map.drag, map.release) in the middle must change the ground in one undo step, and its undo must give back the
//                  map's bytes as they were (map_chunks of a save before and after). The same for a paint stroke
//                  (terrain phase T3: GrassType1, or SandType2 where the middle is GrassType1): its cells and
//                  blends change in one undo step, the undo gives the bytes back (a map that would pass a limit
//                  of the engine refuses it, and is counted so). And for a Passability brush stroke (terrain
//                  phase T5: impassable, or passable where the middle is impassable already): its bits change in
//                  one undo step, the undo gives the bytes back.
// --play-maps <user Maps folder> saves every listed map twice into the folder, the way the game
//                  finds user maps (<folder>/<name>/<name>.endmap): untouched (EdU<n>) and edited (EdE<n>:
//                  an object moved and one turned, three vehicles placed in the middle, a path of three
//                  waypoints, a road segment). Prints one line per map for scripts/qa/editor:
//                  PLAYMAP <n> <original path> <untouched file> <edited file> <vehicles placed>
// --roundtrip-map-ini  reads every map.ini and map.str of the game's maps into the editor's map layer
//                  and renders them back: each must come out byte for byte; prints what the layer
//                  finds in each (its objects, errors and warnings).
// --script-templates <repository>  reads the script templates from the engine's Scripts.h and
//                  ScriptEngine.cpp (tools/script_template_source.h) and writes the core's tables of
//                  them, src/script_parameter_types.inc and src/script_templates.inc, next to this
//                  file's sources (needs no game folder).
// --end-map <in.map> <triggers.etg> <out.endmap> [<raw trigger row>]  an END map file for the game's
//                  test maps (tools/end_map_maker.h): the EA map (and its map.ini and map.str) converted, with the
//                  trigger set of the text and, when given, one more trigger row exactly as the file
//                  holds it (needs no game folder).
// <game folder> [--base <folder>] --render-map-preview <map.endmap or .map> <long side> <out.png>  the map's
//                  preview (heights, tile colors, water, lit slopes) as a PNG with the playable area's shape, <long
//                  side> pixels on its longer side (tools/map_preview_maker.h; the website's map pages).
// --serve <port>   opens the game and runs the agent server on 127.0.0.1:<port> (47800 the
//                  default; README "Agent server") until it is stopped: a headless editor an agent
//                  drives over HTTP. The loop ticks the core every 10 ms when it is idle.
#include "end_editor/editor_core_c.h"

#include "command_argument_codec.h"
#include "end_map/end_map_reader.h"
#include "compression.h"
#include "game_catalog.h"
#include "game_data.h"
#include "game_files.h"
#include "map_file.h"
#include "map_layer.h"
#include "map_strings.h"
#include "new_map/new_map_size.h"
#include "cameo_maker.h"
#include "end_map_maker.h"
#include "map_preview_maker.h"
#include "script_template_source.h"
#include "storage.h"
#include "terrain/terrain_encoder.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <thread>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>
#include <vector>

namespace {
    using namespace end_editor;
    using namespace sqlite_orm;

    // The store, read like a client reads it: its own connection, never written (sync_schema is
    // not called; sqlite_orm 1.9.1 opens every connection read-write).
    std::optional<Storage> db;

    // Values printed the way SQLite turns them into text.
    void put(const std::string& value) {
        std::fputs(value.c_str(), stdout);
    }
    void put(bool value) {
        std::fputs(value ? "1" : "0", stdout);
    }
    void put(double value) {
        // SQLite's "%!.15g": a REAL always shows a decimal point.
        char text[40];
        std::snprintf(text, sizeof(text), "%.15g", value);
        std::string_view view(text);
        if (view.find_first_of(".ein") == std::string_view::npos) {
            std::printf("%s.0", text);
        } else if (const auto e = view.find('e');
                   e != std::string_view::npos && view.find('.') == std::string_view::npos) {
            std::printf("%.*s.0%s", int(e), text, text + e);
        } else {
            std::fputs(text, stdout);
        }
    }
    template<class T, std::enable_if_t<std::is_integral_v<T>, bool> = true>
    void put(T value) {
        std::printf("%lld", static_cast<long long>(value));
    }
    template<class T>
    void put(const std::unique_ptr<T>& value) {  // NULL prints nothing
        if (value) {
            put(*value);
        }
    }

    template<class... T>
    void printRow(const T&... values) {
        bool first = true;
        ((std::fputs(first ? "" : " | ", stdout), first = false, put(values)), ...);
        std::fputs("\n", stdout);
    }

    template<class T>
    struct IsTuple : std::false_type {};
    template<class... T>
    struct IsTuple<std::tuple<T...>> : std::true_type {};

    // Prints every row of a select, one line per row, columns separated by " | ".
    template<class Select>
    void print(Select expression) {
        for (auto&& row: db->iterate(std::move(expression))) {
            if constexpr (IsTuple<std::remove_cvref_t<decltype(row)>>::value) {
                std::apply(
                    [](const auto&... values) {
                        printRow(values...);
                    },
                    row);
            } else {
                printRow(row);
            }
        }
    }

    // The row of a select that asks for one (limit(1)), if there is one.
    template<class T>
    std::optional<T> front(std::vector<T> rows) {
        if (rows.empty()) {
            return std::nullopt;
        }
        return std::move(rows.front());
    }

    std::string savedPath() {
        return front(db->select(&MapRow::savedPath, where(c(&MapRow::id) == 1), limit(1))).value_or("");
    }
    std::string editMessage() {
        return front(db->select(&MapRow::editMessage, where(c(&MapRow::id) == 1), limit(1))).value_or("");
    }
    // The middle of the open map's playable area.
    std::pair<double, double> playableMiddle() {
        const auto area = front(
            db->select(columns(&MapRow::playableX0, &MapRow::playableY0, &MapRow::playableX1, &MapRow::playableY1),
                       where(c(&MapRow::id) == 1),
                       limit(1)));
        if (!area) {
            return {0, 0};
        }
        const auto& [x0, y0, x1, y1] = *area;
        return {(x0 + x1) / 2, (y0 + y1) / 2};
    }
    // The team a placed object gets: the neutral player's, else the first player's.
    std::optional<std::string> firstTeam() {
        return front(db->select(&MapPlayerRow::team,
                                multi_order_by(order_by(&MapPlayerRow::neutral).desc(), order_by(&MapPlayerRow::id)),
                                limit(1)));
    }
    std::optional<std::string> firstRoad() {
        return front(db->select(&RoadTypeRow::name,
                                where(c(&RoadTypeRow::bridge) == false),
                                order_by(&RoadTypeRow::id),
                                limit(1)));
    }
    // Map paths in path order, those with `only` in them (instr() of "" is 1: all of them). The whole
    // list is needed before the loops open the maps: a statement left open while the core writes
    // would keep this connection on the old snapshot (and hold back the WAL checkpoint).
    std::vector<std::string> mapPaths(const std::string& only) {
        return db->select(&MapListRow::path, where(instr(&MapListRow::path, only) > 0), order_by(&MapListRow::path));
    }
    template<class Condition>
    std::vector<std::string> mapPaths(const std::string& only, Condition condition) {
        return db->select(&MapListRow::path,
                          where(instr(&MapListRow::path, only) > 0 and std::move(condition)),
                          order_by(&MapListRow::path));
    }

    // One argument of a command, escaped (\n, \t, \\): a Windows path's backslashes too.
    std::string arg(std::string_view text) {
        return end_editor::commands::CommandArgumentCodec().encode(text);
    }

    // What an END map file holds; nullopt when it cannot be read.
    std::optional<end_map::MapContent> endMapContent(const std::string& path) {
        std::ifstream file(std::filesystem::path(path), std::ios::binary);
        const std::string bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        auto read = end_map::EndMapReader().read(bytes);
        if (!std::holds_alternative<end_map::MapContent>(read)) {
            return std::nullopt;
        }
        return std::get<end_map::MapContent>(std::move(read));
    }

    // The EA .map bytes inside an END map (its map_chunks); "" when there are none.
    std::string endMapChunks(const std::string& path) {
        const auto content = endMapContent(path);
        if (!content) {
            return {};
        }
        return {content->mapChunks.bytes.begin(), content->mapChunks.bytes.end()};
    }

    // The size of the preview inside an END map (0 when it has none).
    std::size_t endMapPreviewSize(const std::string& path) {
        const auto content = endMapContent(path);
        if (!content) {
            return 0;
        }
        for (const auto& mapFile: content->mapFiles) {
            if (mapFile.name == "preview.tga") {
                return mapFile.bytes.size();
            }
        }
        return 0;
    }

    bool send(const std::string& command) {
        const std::string result = end_editor_send(command.c_str());
        if (!result.empty()) {
            std::fprintf(stderr, "%s: %s\n", command.c_str(), result.c_str());
            return false;
        }
        end_editor_update();
        return true;
    }
}

namespace {
    // --roundtrip-map-ini: the map layer over the game's own map.ini files (read with the core's code).
    int roundTripMapIni(const std::string& gameDir, const std::string& baseDir) {
        std::vector<std::filesystem::path> folders{gameDir};
        if (!baseDir.empty()) {
            folders.emplace_back(baseDir);
        }
        GameFiles files;
        auto scan = scanGameData(folders, files);
        if (!scan.error.empty()) {
            std::fprintf(stderr, "%s\n", scan.error.c_str());
            return 1;
        }
        std::map<std::string, std::size_t, std::less<>> byName;
        for (std::size_t i = 0; i < scan.objects.size(); ++i) {
            byName.emplace(scan.objects[i].name, i);
        }
        GameCatalog catalog;
        std::vector<std::string> warnings;
        catalog.read(files, warnings);
        MapLayer layer;
        layer.setGame(MapLayer::Game{&files,
                                     &catalog,
                                     [&](std::string_view name) -> const ObjectInfo* {
                                         const auto found = byName.find(name);
                                         return found == byName.end() ? nullptr : &scan.objects[found->second];
                                     },
                                     &scan.objects});
        std::printf("game: %zu objects, %zu buttons, %zu command sets, %zu weapons, %zu strings\n",
                    scan.objects.size(),
                    catalog.buttons.size(),
                    catalog.commandSets.size(),
                    catalog.weapons.size(),
                    catalog.strings.size());
        int files_ = 0, failed = 0;
        std::string bytes;
        files.forEachPath([&](const std::string& path) {
            const bool ini = path.size() > 8 && path.compare(path.size() - 8, 8, "/map.ini") == 0;
            const bool str = path.size() > 8 && path.compare(path.size() - 8, 8, "/map.str") == 0;
            if (path.rfind("maps/", 0) != 0 || (!ini && !str) || !files.read(path, bytes)) {
                return;
            }
            ++files_;
            const auto rendered = ini ? ini::Document::parse(bytes).render() : MapStrings::parse(bytes).render();
            const bool same = rendered == bytes;
            failed += same ? 0 : 1;
            if (ini) {
                layer.load(bytes, std::nullopt);
                int errors = 0, warnings = 0;
                for (const auto& note: layer.notes()) {
                    (note.level == NoteLevel::error ? errors : warnings) += 1;
                }
                std::printf("%s %s %zu bytes, %zu objects, %d errors, %d warnings\n",
                            same ? "same" : "DIFFERENT",
                            path.c_str(),
                            bytes.size(),
                            layer.objects().size(),
                            errors,
                            warnings);
                for (const auto& note: layer.notes()) {
                    std::printf("    %s: %s\n", std::string(noteLevelName(note.level)).c_str(), note.text.c_str());
                }
            } else {
                std::size_t entries = 0;
                MapStrings::parse(bytes).forEach([&](const std::string&, const std::string&) {
                    ++entries;
                });
                std::printf("%s %s %zu bytes, %zu strings\n",
                            same ? "same" : "DIFFERENT",
                            path.c_str(),
                            bytes.size(),
                            entries);
            }
        });
        std::printf("%d files, %d not the same\n", files_, failed);
        return failed == 0 ? 0 : 1;
    }
}

namespace {
    // --script-templates: the generated tables of the core (src/script_templates.h).
    int writeScriptTemplates(const std::string& repository) {
        end_editor_tools::SourceTemplates templates;
        std::string error;
        if (!end_editor_tools::readScriptTemplateSources(repository, templates, error)) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
        const auto source = std::filesystem::path(END_EDITOR_CORE_SOURCE_DIR);
        const std::pair<const char*, std::string> files[] = {
            {"script_parameter_types.inc", end_editor_tools::renderParameterTypes(templates)},
            {"script_templates.inc", end_editor_tools::renderTemplates(templates)}};
        for (const auto& [name, text]: files) {
            std::ofstream file(source / name, std::ios::binary);
            file << text;
            if (!file) {
                std::fprintf(stderr, "cannot write %s\n", (source / name).string().c_str());
                return 1;
            }
        }
        std::printf("%zu parameter types, %zu conditions, %zu actions -> %s\n",
                    templates.parameterTypes.size(),
                    templates.conditions.size(),
                    templates.actions.size(),
                    source.string().c_str());
        return 0;
    }
}

int main(int argc, char** argv) {
    std::string gameDir, baseDir, dbArg, modelName, objectName, animation;
    bool allModels = false, allMaps = false;
    std::string mapPath, roundTripDir, editDir, onlyMaps, playDir;
    std::optional<std::string> servePort;
    bool roundTripIni = false;
    bool reencodeTerrain = false;
    bool buildOfficialMaps = false;
    std::string newMapSizesDir;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        const auto next = [&]() {
            return i + 1 < argc ? std::string(argv[++i]) : std::string();
        };
        if (arg == "--base") {
            baseDir = next();
        } else if (arg == "--db") {
            dbArg = next();
        } else if (arg == "--model") {
            modelName = next();
        } else if (arg == "--object") {
            objectName = next();
        } else if (arg == "--anim") {
            animation = next();
        } else if (arg == "--all-models") {
            allModels = true;
        } else if (arg == "--map") {
            mapPath = next();
        } else if (arg == "--all-maps") {
            allMaps = true;
        } else if (arg == "--roundtrip-maps") {
            roundTripDir = next();
        } else if (arg == "--edit-maps") {
            editDir = next();
        } else if (arg == "--play-maps") {
            playDir = next();
        } else if (arg == "--new-map-sizes") {
            newMapSizesDir = next();  // a user Maps folder to write the measured new maps into
        } else if (arg == "--reencode-terrain") {
            reencodeTerrain = true;
        } else if (arg == "--roundtrip-map-ini") {
            roundTripIni = true;
        } else if (arg == "--build-official-maps") {
            // END's map builders (scripts/release/build-end-maps.sh): saves under official map names.
            buildOfficialMaps = true;
        } else if (arg == "--serve") {
            servePort = next();
        } else if (arg == "--script-templates") {
            return writeScriptTemplates(next());
        } else if (arg == "--end-map") {
            const std::string inputMap = next();
            const std::string triggerSet = next();
            const std::string outputMap = next();
            std::optional<std::filesystem::path> rawRow;
            if (i + 1 < argc) {
                rawRow = next();
            }
            const std::string problem = end_editor_tools::EndMapMaker().make(inputMap, triggerSet, outputMap, rawRow);
            if (!problem.empty()) {
                std::fprintf(stderr, "%s\n", problem.c_str());
                return 1;
            }
            return 0;
        } else if (arg == "--render-cameo") {
            // <ini file> <image name> <out.png>: a ModelCameo block drawn as the game draws it (needs the game folder
            // before it, and --base before it for the base game's files).
            const std::string iniPath = next();
            const std::string imageName = next();
            const std::string outputPath = next();
            std::vector<std::filesystem::path> folders{gameDir};
            if (!baseDir.empty()) {
                folders.emplace_back(baseDir);
            }
            return end_editor_tools::CameoMaker().make(folders, iniPath, imageName, outputPath);
        } else if (arg == "--render-map-preview") {
            // <map.endmap or .map> <long side> <out.png>: the map's preview with its own shape (MapPreviewMaker; needs
            // the game folder before it, and --base before it for the base game's files).
            const std::string mapPath = next();
            const std::string longSide = next();
            const std::string outputPath = next();
            std::vector<std::filesystem::path> folders{gameDir};
            if (!baseDir.empty()) {
                folders.emplace_back(baseDir);
            }
            return end_editor_tools::MapPreviewMaker().make(folders, mapPath, std::atoi(longSide.c_str()), outputPath);
        } else if (arg == "--only") {
            onlyMaps = next();  // --all-maps, --edit-maps: only maps whose path has this text
        } else {
            gameDir = arg;
        }
    }
    if (gameDir.empty()) {
        std::fprintf(stderr,
                     "usage: %s <game folder> [--base <folder>] [--db <path>] [--model <name> [--anim <a>]] "
                     "[--all-models]\n",
                     argv[0]);
        return 2;
    }
    if (roundTripIni) {
        return roundTripMapIni(gameDir, baseDir);
    }
    if (!end_editor_initialize(dbArg.empty() ? nullptr : dbArg.c_str())) {
        std::fprintf(stderr, "cannot open the store\n");
        return 1;
    }
    if (buildOfficialMaps) {
        end_editor_allow_official_map_saves();
    }
    const std::string dbPath = end_editor_db_path();
    // Read the store like a client would, with its own connection.
    try {
        db.emplace(makeStorage(dbPath, {.open_forever = true, .open_mode = sqlite_orm::db_open_mode::readonly}));
    } catch (const std::system_error& error) {
        std::fprintf(stderr, "cannot read %s: %s\n", dbPath.c_str(), error.what());
        return 1;
    }

    if (!send("game.open\t" + arg(gameDir) + (baseDir.empty() ? "" : "\t" + arg(baseDir)))) {
        return 1;
    }
    if (servePort) {
        const std::string start = servePort->empty() ? "agent.start" : "agent.start\t" + *servePort;
        const std::string result = end_editor_send(start.c_str());
        if (!result.empty()) {
            std::fprintf(stderr, "%s: %s\n", start.c_str(), result.c_str());
            return 1;
        }
        std::printf("store: %s\nagent server: http://127.0.0.1:%s\n",
                    dbPath.c_str(),
                    servePort->empty() ? "47800" : servePort->c_str());
        std::fflush(stdout);
        // The host's tick, like a client's timer: update after update while there is work.
        for (;;) {
            end_editor_update();
            if (end_editor_pending_work() == 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        }
    }
    std::printf("store: %s\n", dbPath.c_str());
    print(select(columns(&StatusRow::state, &StatusRow::message)));
    std::printf("-- objects per side\n");
    print(select(columns(&ObjectRow::side, count()), group_by(&ObjectRow::side), order_by(count()).desc(), limit(10)));
    std::printf("-- playable factions (play.faction)\n");
    print(select(columns(&FactionRow::name, &FactionRow::side), order_by(&FactionRow::id)));
    std::printf("-- player colors (play.color; idx is -testMapColor)\n");
    print(select(columns(&PlayerColorRow::index, &PlayerColorRow::name, &PlayerColorRow::rgb),
                 order_by(&PlayerColorRow::index)));
    std::printf("-- warnings (first 20)\n");
    print(select(&WarningRow::text, limit(20)));

    std::string openCommand = modelName.empty() ? "" : "model.open\t" + arg(modelName);
    if (!objectName.empty()) {
        const auto row =
            front(db->select(columns(&ObjectRow::model, &ObjectRow::muzzleFlashes, &ObjectRow::hiddenSubObjects),
                             where(c(&ObjectRow::name) == objectName),
                             limit(1)));
        if (!row) {
            std::fprintf(stderr, "no object %s\n", objectName.c_str());
            return 1;
        }
        const auto& [model, muzzleFlashes, hidden] = *row;
        const auto request = arg(model) + "\t" + arg(muzzleFlashes) + "\t" + arg(hidden);
        openCommand = "model.open\t" + request;
        std::printf("-- object %s: %s\n", objectName.c_str(), request.c_str());
    }
    if (!openCommand.empty()) {
        send(openCommand);
        if (!animation.empty()) {
            send("model.animation\t" + arg(animation));
        }
        std::printf("-- model\n");
        print(select(columns(&ModelRow::name,
                             &ModelRow::state,
                             &ModelRow::message,
                             &ModelRow::boneCount,
                             &ModelRow::animation,
                             &ModelRow::frameCount,
                             &ModelRow::frameRate,
                             length(&ModelRow::pose),
                             &ModelRow::minX,
                             &ModelRow::minY,
                             &ModelRow::minZ,
                             &ModelRow::maxX,
                             &ModelRow::maxY,
                             &ModelRow::maxZ)));
        std::printf("-- parts\n");
        for (const auto& [mesh, texture, bone, skinned, hidden, blend, houseColor, vertexBytes, indexBytes]:
             db->iterate(select(columns(&ModelPartRow::mesh,
                                        &ModelPartRow::texture,
                                        &ModelPartRow::bone,
                                        &ModelPartRow::skinned,
                                        &ModelPartRow::hidden,
                                        &ModelPartRow::blend,
                                        &ModelPartRow::houseColor,
                                        length(&ModelPartRow::vertices),
                                        length(&ModelPartRow::indices))))) {
            printRow(mesh, texture, bone, skinned, hidden, blend, houseColor, vertexBytes / 36, indexBytes / 12);
        }
        std::printf("-- textures\n");
        print(select(columns(&ModelTextureRow::name, &ModelTextureRow::width, &ModelTextureRow::height)));
        std::printf("-- animations\n");
        print(select(columns(&ModelAnimationRow::name, &ModelAnimationRow::frameCount, &ModelAnimationRow::frameRate)));
    }

    if (allModels) {
        // Read into a list before the models are opened (see mapPaths()).
        const auto models =
            db->select(distinct(&ObjectRow::model), where(c(&ObjectRow::model) != ""), order_by(&ObjectRow::model));
        std::map<std::string, int> errors;
        std::vector<std::string> failed;
        int ready = 0, withAnimations = 0, untextured = 0;
        for (const auto& model: models) {
            send("model.open\t" + arg(model));
            const auto [state, message] =
                front(db->select(columns(&ModelRow::state, &ModelRow::message), where(c(&ModelRow::id) == 1), limit(1)))
                    .value_or(std::tuple<std::string, std::string>());
            if (state.rfind("ready", 0) == 0) {
                ++ready;
                withAnimations += db->count<ModelAnimationRow>() != 0;
                untextured += db->count<ModelTextureRow>() == 0;
            } else {
                ++errors[message.substr(0, message.find(' ', message.find(' ') + 1))];
                failed.push_back(model);
            }
        }
        std::printf("-- all models: %zu, ready %d (with animations %d, without textures %d)\n",
                    models.size(),
                    ready,
                    withAnimations,
                    untextured);
        for (const auto& [kind, count]: errors) {
            std::printf("   %d x %s...\n", count, kind.c_str());
        }
        for (std::size_t i = 0; i < failed.size() && i < 20; ++i) {
            std::printf("   failed: %s\n", failed[i].c_str());
        }
    }
    if (!mapPath.empty()) {
        if (!send("map.open\t" + arg(mapPath))) {
            return 1;
        }
        while (end_editor_pending_work() > 0) {
            end_editor_update();
        }
        std::printf("-- map\n");
        if (const auto map = front(db->select(columns(&MapRow::name,
                                                      &MapRow::state,
                                                      &MapRow::message,
                                                      &MapRow::width,
                                                      &MapRow::height,
                                                      &MapRow::border,
                                                      &MapRow::playableX1,
                                                      &MapRow::playableY1,
                                                      &MapRow::timeOfDay,
                                                      &MapRow::modelsLoaded,
                                                      &MapRow::modelCount),
                                              where(c(&MapRow::id) == 1),
                                              limit(1)))) {
            const auto& [name, state, message, width, height, border, x1, y1, timeOfDay, loaded, models] = *map;
            printRow(name,
                     state,
                     message,
                     width,
                     height,
                     border,
                     x1,
                     y1,
                     timeOfDay,
                     std::to_string(loaded) + "/" + std::to_string(models));
        }
        std::printf("-- map warnings\n");
        print(select(&MapWarningRow::text));
        std::printf("-- objects by kind\n");
        print(select(columns(&MapObjectRow::kind, count()), group_by(&MapObjectRow::kind)));
        std::printf("-- models: state, count\n");
        print(select(columns(&MapModelRow::state, count()), group_by(&MapModelRow::state)));
        for (const auto& [name, message]: db->iterate(select(columns(&MapModelRow::name, &MapModelRow::message),
                                                             where(c(&MapModelRow::state) != "ready"),
                                                             limit(20)))) {
            std::printf("failed: %s: %s\n", name.c_str(), message.c_str());
        }
        std::printf("-- terrain chunks, vertices, textures\n");
        {
            // An aggregate: always one row.
            const auto rows = db->select(columns(count(), sum(length(&MapTerrainRow::vertices))));
            const auto& [chunks, vertexBytes] = rows.front();
            printRow(chunks, vertexBytes ? std::to_string(std::int64_t(*vertexBytes) / 56) : std::string());
        }
        print(select(columns(&MapTextureRow::name, &MapTextureRow::width, &MapTextureRow::height)));
        {
            const auto rows =
                db->select(columns(count(), sum(c(&MapModelTextureRow::width) * &MapModelTextureRow::height * 4)));
            const auto& [textures, bytes] = rows.front();
            printRow(textures, bytes ? std::to_string(std::int64_t(*bytes)) : std::string());
        }
        std::printf("-- script players: label | faction | role | groups | scripts | problems\n");
        print(select(columns(&MapScriptPlayerRow::label,
                             &MapScriptPlayerRow::faction,
                             &MapScriptPlayerRow::role,
                             &MapScriptPlayerRow::groupCount,
                             &MapScriptPlayerRow::scriptCount,
                             &MapScriptPlayerRow::problemCount),
                     order_by(&MapScriptPlayerRow::id)));
        std::printf("-- script lines by section and status\n");
        print(select(columns(&MapScriptLineRow::section, &MapScriptLineRow::status, count()),
                     group_by(&MapScriptLineRow::section, &MapScriptLineRow::status)));
        std::printf("-- the first scripts\n");
        for (const auto& [id, label]: db->iterate(select(columns(&MapScriptRow::id, &MapScriptRow::label),
                                                         where(c(&MapScriptRow::kind) == "script"),
                                                         order_by(&MapScriptRow::id),
                                                         limit(3)))) {
            std::printf("%s\n", label.c_str());
            for (const auto& [section, clause, text]: db->iterate(
                     select(columns(&MapScriptLineRow::section, &MapScriptLineRow::clause, &MapScriptLineRow::text),
                            where(c(&MapScriptLineRow::scriptId) == id),
                            order_by(&MapScriptLineRow::id)))) {
                std::printf("   %s %d: %s\n", section.c_str(), clause, text.c_str());
            }
        }
        std::printf("-- water\n");
        for (const auto& [name, river, height, indexBytes]:
             db->iterate(select(columns(&MapWaterRow::name,
                                        &MapWaterRow::river,
                                        &MapWaterRow::height,
                                        length(&MapWaterRow::indices))))) {
            printRow(name, river, height, indexBytes / 12);
        }
    }

    if (allMaps) {
        const auto paths = mapPaths(onlyMaps);
        int ready = 0, clean = 0;
        std::map<std::string, int> warningKinds;
        std::map<std::string, long> kinds;
        long unknownTemplates = 0;
        // Scripts: maps with any, players with any, groups, scripts, lines by section and status.
        long mapsWithScripts = 0, scriptPlayers = 0, scriptGroups = 0, scripts = 0, scriptProblems = 0, repaired = 0;
        std::vector<std::tuple<double, std::string, long>> openTimes;  // seconds until ready, map, scripts
        std::map<std::pair<std::string, std::string>, long> scriptLines;
        std::vector<std::string> failed;
        for (const auto& path: paths) {
            const auto openStart = std::chrono::steady_clock::now();
            send("map.open\t" + arg(path));
            // A map is written a slice per update: until it is ready (its models are not waited for).
            while (end_editor_pending_work() > 0 &&
                   front(db->select(&MapRow::state, where(c(&MapRow::id) == 1), limit(1))).value_or("") == "loading") {
                end_editor_update();
            }
            const double openSeconds =
                std::chrono::duration<double>(std::chrono::steady_clock::now() - openStart).count();
            const auto [state, message] =
                front(db->select(columns(&MapRow::state, &MapRow::message), where(c(&MapRow::id) == 1), limit(1)))
                    .value_or(std::tuple<std::string, std::string>());
            if (state.rfind("ready", 0) == 0) {
                ++ready;
                for (const auto& [kind, objects]:
                     db->iterate(select(columns(&MapObjectRow::kind, count()), group_by(&MapObjectRow::kind)))) {
                    kinds[kind] += objects;
                }
                // from<>(): without it the FROM lists every table the query names, the subquery's too.
                unknownTemplates += db->select(count(),
                                               from<MapObjectRow>(),
                                               where(c(&MapObjectRow::kind) == "marker" and
                                                     not_in(&MapObjectRow::templateName, select(&ObjectRow::name))))
                                        .front();
                const auto mapScripts = db->count<MapScriptRow>(where(c(&MapScriptRow::kind) == "script"));
                mapsWithScripts += mapScripts > 0;
                scripts += mapScripts;
                openTimes.emplace_back(openSeconds, path, long(mapScripts));
                repaired += db->count<MapScriptLineRow>(
                    where(c(&MapScriptLineRow::status) == "known" && c(&MapScriptLineRow::note) != ""));
                scriptGroups += db->count<MapScriptRow>(where(c(&MapScriptRow::kind) == "group"));
                scriptPlayers += db->count<MapScriptPlayerRow>(where(c(&MapScriptPlayerRow::scriptCount) > 0));
                for (const auto& [section, status, lines]:
                     db->iterate(select(columns(&MapScriptLineRow::section, &MapScriptLineRow::status, count()),
                                        group_by(&MapScriptLineRow::section, &MapScriptLineRow::status)))) {
                    scriptLines[{section, status}] += lines;
                }
                for (const auto& [section, status, internalName, text, note]:
                     db->iterate(select(columns(&MapScriptLineRow::section,
                                                &MapScriptLineRow::status,
                                                &MapScriptLineRow::internalName,
                                                &MapScriptLineRow::text,
                                                &MapScriptLineRow::note),
                                        where(c(&MapScriptLineRow::status) != "known")))) {
                    std::printf("   %s: script line %s %s %s: %s (%s)\n",
                                path.c_str(),
                                section.c_str(),
                                status.c_str(),
                                internalName.c_str(),
                                text.c_str(),
                                note.c_str());
                }
                for (const auto& [label, problem]:
                     db->iterate(select(columns(&MapScriptRow::label, &MapScriptRow::problem),
                                        where(c(&MapScriptRow::problem) != "")))) {
                    ++scriptProblems;
                    std::printf("   %s: script %s: %s\n", path.c_str(), label.c_str(), problem.c_str());
                }
                bool warned = false;
                for (const auto& warning: db->iterate(select(&MapWarningRow::text))) {
                    warned = true;
                    ++warningKinds[warning.substr(0, warning.find(':'))];
                    std::printf("   %s: %s\n", path.c_str(), warning.c_str());
                }
                clean += !warned;
            } else {
                failed.push_back(path + ": " + state + "|" + message);
            }
        }
        std::printf("-- all maps: %zu, ready %d, without warnings %d\n", paths.size(), ready, clean);
        for (const auto& [kind, count]: warningKinds) {
            std::printf("   %d x %s\n", count, kind.c_str());
        }
        std::printf("-- scripts of all maps: %ld maps with scripts, %ld players with scripts, %ld groups, %ld "
                    "scripts, %ld scripts or groups not read to their end\n",
                    mapsWithScripts,
                    scriptPlayers,
                    scriptGroups,
                    scripts,
                    scriptProblems);
        for (const auto& [key, lines]: scriptLines) {
            std::printf("   %s %s: %ld\n", key.first.c_str(), key.second.c_str(), lines);
        }
        std::printf("   of the known ones, in an older form the game repairs when it reads them: %ld\n", repaired);
        std::sort(openTimes.begin(), openTimes.end(), std::greater<>());
        std::printf("-- the slowest maps to open (until ready, without models): seconds | map | scripts\n");
        for (std::size_t i = 0; i < openTimes.size() && i < 5; ++i) {
            const auto& [seconds, path, count] = openTimes[i];
            std::printf("   %.2f | %s | %ld\n", seconds, path.c_str(), count);
        }
        std::sort(openTimes.begin(), openTimes.end(), [](const auto& a, const auto& b) {
            return std::get<2>(a) > std::get<2>(b);
        });
        std::printf("-- the maps with the most scripts: seconds to open | map | scripts\n");
        for (std::size_t i = 0; i < openTimes.size() && i < 5; ++i) {
            const auto& [seconds, path, count] = openTimes[i];
            std::printf("   %.2f | %s | %ld\n", seconds, path.c_str(), count);
        }
        std::printf("-- objects of all maps by kind (%ld of the markers have no known template)\n", unknownTemplates);
        for (const auto& [kind, count]: kinds) {
            std::printf("   %s: %ld\n", kind.c_str(), count);
        }
        for (const auto& item: failed) {
            std::printf("   failed: %s\n", item.c_str());
        }
    }
    if (!roundTripDir.empty()) {
        // The original bytes, read like the core reads them.
        end_editor::GameFiles files;
        std::vector<std::string> warnings;
        std::string error;
        std::vector<std::filesystem::path> folders{gameDir};
        if (!baseDir.empty()) {
            folders.emplace_back(baseDir);
        }
        files.mount(folders, warnings, error);
        std::filesystem::create_directories(roundTripDir);
        const auto paths = mapPaths("");
        // Saved as the END map Save writes; its map_chunks are the EA .map bytes, compared.
        const auto out = (std::filesystem::path(roundTripDir) / "roundtrip.endmap").string();
        int identical = 0;
        std::string packed, original, saved;
        for (const auto& path: paths) {
            if (!files.read(path, packed) || !end_editor::decompressGameData(packed, original, error)) {
                std::printf("   %s: cannot read the original\n", path.c_str());
                continue;
            }
            send("map.open\t" + arg(path));
            send("map.save\t" + arg(out));
            while (savedPath() != out && end_editor_pending_work() > 0 && editMessage().rfind("error", 0) != 0) {
                end_editor_update();
            }
            saved = endMapChunks(out);
            if (saved == original) {
                ++identical;
                continue;
            }
            std::size_t at = 0;
            while (at < saved.size() && at < original.size() && saved[at] == original[at]) {
                ++at;
            }
            std::printf("   %s: differs at byte %zu (saved %zu bytes, original %zu): %s\n",
                        path.c_str(),
                        at,
                        saved.size(),
                        original.size(),
                        editMessage().c_str());
        }
        std::printf("-- round trip: %d of %zu maps saved byte for byte as they were\n", identical, paths.size());
    }

    if (!newMapSizesDir.empty()) {
        // New maps of growing sizes (map.new, 8 start positions): the .endmap's size against the terrain
        // chunks' (NewMapSize) and the 16 MB transfer limit, up to the largest new map (1024 x 1024 with its
        // border, END-TERRAIN-EDITOR-DESIGN.md, decision 7).
        std::filesystem::create_directories(newMapSizesDir);
        if (!send("maps.user\t" + arg(newMapSizesDir))) {
            return 1;
        }
        const end_editor::NewMapSize newMapSize;
        std::int64_t mostOther = 0;
        std::printf("-- new map sizes (8 start positions): side | border | samples | terrain bytes | .endmap bytes | "
                    "other bytes | under the transfer limit\n");
        const std::array<std::array<std::int32_t, 2>, 7> sizes{{{100, 30},
                                                                {200, 30},
                                                                {400, 30},
                                                                {640, 30},
                                                                {newMapSize.largestPlayableSide(30), 30},
                                                                {624, 200},
                                                                {1024, 0}}};
        for (const auto& size: sizes) {
            const auto side = size.at(0);
            const auto border = size.at(1);
            const auto name = "NewMapSize" + std::to_string(side) + "Border" + std::to_string(border);
            if (!send("map.new\t" + name + "\t" + std::to_string(side) + "\t" + std::to_string(side) + "\t" +
                      std::to_string(border) + "\t10\t" + db->get<end_editor::NewMapRow>(1).texture + "\t8\treplace")) {
                return 1;
            }
            while (end_editor_pending_work() > 0) {
                end_editor_update();
            }
            const auto file = std::filesystem::path(newMapSizesDir) / name / (name + ".endmap");
            std::error_code errorCode;
            const auto fileBytes = std::int64_t(std::filesystem::file_size(file, errorCode));
            const auto terrainBytes = newMapSize.terrainBytes(side, side, border);
            mostOther = std::max(mostOther, fileBytes - terrainBytes);
            const auto samples = std::int64_t(side + 2 * border) * (side + 2 * border);
            std::printf("%5d | %4d | %8lld | %9lld | %9lld | %lld | %s\n",
                        side,
                        border,
                        (long long)samples,
                        (long long)terrainBytes,
                        (long long)fileBytes,
                        (long long)(fileBytes - terrainBytes),
                        fileBytes <= end_editor::NewMapSize::transferLimit ? "yes" : "no");
        }
        std::printf("-- other bytes at most %lld (allowed %lld); transfer limit %lld\n",
                    (long long)mostOther,
                    (long long)end_editor::NewMapSize::otherBytes,
                    (long long)end_editor::NewMapSize::transferLimit);
    }

    if (reencodeTerrain) {
        // The original bytes, read like the core reads them. The terrain chunks of a map in the
        // versions the encoder writes (HeightMapData 4, BlendTileData 8) must be encoded to their
        // bytes; older ones are written in those versions, and the file made of the encoded chunks
        // must read back to the same terrain.
        end_editor::GameFiles files;
        std::vector<std::string> warnings;
        std::string error;
        std::vector<std::filesystem::path> folders{gameDir};
        if (!baseDir.empty()) {
            folders.emplace_back(baseDir);
        }
        files.mount(folders, warnings, error);
        const auto paths = mapPaths(onlyMaps);
        const end_editor::TerrainEncoder terrainEncoder;
        const auto chunkHeader = [](std::string& out, std::uint32_t nameId, std::uint16_t version, std::size_t size) {
            const auto bytes = std::uint32_t(size);
            out.append(reinterpret_cast<const char*>(&nameId), 4);
            out.append(reinterpret_cast<const char*>(&version), 2);
            out.append(reinterpret_cast<const char*>(&bytes), 4);
        };
        std::map<std::string, int> versions;  // "BlendTileData 8" -> maps
        int current = 0;
        int currentIdentical = 0;
        int older = 0;
        int olderSame = 0;
        int repaired = 0;
        std::string packed;
        for (const auto& path: paths) {
            end_editor::MapFile map;
            if (!files.read(path, packed) || !end_editor::parseMap(packed, map, error)) {
                std::printf("   %s: cannot read: %s\n", path.c_str(), error.c_str());
                continue;
            }
            repaired += !map.terrain.repairedIndexes.empty();
            const auto heightMapData = terrainEncoder.encodeHeightMapData(map.terrain);
            const auto blendTileData = terrainEncoder.encodeBlendTileData(map.terrain);
            bool inCurrentVersions = map.terrain.blendTileVersion == end_editor::TerrainEncoder::blendTileVersion &&
                                     map.terrain.heightMapVersion == end_editor::TerrainEncoder::heightMapVersion;
            ++versions["HeightMapData " + std::to_string(map.terrain.heightMapVersion)];
            ++versions["BlendTileData " + std::to_string(map.terrain.blendTileVersion)];
            if (inCurrentVersions) {
                ++current;
                bool same = true;
                for (const auto& chunk: map.chunks) {
                    if (chunk.name != "HeightMapData" && chunk.name != "BlendTileData") {
                        continue;
                    }
                    const auto& encoded = chunk.name == "HeightMapData" ? heightMapData : blendTileData;
                    const auto original = std::string_view(map.data).substr(
                        chunk.header + end_editor::DataChunkReader::headerBytes,
                        chunk.end - chunk.header - end_editor::DataChunkReader::headerBytes);
                    if (encoded != original) {
                        std::size_t at = 0;
                        while (at < encoded.size() && at < original.size() && encoded[at] == original[at]) {
                            ++at;
                        }
                        std::printf("   %s: %s differs at byte %zu (encoded %zu bytes, original %zu)\n",
                                    path.c_str(),
                                    chunk.name.c_str(),
                                    at,
                                    encoded.size(),
                                    original.size());
                        same = false;
                    }
                }
                currentIdentical += same;
                continue;
            }
            // An older version: a file of the two encoded chunks, read back.
            ++older;
            std::string file = "CkMp";
            const std::uint32_t nameCount = 2;
            file.append(reinterpret_cast<const char*>(&nameCount), 4);
            for (const auto& [name, id]: {std::pair<std::string, std::uint32_t>{"HeightMapData", 1},
                                          std::pair<std::string, std::uint32_t>{"BlendTileData", 2}}) {
                file.push_back(char(name.size()));
                file += name;
                file.append(reinterpret_cast<const char*>(&id), 4);
            }
            chunkHeader(file, 1, end_editor::TerrainEncoder::heightMapVersion, heightMapData.size());
            file += heightMapData;
            chunkHeader(file, 2, end_editor::TerrainEncoder::blendTileVersion, blendTileData.size());
            file += blendTileData;
            end_editor::MapFile rewritten;
            if (!end_editor::parseMap(file, rewritten, error)) {
                std::printf("   %s: written as the current versions, cannot be read: %s\n",
                            path.c_str(),
                            error.c_str());
                continue;
            }
            rewritten.terrain.heightMapVersion = map.terrain.heightMapVersion;
            rewritten.terrain.blendTileVersion = map.terrain.blendTileVersion;
            if (rewritten.terrain == map.terrain) {
                ++olderSame;
            } else {
                std::printf("   %s: written as the current versions, reads back as another terrain\n", path.c_str());
            }
        }
        std::printf("-- terrain chunk versions:");
        for (const auto& [version, count]: versions) {
            std::printf(" %s: %d,", version.c_str(), count);
        }
        std::printf("\n-- terrain re-encoded: %d of %d maps of HeightMapData %d and BlendTileData %d byte for byte; "
                    "%d of %d older maps written in these versions read back the same; %zu maps, %d with "
                    "out-of-range indices kept\n",
                    currentIdentical,
                    current,
                    int(end_editor::TerrainEncoder::heightMapVersion),
                    int(end_editor::TerrainEncoder::blendTileVersion),
                    olderSame,
                    older,
                    paths.size(),
                    repaired);
    }

    if (!editDir.empty()) {
        std::filesystem::create_directories(editDir);
        const auto out = (std::filesystem::path(editDir) / "edited.endmap").string();
        const auto placed =
            front(db->select(&ObjectRow::name,
                             where(c(&ObjectRow::model) != "" and like(&ObjectRow::kindOf, "%VEHICLE%")),
                             order_by(&ObjectRow::name),
                             limit(1)));
        const auto paths = mapPaths(onlyMaps);
        int good = 0;
        int slotMaps = 0;  // maps with start positions as owners
        const auto wait = [&]() {
            while (end_editor_pending_work() > 0 && savedPath() != out && editMessage().rfind("error", 0) != 0) {
                end_editor_update();
            }
        };
        const auto at = [](double v) {
            return std::to_string(v);
        };
        const auto waypointLinks = [] {
            return db->count<MapLinkRow>(where(c(&MapLinkRow::kind) == "waypoint"));
        };
        const auto roadLinks = [] {
            return db->count<MapLinkRow>(where(c(&MapLinkRow::kind) == "road"));
        };
        const auto health = [] {
            return db->count<MapPropertyRow>(
                where(c(&MapPropertyRow::key) == "objectInitialHealth" and c(&MapPropertyRow::value) == "50"));
        };
        // Objects at (x, y): of the placed template, or any.
        const auto near = [&](double x, double y) {
            return db->count<MapObjectRow>(where(c(&MapObjectRow::templateName) == *placed and
                                                 abs(c(&MapObjectRow::x) - x) < 0.01 and
                                                 abs(c(&MapObjectRow::y) - y) < 0.01));
        };
        int terrainGood = 0;
        int paintGood = 0;
        int paintRefused = 0;
        int passabilityGood = 0;
        const auto saveTo = [&](const std::string& file) {
            end_editor_send(("map.save\t" + arg(file)).c_str());
            while (end_editor_pending_work() > 0 && savedPath() != file && editMessage().rfind("error", 0) != 0) {
                end_editor_update();
            }
            while (end_editor_pending_work() > 0) {
                end_editor_update();
            }
            return endMapChunks(file);
        };
        const auto heightsNow = [] {
            return front(db->select(&MapRow::heights, where(c(&MapRow::id) == 1), limit(1)))
                .value_or(std::vector<char>());
        };
        const auto undoCount = [] {
            return front(db->select(&MapRow::undoCount, where(c(&MapRow::id) == 1), limit(1))).value_or(-1);
        };
        for (const auto& path: paths) {
            send("map.open\t" + arg(path));
            {
                // The terrain stroke and its undo (step 17, terrain phase T2).
                const auto untouched = saveTo((std::filesystem::path(editDir) / "terrain-untouched.endmap").string());
                const auto heightsBefore = heightsNow();
                const auto stepsBefore = undoCount();
                const auto [cx, cy] = playableMiddle();
                // Raise, or lower where the ground is in the upper half (some maps are at the top, 255, there).
                const auto size = front(db->select(columns(&MapRow::width, &MapRow::border), limit(1)));
                bool high = false;
                if (size) {
                    const auto [width, border] = *size;
                    const auto index =
                        std::size_t(int(cy / 10) + border) * std::size_t(width) + std::size_t(int(cx / 10) + border);
                    high = index < heightsBefore.size() && std::uint8_t(heightsBefore.at(index)) >= 128;
                }
                for (const auto& command: {std::string(high ? "terrain.tool\tlower" : "terrain.tool\traise"),
                                           std::string("terrain.brush\tround\t50\t30"),
                                           std::string("terrain.strength\t5"),
                                           "map.press\t" + at(cx) + "\t" + at(cy) + "\t\t",
                                           "map.drag\t" + at(cx + 30) + "\t" + at(cy + 10),
                                           "map.drag\t" + at(cx + 60) + "\t" + at(cy + 20),
                                           std::string("map.release\t")}) {
                    end_editor_send(command.c_str());
                }
                while (end_editor_pending_work() > 0) {
                    end_editor_update();
                }
                const bool raised = heightsNow() != heightsBefore && undoCount() == stepsBefore + 1;
                send("map.undo");
                const bool restored = heightsNow() == heightsBefore && undoCount() == stepsBefore;
                const auto undone = saveTo((std::filesystem::path(editDir) / "terrain-undone.endmap").string());
                send("placement.object");
                const bool terrainOk = raised && restored && !untouched.empty() && undone == untouched;
                terrainGood += terrainOk;
                if (!terrainOk) {
                    std::printf("   %s: terrain stroke: %s, undo: %s, bytes after the undo %s\n",
                                path.c_str(),
                                raised ? "changed in one step" : "NOT changed in one step",
                                restored ? "heights back" : "heights NOT back",
                                undone == untouched ? "the same" : "DIFFER");
                }

                // The paint stroke and its undo (terrain phase T3).
                const auto cellsNow = [] {
                    return front(db->select(columns(&MapTerrainDataRow::tileIndexes,
                                                    &MapTerrainDataRow::blendTileIndexes,
                                                    &MapTerrainDataRow::extraBlendTileIndexes),
                                            where(c(&MapTerrainDataRow::id) == 1),
                                            limit(1)));
                };
                const auto cellsBefore = cellsNow();
                const auto paintStepsBefore = undoCount();
                std::string middleTexture;
                if (size && cellsBefore) {
                    const auto [width, border] = *size;
                    const auto cell =
                        std::size_t(int(cy / 10) + border) * std::size_t(width) + std::size_t(int(cx / 10) + border);
                    const auto& tiles = std::get<0>(*cellsBefore);
                    if ((cell + 1) * 2 <= tiles.size()) {
                        std::int16_t tileIndex = 0;
                        std::memcpy(&tileIndex, tiles.data() + cell * 2, 2);
                        middleTexture = front(db->select(&MapTerrainClassRow::name,
                                                         where(c(&MapTerrainClassRow::edge) == false and
                                                               c(&MapTerrainClassRow::firstTile) <= (tileIndex >> 2) and
                                                               c(&MapTerrainClassRow::firstTile) +
                                                                       c(&MapTerrainClassRow::numTiles) >
                                                                   (tileIndex >> 2)),
                                                         order_by(&MapTerrainClassRow::position),
                                                         limit(1)))
                                            .value_or("");
                    }
                }
                const std::string texture = middleTexture == "GrassType1" ? "SandType2" : "GrassType1";
                for (const auto& command: {std::string("terrain.tool\tpaint"),
                                           "terrain.texture\t" + texture,
                                           std::string("terrain.brush\tsquare\t50\t0"),
                                           "map.press\t" + at(cx) + "\t" + at(cy) + "\t\t",
                                           "map.drag\t" + at(cx + 30) + "\t" + at(cy + 10),
                                           "map.drag\t" + at(cx + 60) + "\t" + at(cy + 20),
                                           std::string("map.release\t")}) {
                    end_editor_send(command.c_str());
                }
                while (end_editor_pending_work() > 0) {
                    end_editor_update();
                }
                const auto note = front(db->select(&MapEditorRow::note, limit(1))).value_or("");
                if (note.rfind("Refused", 0) == 0) {
                    ++paintRefused;
                    std::printf("   %s: paint stroke refused: %s\n", path.c_str(), note.c_str());
                } else {
                    const bool painted = cellsNow() != cellsBefore && undoCount() == paintStepsBefore + 1;
                    send("map.undo");
                    const bool paintRestored = cellsNow() == cellsBefore && undoCount() == paintStepsBefore;
                    const auto paintUndone = saveTo((std::filesystem::path(editDir) / "paint-undone.endmap").string());
                    const bool paintOk = painted && paintRestored && paintUndone == untouched;
                    paintGood += paintOk;
                    if (!paintOk) {
                        std::printf("   %s: paint stroke: %s, undo: %s, bytes after the undo %s (%s)\n",
                                    path.c_str(),
                                    painted ? "changed in one step" : "NOT changed in one step",
                                    paintRestored ? "cells back" : "cells NOT back",
                                    paintUndone == untouched ? "the same" : "DIFFER",
                                    note.c_str());
                    }
                }
                send("placement.object");

                // The Passability brush's stroke and its undo (terrain phase T5).
                const auto bitsNow = [] {
                    return front(db->select(&MapTerrainDataRow::cellCliffState,
                                            where(c(&MapTerrainDataRow::id) == 1),
                                            limit(1)))
                        .value_or(std::vector<char>());
                };
                const auto bitsBefore = bitsNow();
                const auto passabilityStepsBefore = undoCount();
                bool passabilityChanged = false;
                std::string passabilityNote;
                for (const auto* mode: {"impassable", "passable"}) {
                    for (const auto& command: {std::string("terrain.tool\tpassability"),
                                               std::string("terrain.passability_mode\t") + mode,
                                               std::string("terrain.brush\tsquare\t50\t0"),
                                               "map.press\t" + at(cx) + "\t" + at(cy) + "\t\t",
                                               "map.drag\t" + at(cx + 30) + "\t" + at(cy + 10),
                                               "map.drag\t" + at(cx + 60) + "\t" + at(cy + 20),
                                               std::string("map.release\t")}) {
                        end_editor_send(command.c_str());
                    }
                    while (end_editor_pending_work() > 0) {
                        end_editor_update();
                    }
                    passabilityNote = front(db->select(&MapEditorRow::note, limit(1))).value_or("");
                    if (undoCount() != passabilityStepsBefore) {
                        passabilityChanged = bitsNow() != bitsBefore && undoCount() == passabilityStepsBefore + 1;
                        break;
                    }
                }
                send("map.undo");
                const bool passabilityRestored = bitsNow() == bitsBefore && undoCount() == passabilityStepsBefore;
                const auto passabilityUndone =
                    saveTo((std::filesystem::path(editDir) / "passability-undone.endmap").string());
                const bool passabilityOk = passabilityChanged && passabilityRestored && passabilityUndone == untouched;
                passabilityGood += passabilityOk;
                if (!passabilityOk) {
                    std::printf("   %s: passability stroke: %s, undo: %s, bytes after the undo %s (%s)\n",
                                path.c_str(),
                                passabilityChanged ? "changed in one step" : "NOT changed in one step",
                                passabilityRestored ? "bits back" : "bits NOT back",
                                passabilityUndone == untouched ? "the same" : "DIFFER",
                                passabilityNote.c_str());
                }
                send("placement.object");
            }
            const int before = db->count<MapObjectRow>();
            if (before < 3 || !placed) {
                ++good;  // nothing to edit
                continue;
            }
            const auto team = firstTeam();
            const auto road = firstRoad();
            const auto& template_ = *placed;
            const int polygonsBefore = db->count<MapPolygonRow>();
            // A multiplayer map: one more object, owned by whoever starts at start position 1.
            const auto slotTeam = front(db->select(&MapPlayerRow::team, where(c(&MapPlayerRow::start) == 1), limit(1)));
            slotMaps += slotTeam.has_value();

            // Object 1 moves by (10, 20), object 2 turns to 1 radian, the next object that is no
            // road point goes; one object is placed in the middle of the map, a second one is
            // placed, undone and redone, a third is placed and undone.
            const auto position =
                front(
                    db->select(columns(&MapObjectRow::x, &MapObjectRow::y), where(c(&MapObjectRow::id) == 1), limit(1)))
                    .value_or(std::tuple<double, double>());
            const double x1 = std::get<0>(position) + 10;
            const double y1 = std::get<1>(position) + 20;
            const auto [cx, cy] = playableMiddle();
            // Not a road point: one of those takes the other end of its segment along.
            const auto removedId =
                db->min(&MapObjectRow::id,
                        where(c(&MapObjectRow::id) >= 3 and not_in(&MapObjectRow::kind, {"road", "bridge"})));
            const auto removed = removedId ? std::to_string(*removedId) : std::string();
            const std::string owner = team.value_or("");
            std::vector<std::string> edits{
                "map.move\t1\t" + at(x1) + "\t" + at(y1),
                "map.rotate\t2\t1",
                "map.delete\t" + removed,
                "map.place\t" + arg(template_) + "\t" + at(cx) + "\t" + at(cy) + "\t0.5\t" + arg(owner),
                "map.place\t" + arg(template_) + "\t" + at(cx + 50) + "\t" + at(cy) + "\t0\t" + arg(owner),
                "map.undo",
                "map.redo",
                "map.place\t" + arg(template_) + "\t" + at(cx + 100) + "\t" + at(cy) + "\t0\t" + arg(owner),
                "map.undo"};
            if (slotTeam) {
                edits.push_back("map.place\t" + arg(template_) + "\t" + at(cx + 150) + "\t" + at(cy) + "\t0\t" +
                                arg(*slotTeam));
            }
            for (const auto& command: edits) {
                end_editor_send(command.c_str());
            }
            // Step 5, the way the client sends it: the object in the middle raised and given
            // properties, copied and pasted; two linked waypoints; a road segment.
            end_editor_update();
            // After the edits above: deleting a waypoint or a road point takes its links along.
            const int waypointsBefore = waypointLinks();
            const int roadsBefore = roadLinks();
            const int edited = db->count<MapObjectRow>();
            const int healthBefore = health();  // a removed road point takes its partner along
            const auto middle =
                front(db->select(&MapObjectRow::id,
                                 where(abs(c(&MapObjectRow::x) - cx) < 0.01 and abs(c(&MapObjectRow::y) - cy) < 0.01),
                                 limit(1)));
            std::vector<std::string> commands{"selection.set\t" + (middle ? std::to_string(*middle) : std::string()),
                                              "selection.height\t15",
                                              "selection.property\tobjectInitialHealth\tint\t50",
                                              "selection.property\tobjectName\tstring\tEditCheck",
                                              "edit.copy",
                                              "edit.paste\t" + at(cx) + "\t" + at(cy + 60),
                                              "placement.waypoint",
                                              "selection.set\t",
                                              "map.click_right\t" + at(cx) + "\t" + at(cy - 60) + "\t",
                                              "map.click_right\t" + at(cx + 30) + "\t" + at(cy - 60) + "\t"};
            if (road) {
                commands.insert(commands.end(),
                                {"placement.road\t" + arg(*road),
                                 "map.click_right\t" + at(cx - 60) + "\t" + at(cy) + "\t",
                                 "map.click_right\t" + at(cx - 60) + "\t" + at(cy + 40) + "\t"});
            }
            // A polygon trigger: drawn as a square around the middle, a point moved, renamed.
            commands.insert(commands.end(),
                            {"polygon.create\tEditCheckArea\t" + at(cx - 40) + "," + at(cy - 40) + ";" + at(cx + 40) +
                                 "," + at(cy - 40) + ";" + at(cx + 40) + "," + at(cy + 40) + ";" + at(cx - 40) + "," +
                                 at(cy + 40),
                             "polygon.move_point\t-1\t0\t0\t0"});
            // The map's name: WorldInfo's mapName set to a label of its own and that label's string.
            const auto worldInfoBefore = db->count<MapWorldInfoRow>();
            commands.insert(commands.end(),
                            {"map.world_info.set\tmapName\tstring\tMAP:EditCheckName",
                             "map.str.set\tMAP:EditCheckName\tEdit check"});
            commands.push_back("map.save\t" + arg(out));
            for (const auto& command: commands) {
                if (command.rfind("polygon.move_point", 0) == 0) {
                    // The new one's id, then its first point 5 units east, and a new name.
                    while (end_editor_pending_work() > 0) {
                        end_editor_update();
                    }
                    const auto created = front(db->select(&MapPolygonRow::triggerId,
                                                          where(c(&MapPolygonRow::name) == "EditCheckArea"),
                                                          limit(1)));
                    const auto id = std::to_string(created.value_or(-1));
                    end_editor_send(("polygon.move_point\t" + id + "\t0\t" + at(cx - 35) + "\t" + at(cy - 40)).c_str());
                    end_editor_send(("polygon.rename\t" + id + "\tEditCheckArea2").c_str());
                    continue;
                }
                end_editor_send(command.c_str());
            }
            wait();
            const auto saveMessage = editMessage();
            send("map.open\t" + arg(out));
            while (end_editor_pending_work() > 0) {  // opened over several updates (slices)
                end_editor_update();
            }
            const int after = db->count<MapObjectRow>();
            const int added = 1 + 2 + (road ? 2 : 0);  // paste, waypoints, road
            const auto previewSize = endMapPreviewSize(out);
            const int raised = db->count<MapObjectRow>(
                join<MapPropertyRow>(on(c(&MapPropertyRow::objectId) == &MapObjectRow::id)),
                where(c(&MapObjectRow::height) == 15 and c(&MapPropertyRow::key) == "objectName" and
                      c(&MapPropertyRow::value) == "EditCheck"));
            const int checks[] = {raised,
                                  health() - healthBefore,
                                  near(cx, cy + 60),
                                  waypointLinks() - waypointsBefore,
                                  roadLinks() - roadsBefore};
            // The polygon trigger, read back: one more, with its 4 points and the moved one.
            const int polygonsAfter = db->count<MapPolygonRow>();
            const auto drawn = front(
                db->select(&MapPolygonRow::triggerId, where(c(&MapPolygonRow::name) == "EditCheckArea2"), limit(1)));
            const auto firstX = drawn ? front(db->select(&MapPolygonPointRow::x,
                                                         where(c(&MapPolygonPointRow::triggerId) == *drawn and
                                                               c(&MapPolygonPointRow::position) == 0),
                                                         limit(1)))
                                      : std::nullopt;
            const bool polygonOk =
                polygonsAfter == polygonsBefore + 1 && drawn &&
                db->count<MapPolygonPointRow>(where(c(&MapPolygonPointRow::triggerId) == *drawn)) == 4 &&
                firstX == int(std::floor(cx - 35 + 0.5));
            // The name, read back: the label in WorldInfo (a key added when the map had none), its string.
            const auto listName = front(db->select(&MapPropertiesRow::listName, limit(1))).value_or("");
            const bool nameOk =
                front(db->select(&MapPropertiesRow::mapName, limit(1))).value_or("") == "MAP:EditCheckName" &&
                listName.rfind("Edit check", 0) == 0 && db->count<MapWorldInfoRow>() >= worldInfoBefore &&
                db->count<MapStringEntryRow>(where(c(&MapStringEntryRow::label) == "MAP:EditCheckName")) == 1;
            const bool step5 = nameOk && polygonOk && raised == 2 && checks[1] == 2 && checks[2] == 1 &&
                               checks[3] == 1 && checks[4] == (road ? 1 : 0) && previewSize == 18 + 128 * 128 * 4 + 26;
            // Saved with originalOwner "teamStart1", and read back as that start position's object.
            const bool slotOwned =
                !slotTeam || db->count<MapObjectRow>(where(c(&MapObjectRow::owner) == *slotTeam and
                                                           abs(c(&MapObjectRow::x) - (cx + 150)) < 0.01 and
                                                           abs(c(&MapObjectRow::y) - cy) < 0.01)) == 1;
            const bool ok =
                slotOwned && step5 && after == edited + added && near(cx, cy) == 1 && near(cx + 50, cy) == 1 &&
                near(cx + 100, cy) == 0 &&
                db->count<MapObjectRow>(
                    where(abs(c(&MapObjectRow::x) - x1) < 0.01 and abs(c(&MapObjectRow::y) - y1) < 0.01)) >= 1 &&
                db->count<MapObjectRow>(where(abs(c(&MapObjectRow::angle) - 1) < 0.0001)) >= 1 &&
                db->count<MapPropertyRow>(join<MapObjectRow>(on(c(&MapObjectRow::id) == &MapPropertyRow::objectId)),
                                          where(c(&MapPropertyRow::key) == "originalOwner" and
                                                c(&MapPropertyRow::value) == owner and
                                                c(&MapObjectRow::templateName) == template_)) >= 2;
            good += ok;
            if (!ok) {
                std::printf("   %s: %d objects before, %d after, step 5: %d raised, %d health, %d pasted, %+d links, "
                            "%+d roads; %d after the first edits, expected %d; middle %d, cx+50 %d, cx+100 %d; "
                            "polygon triggers %d -> %d, name \"%s\" (%s)\n",
                            path.c_str(),
                            before,
                            after,
                            checks[0],
                            checks[1],
                            checks[2],
                            checks[3],
                            checks[4],
                            edited,
                            edited + added,
                            near(cx, cy),
                            near(cx + 50, cy),
                            near(cx + 100, cy),
                            polygonsBefore,
                            polygonsAfter,
                            listName.c_str(),
                            saveMessage.c_str());
            }
        }
        std::printf("-- edits: %d of %zu maps saved and read back as expected (placed %s; %d multiplayer maps "
                    "with one owned by teamStart1)\n",
                    good,
                    paths.size(),
                    placed ? placed->c_str() : "nothing",
                    slotMaps);
        std::printf(
            "-- terrain: %d of %zu maps: a raise (lower) stroke changed the ground in one undo step, its undo gave "
            "the map's bytes back\n",
            terrainGood,
            paths.size());
        std::printf("-- paint: %d of %zu maps: a paint stroke changed the cells in one undo step, its undo gave the "
                    "map's bytes back; %d refused it for a limit of the engine\n",
                    paintGood,
                    paths.size(),
                    paintRefused);
        std::printf("-- passability: %d of %zu maps: a Passability brush stroke changed the bits in one undo step, "
                    "its undo gave the map's bytes back\n",
                    passabilityGood,
                    paths.size());
    }
    if (!playDir.empty()) {
        const auto at = [](double v) {
            return std::to_string(v);
        };
        // A ground vehicle both games have, else the first one there is.
        const auto vehicle = front(db->select(
            &ObjectRow::name,
            where(c(&ObjectRow::model) != "" and like(&ObjectRow::kindOf, "%VEHICLE%") and
                  not like(&ObjectRow::kindOf, "%AIRCRAFT%")),
            multi_order_by(order_by(c(&ObjectRow::name) != "AmericaTankCrusader"), order_by(&ObjectRow::name)),
            limit(1)));
        const auto paths = mapPaths(onlyMaps, c(&MapListRow::source) != "User maps");
        int index = 0;
        for (const auto& path: paths) {
            ++index;
            const auto saveAs = [&](const std::string& name) {
                const auto file = (std::filesystem::path(playDir) / name / (name + ".endmap")).string();
                end_editor_send(("map.save\t" + arg(file)).c_str());
                while (end_editor_pending_work() > 0) {
                    end_editor_update();
                }
                return savedPath() == file ? file : std::string("-");
            };
            send("map.open\t" + arg(path));
            while (end_editor_pending_work() > 0) {
                end_editor_update();
            }
            if (front(db->select(&MapRow::state, where(c(&MapRow::id) == 1), limit(1))).value_or("") != "ready") {
                std::printf("PLAYMAP\t%d\t%s\t-\t-\t0\n", index, path.c_str());
                continue;
            }
            const auto untouched = saveAs("EdU" + std::to_string(index));
            const auto [cx, cy] = playableMiddle();
            const auto team = firstTeam();
            const auto road = firstRoad();
            std::vector<std::string> commands;
            const auto objectOne = front(db->select(columns(&MapObjectRow::x, &MapObjectRow::y, &MapObjectRow::kind),
                                                    where(c(&MapObjectRow::id) == 1),
                                                    limit(1)));
            if (objectOne && std::get<2>(*objectOne) == "model") {
                commands.push_back("map.move\t1\t" + at(std::get<0>(*objectOne) + 10) + "\t" +
                                   at(std::get<1>(*objectOne) + 10));
            }
            if (db->count<MapObjectRow>(where(c(&MapObjectRow::id) == 2)) == 1) {
                commands.push_back("map.rotate\t2\t1");
            }
            int placed = 0;
            if (vehicle) {
                commands.push_back("placement.template\t" + arg(*vehicle));
                if (team) {
                    commands.push_back("placement.owner\t" + arg(*team));
                }
                for (int i = 0; i < 3; ++i) {
                    commands.push_back("map.click_right\t" + at(cx + 40 * i) + "\t" + at(cy) + "\t");
                    ++placed;
                }
            }
            commands.insert(commands.end(), {"placement.waypoint", "selection.set\t"});
            for (int i = 0; i < 3; ++i) {
                commands.push_back("map.click_right\t" + at(cx + 40 * i) + "\t" + at(cy - 80) + "\t");
            }
            if (road) {
                commands.insert(commands.end(),
                                {"placement.road\t" + arg(*road),
                                 "map.click_right\t" + at(cx - 80) + "\t" + at(cy) + "\t",
                                 "map.click_right\t" + at(cx - 80) + "\t" + at(cy + 80) + "\t"});
            }
            commands.push_back("placement.object");
            for (const auto& command: commands) {
                const std::string result = end_editor_send(command.c_str());
                if (!result.empty()) {
                    std::fprintf(stderr, "%s: %s: %s\n", path.c_str(), command.c_str(), result.c_str());
                }
                while (end_editor_pending_work() > 0) {
                    end_editor_update();
                }
            }
            const auto edited = saveAs("EdE" + std::to_string(index));
            std::printf("PLAYMAP\t%d\t%s\t%s\t%s\t%d\n",
                        index,
                        path.c_str(),
                        untouched.c_str(),
                        edited.c_str(),
                        placed);
            std::fflush(stdout);
        }
    }
    db.reset();
    end_editor_shutdown();
    return 0;
}
