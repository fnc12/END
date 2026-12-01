// The agent server's side of the core: what a request does and what its answer says (README
// "Agent server"). Commands go through send(), like the clients' (commands::parse reads them once);
// answers are read from the core's own store with sqlite_orm and written as JSON as they are read.
#include "editor_core.h"

#include "overloaded.h"

#include <algorithm>
#include <stdexcept>

namespace end_editor {

    namespace {
        void refusal(JsonWriter& json, std::string_view error, std::string_view message) {
            json.beginObject().field("ok", false).field("error", error).field("message", message).endObject();
        }

        // GET /: what the server takes.
        constexpr std::string_view help =
            R"j({"ok":true,"server":"END Editor agent server","endpoints":[)j"
            R"j({"method":"POST","path":"/command","query":"wait=none|work|models (work), timeout=<ms> (30000)",)j"
            R"j("body":"one command line, tab separated, as editor_core_c.h lists them"},)j"
            R"j({"method":"GET","path":"/wait","query":"until=work|models (work), timeout=<ms> (30000)"},)j"
            R"j({"method":"GET","path":"/state"},)j"
            R"j({"method":"GET","path":"/map/objects","query":"template=<name> (all)"},)j"
            R"j({"method":"GET","path":"/map/objects/<id>"},)j"
            R"j({"method":"GET","path":"/map/selection"},)j"
            R"j({"method":"GET","path":"/map/players"},)j"
            R"j({"method":"GET","path":"/map/layer"},)j"
            R"j({"method":"GET","path":"/map/scripts","query":"search=<text> (all)"},)j"
            R"j({"method":"GET","path":"/map/scripts/<id>"},)j"
            R"j({"method":"GET","path":"/map/triggers"},)j"
            R"j({"method":"GET","path":"/map/triggers/<name>"},)j"
            R"j({"method":"GET","path":"/map/triggers.etg"},)j"
            R"j({"method":"GET","path":"/triggers/functions","query":"search=<text> (all)"},)j"
            R"j({"method":"GET","path":"/maps","query":"search=<text>"},)j"
            R"j({"method":"GET","path":"/templates","query":"search=<text>"}]})j";
    }

    std::string EditorCore::accept(commands::AgentControl&& command) {
        if (this->servingAgent) {
            return "error:agent_command";  // the agent does not turn its own server off or move it
        }
        // Waiting requests get no answer: their connections close with the server.
        this->agentWaits.clear();
        this->agentServer.reset();
        return std::visit(Overloaded{[this](const commands::StartAgent& start) {
                                         try {
                                             this->agentServer = std::make_unique<AgentServer>(start.port);
                                         } catch (const std::exception&) {
                                             return std::string("error:agent_listen");
                                         }
                                         return std::string();
                                     },
                                     [](const commands::StopAgent&) {
                                         return std::string();
                                     }},
                          command);
    }

    void EditorCore::serveAgent() {
        if (!this->agentServer) {
            return;
        }
        this->agentServer->poll();
        // An answer can let the next pipelined request of its connection in: read until none is left.
        while (auto request = this->agentServer->next()) {
            this->handleAgent(*request);
        }
    }

    bool EditorCore::settled(agent::Until until) const {
        switch (until) {
            case agent::Until::none:
                return true;
            case agent::Until::work:
                // The open map's models load in the background; everything else is foreground.
                return std::all_of(this->jobs.begin(), this->jobs.end(), [](const Job& job) {
                    return std::holds_alternative<LoadMapModels>(job);
                });
            case agent::Until::models:
                return this->jobs.empty();
        }
        return true;
    }

    std::pair<std::int64_t, std::int64_t> EditorCore::agentMarks() {
        using namespace sqlite_orm;
        std::pair<std::int64_t, std::int64_t> marks{0, 0};
        for (const auto serial:
             this->storage->select(&MapEditorRow::noteSerial, where(c(&MapEditorRow::id) == 1), limit(1))) {
            marks.first = serial;
        }
        for (const auto revision:
             this->storage->select(&MapRow::objectRevision, where(c(&MapRow::id) == 1), limit(1))) {
            marks.second = revision;
        }
        return marks;
    }

    void EditorCore::handleAgent(const AgentServer::Request& request) {
        auto parsed = agent::parseRequest(request.method, request.target, request.body);
        std::string body;
        JsonWriter json(body);
        if (const auto* refused = std::get_if<agent::Refusal>(&parsed)) {
            refusal(json, refused->error, refused->message);
            this->agentServer->reply(request.connection, refused->status, body);
            return;
        }
        const auto connection = request.connection;
        const auto wait = [&](agent::Until until,
                              std::chrono::milliseconds timeout,
                              bool command,
                              std::pair<std::int64_t, std::int64_t> marks) {
            this->agentWaits.push_back(AgentWait{connection,
                                                 until,
                                                 std::chrono::steady_clock::now() + timeout,
                                                 command,
                                                 marks.first,
                                                 marks.second});
        };
        const auto ok = [&](auto&& write) {
            json.beginObject().field("ok", true);
            write();
            json.endObject();
            this->agentServer->reply(connection, 200, body);
        };
        std::visit(Overloaded{[&](const agent::RunCommand& run) {
                                  const auto marks = this->agentMarks();
                                  this->servingAgent = true;
                                  std::string result;
                                  try {
                                      result = this->send(run.text);
                                  } catch (const std::exception&) {
                                      result = "error:exception";
                                  }
                                  this->servingAgent = false;
                                  if (!result.empty()) {
                                      json.beginObject().field("ok", false).field("error", result);
                                      // A refused editor command says why in the note too.
                                      const auto editor = this->storage->get_pointer<MapEditorRow>(1);
                                      if (editor && editor->noteSerial != marks.first) {
                                          json.field("note", editor->note);
                                      }
                                      json.endObject();
                                      this->agentServer->reply(connection, 400, body);
                                      return;
                                  }
                                  // Answered after the update's work (answerAgent): 202 at once when it
                                  // should not wait.
                                  const auto until = run.timeout.count() == 0 ? agent::Until::none : run.until;
                                  wait(until, run.timeout, true, marks);
                              },
                              [&](const agent::Wait& request) {
                                  wait(request.until, request.timeout, false, {});
                              },
                              [&](const agent::GetHelp&) {
                                  this->agentServer->reply(connection, 200, help);
                              },
                              [&](const agent::GetState&) {
                                  ok([&] {
                                      json.key("state");
                                      this->writeAgentState(json);
                                  });
                              },
                              [&](const agent::GetMapObjects& get) {
                                  ok([&] {
                                      json.key("objects");
                                      this->writeMapObjects(json, get.templateName);
                                  });
                              },
                              [&](const agent::GetMapObject& get) {
                                  json.beginObject().field("ok", true).key("object");
                                  if (!this->writeMapObject(json, get.id)) {
                                      body.clear();
                                      JsonWriter(body)
                                          .beginObject()
                                          .field("ok", false)
                                          .field("error", "no_object")
                                          .field("message", "no map object with that id")
                                          .endObject();
                                      this->agentServer->reply(connection, 404, body);
                                      return;
                                  }
                                  json.endObject();
                                  this->agentServer->reply(connection, 200, body);
                              },
                              [&](const agent::GetSelection&) {
                                  ok([&] {
                                      json.key("ids");
                                      this->writeSelection(json);
                                  });
                              },
                              [&](const agent::GetPlayers&) {
                                  ok([&] {
                                      json.key("players");
                                      this->writePlayers(json);
                                  });
                              },
                              [&](const agent::GetLayer&) {
                                  ok([&] {
                                      json.key("layer");
                                      this->writeLayer(json);
                                  });
                              },
                              [&](const agent::GetScripts& get) {
                                  ok([&] {
                                      json.key("scripts");
                                      this->writeScripts(json, get.search);
                                  });
                              },
                              [&](const agent::GetScript& get) {
                                  json.beginObject().field("ok", true).key("script");
                                  if (!this->writeScriptDetail(json, get.id)) {
                                      body.clear();
                                      JsonWriter(body)
                                          .beginObject()
                                          .field("ok", false)
                                          .field("error", "no_script")
                                          .field("message", "no script or group with that id")
                                          .endObject();
                                      this->agentServer->reply(connection, 404, body);
                                      return;
                                  }
                                  json.endObject();
                                  this->agentServer->reply(connection, 200, body);
                              },
                              [&](const agent::GetTriggers&) {
                                  ok([&] {
                                      this->writeTriggers(json);
                                  });
                              },
                              [&](const agent::GetTriggerSet&) {
                                  ok([&] {
                                      json.field("text", this->triggers.text());
                                  });
                              },
                              [&](const agent::GetTriggerFunctions& get) {
                                  ok([&] {
                                      this->writeTriggerFunctions(json, get.search);
                                  });
                              },
                              [&](const agent::GetTrigger& get) {
                                  json.beginObject().field("ok", true).key("trigger").beginObject();
                                  if (!this->writeTrigger(json, get.name)) {
                                      body.clear();
                                      JsonWriter(body)
                                          .beginObject()
                                          .field("ok", false)
                                          .field("error", "no_trigger")
                                          .field("message", "no trigger with that name")
                                          .endObject();
                                      this->agentServer->reply(connection, 404, body);
                                      return;
                                  }
                                  json.endObject().endObject();
                                  this->agentServer->reply(connection, 200, body);
                              },
                              [&](const agent::GetMaps& get) {
                                  ok([&] {
                                      json.key("maps");
                                      this->writeMaps(json, get.search);
                                  });
                              },
                              [&](const agent::GetTemplates& get) {
                                  ok([&] {
                                      json.key("templates");
                                      this->writeTemplates(json, get.search);
                                  });
                              }},
                   std::get<agent::Request>(parsed));
    }

    void EditorCore::answerAgent() {
        if (!this->agentServer || this->agentWaits.empty()) {
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        std::string body;
        auto waiting = this->agentWaits.begin();
        while (waiting != this->agentWaits.end()) {
            if (!this->agentServer->connected(waiting->connection)) {
                waiting = this->agentWaits.erase(waiting);  // the client gave up
                continue;
            }
            const bool done = this->settled(waiting->until);
            if (!done && now < waiting->deadline) {
                ++waiting;
                continue;
            }
            const bool finished = done && waiting->until != agent::Until::none;
            body.clear();
            JsonWriter json(body);
            int status = finished ? 200 : 202;
            json.beginObject();
            if (waiting->command && finished) {
                // A command the editor refused when it ran (a team or an id the map does not have)
                // leaves an error note; one that changed objects names the last one it changed.
                const auto [noteSerial, objectRevision] = this->agentMarks();
                const auto editor = this->storage->get_pointer<MapEditorRow>(1);
                const bool refused = editor && noteSerial != waiting->noteSerial && editor->noteKind == "error";
                json.field("ok", !refused).field("done", true);
                if (refused) {
                    status = 409;
                    json.field("error", "error:refused");
                }
                if (editor && noteSerial != waiting->noteSerial) {
                    json.field("note", editor->note);
                }
                if (objectRevision != waiting->objectRevision) {
                    using namespace sqlite_orm;
                    for (const auto last:
                         this->storage->select(&MapRow::lastObject, where(c(&MapRow::id) == 1), limit(1))) {
                        if (last > 0) {
                            json.field("object", last);
                        }
                    }
                }
            } else {
                json.field("ok", true).field("done", finished);
            }
            json.key("state");
            this->writeAgentState(json);
            json.endObject();
            const auto connection = waiting->connection;
            waiting = this->agentWaits.erase(waiting);
            this->agentServer->reply(connection, status, body);
        }
    }

    void EditorCore::writeAgentState(JsonWriter& json) {
        using namespace sqlite_orm;
        json.beginObject();
        if (const auto status = this->storage->get_pointer<StatusRow>(1)) {
            json.key("status")
                .beginObject()
                .field("state", status->state)
                .field("message", status->message)
                .field("game_dir", status->gameDir)
                .field("object_count", status->objectCount)
                .field("revision", status->revision)
                .endObject();
        }
        // The map row without its blobs (heights, lighting).
        for (const auto& [path,
                          name,
                          state,
                          message,
                          progress,
                          width,
                          height,
                          objectCount,
                          modelCount,
                          modelsLoaded,
                          objectRevision,
                          undoCount,
                          redoCount,
                          edited,
                          lastObject,
                          editMessage,
                          savedPath,
                          saveConflict]: this->storage->select(columns(&MapRow::path,
                                                                       &MapRow::name,
                                                                       &MapRow::state,
                                                                       &MapRow::message,
                                                                       &MapRow::progress,
                                                                       &MapRow::width,
                                                                       &MapRow::height,
                                                                       &MapRow::objectCount,
                                                                       &MapRow::modelCount,
                                                                       &MapRow::modelsLoaded,
                                                                       &MapRow::objectRevision,
                                                                       &MapRow::undoCount,
                                                                       &MapRow::redoCount,
                                                                       &MapRow::edited,
                                                                       &MapRow::lastObject,
                                                                       &MapRow::editMessage,
                                                                       &MapRow::savedPath,
                                                                       &MapRow::saveConflict),
                                                               where(c(&MapRow::id) == 1),
                                                               limit(1))) {
            json.key("map")
                .beginObject()
                .field("path", path)
                .field("name", name)
                .field("state", state)
                .field("message", message)
                .field("progress", progress)
                .field("width", width)
                .field("height", height)
                .field("object_count", objectCount)
                .field("model_count", modelCount)
                .field("models_loaded", modelsLoaded)
                .field("object_revision", objectRevision)
                .field("undo_count", undoCount)
                .field("redo_count", redoCount)
                .field("edited", edited)
                .field("last_object", lastObject)
                .field("edit_message", editMessage)
                .field("saved_path", savedPath)
                .field("save_conflict", saveConflict)
                .endObject();
        }
        if (const auto editor = this->storage->get_pointer<MapEditorRow>(1)) {
            json.key("editor")
                .beginObject()
                .field("tool", editor->tool)
                .field("template", editor->templateName)
                .field("road_type", editor->roadType)
                .field("team", editor->team)
                .field("angle", editor->angle)
                .field("picker", editor->picker)
                .field("pending", editor->pending)
                .field("note", editor->note)
                .field("note_kind", editor->noteKind)
                .field("note_serial", editor->noteSerial)
                .field("selection_count", editor->selectionCount)
                .field("clipboard_count", editor->clipboardCount)
                .endObject();
        }
        // The preview's model row without its pose.
        for (const auto& [name, state, message, animation]:
             this->storage->select(columns(&ModelRow::name, &ModelRow::state, &ModelRow::message, &ModelRow::animation),
                                   where(c(&ModelRow::id) == 1),
                                   limit(1))) {
            json.key("model")
                .beginObject()
                .field("name", name)
                .field("state", state)
                .field("message", message)
                .field("animation", animation)
                .endObject();
        }
        if (const auto play = this->storage->get_pointer<PlayRow>(1)) {
            json.key("play")
                .beginObject()
                .field("state", play->state)
                .field("message", play->message)
                .field("map_path", play->mapPath)
                .field("exit_code", play->exitCode)
                .field("runs", play->runs)
                .endObject();
        }
        json.field("pending_jobs", std::int64_t(this->jobs.size()));
        json.endObject();
    }

    namespace {
        void writeObjectRow(JsonWriter& json, const MapObjectRow& row) {
            json.field("id", row.id)
                .field("template", row.templateName)
                .field("kind", row.kind)
                .field("x", row.x)
                .field("y", row.y)
                .field("z", row.z)
                .field("height", row.height)
                .field("angle", row.angle)
                .field("owner", row.owner)
                .field("flags", row.flags)
                .field("start", row.start);
        }
    }

    void EditorCore::writeMapObjects(JsonWriter& json, const std::string& templateName) {
        using namespace sqlite_orm;
        json.beginArray();
        const auto write = [&](const MapObjectRow& row) {
            json.beginObject();
            writeObjectRow(json, row);
            json.endObject();
        };
        if (templateName.empty()) {
            for (const auto& row: this->storage->iterate<MapObjectRow>(order_by(&MapObjectRow::id))) {
                write(row);
            }
        } else {
            for (const auto& row:
                 this->storage->iterate<MapObjectRow>(where(c(&MapObjectRow::templateName) == templateName),
                                                      order_by(&MapObjectRow::id))) {
                write(row);
            }
        }
        json.endArray();
    }

    bool EditorCore::writeMapObject(JsonWriter& json, std::int64_t id) {
        using namespace sqlite_orm;
        const auto row = this->storage->get_pointer<MapObjectRow>(id);
        if (!row) {
            return false;
        }
        json.beginObject();
        writeObjectRow(json, *row);
        json.key("properties").beginArray();
        for (const auto& property: this->storage->iterate<MapPropertyRow>(where(c(&MapPropertyRow::objectId) == id),
                                                                          order_by(&MapPropertyRow::id))) {
            json.beginObject()
                .field("key", property.key)
                .field("type", property.type)
                .field("value", property.value)
                .endObject();
        }
        json.endArray().endObject();
        return true;
    }

    void EditorCore::writeSelection(JsonWriter& json) {
        using namespace sqlite_orm;
        json.beginArray();
        for (const auto& row: this->storage->iterate<MapSelectionRow>(order_by(&MapSelectionRow::id))) {
            json.value(row.objectId);
        }
        json.endArray();
    }

    void EditorCore::writeLayer(JsonWriter& json) {
        using namespace sqlite_orm;
        json.beginObject();
        for (const auto& row: this->storage->iterate<LayerRow>(where(c(&LayerRow::id) == 1))) {
            json.field("object_count", row.objectCount)
                .field("errors", row.errorCount)
                .field("warnings", row.warningCount)
                .field("edited", row.edited)
                .field("message", row.message)
                .field("map_ini", row.iniText)
                .field("map_str", row.stringsText);
        }
        json.key("objects").beginArray();
        for (const auto& row:
             this->storage->iterate<ObjectRow>(where(c(&ObjectRow::layer) != ""), order_by(&ObjectRow::name))) {
            json.beginObject()
                .field("name", row.name)
                .field("layer", row.layer)
                .field("parent", row.parent)
                .field("display_text", row.displayText)
                .field("model", row.model)
                .field("command_set", row.commandSet)
                .field("build_cost", row.buildCost)
                .field("build_time", row.buildTime)
                .field("scale", row.scale)
                .key("tint")
                .beginArray()
                .value(row.tintR)
                .value(row.tintG)
                .value(row.tintB)
                .endArray()
                .field("max_health", row.maxHealth)
                .field("armor", row.armor)
                .field("map_changed", row.mapChanged)
                .field("changed_slots", row.changedSlots);
            json.key("weapons").beginArray();
            for (const auto& weapon:
                 this->storage->iterate<LayerWeaponRow>(where(c(&LayerWeaponRow::object) == row.name),
                                                        order_by(&LayerWeaponRow::id))) {
                json.beginObject()
                    .field("slot", weapon.slot)
                    .field("weapon", weapon.weapon)
                    .field("map_weapon", weapon.mapWeapon);
                if (weapon.hasDamage) {
                    json.field("damage", weapon.damage);
                }
                json.endObject();
            }
            json.endArray();
            json.key("buttons").beginArray();
            for (const auto& [slot, button]:
                 this->storage->iterate(select(columns(&CommandSetSlotRow::slot, &CommandSetSlotRow::button),
                                               where(c(&CommandSetSlotRow::setName) == row.commandSet),
                                               order_by(&CommandSetSlotRow::slot)))) {
                json.beginObject().field("slot", slot).field("button", button).endObject();
            }
            json.endArray().endObject();
        }
        json.endArray();
        json.key("notes").beginArray();
        for (const auto& note: this->storage->iterate<LayerNoteRow>(order_by(&LayerNoteRow::id))) {
            json.beginObject()
                .field("object", note.object)
                .field("level", note.level)
                .field("text", note.text)
                .endObject();
        }
        json.endArray().endObject();
    }

    void EditorCore::writePlayers(JsonWriter& json) {
        using namespace sqlite_orm;
        json.beginArray();
        for (const auto& row: this->storage->iterate<MapPlayerRow>(order_by(&MapPlayerRow::id))) {
            json.beginObject()
                .field("name", row.name)
                .field("display_name", row.displayName)
                .field("team", row.team)
                .field("neutral", row.neutral)
                .field("start", row.start)
                .endObject();
        }
        json.endArray();
    }

    void EditorCore::writeMaps(JsonWriter& json, const std::string& search) {
        using namespace sqlite_orm;
        const auto pattern = "%" + search + "%";  // LIKE: ASCII letters without case
        json.beginArray();
        for (const auto& row: this->storage->iterate<MapListRow>(
                 where(like(&MapListRow::path, pattern) || like(&MapListRow::name, pattern)),
                 order_by(&MapListRow::path))) {
            json.beginObject().field("path", row.path).field("name", row.name).field("source", row.source).endObject();
        }
        json.endArray();
    }

    void EditorCore::writeTemplates(JsonWriter& json, const std::string& search) {
        using namespace sqlite_orm;
        const auto pattern = "%" + search + "%";
        json.beginArray();
        for (const auto& row:
             this->storage->iterate<ObjectRow>(where(like(&ObjectRow::name, pattern)), order_by(&ObjectRow::name))) {
            json.beginObject()
                .field("name", row.name)
                .field("side", row.side)
                .field("kind_of", row.kindOf)
                .field("editor_sorting", row.editorSorting)
                .field("buildable", row.buildable)
                .field("model", row.model)
                .endObject();
        }
        json.endArray();
    }
}
