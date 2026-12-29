#include "editor_core.h"

#include "game_data.h"
#include "game_launch.h"
#include "terrain/terrain_publisher.h"
#include "textures/texture_usage_publisher.h"
#include "triggers/trigger_publisher.h"
#include "map_preview.h"
#include "map_scene.h"
#include "overloaded.h"

#include "end_map/format.h"

#include <algorithm>
#include <map>
#include <cctype>
#include <chrono>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <system_error>
#include <thread>

namespace end_editor {

    namespace {
        bool isInside(const std::filesystem::path& path, const std::filesystem::path& folder) {
            std::error_code error;
            const auto full = std::filesystem::weakly_canonical(path, error);
            const auto base = std::filesystem::weakly_canonical(folder, error);
            const auto relative = full.lexically_relative(base);
            return !base.empty() && !relative.empty() && *relative.begin() != "..";
        }

        template<class T>
        std::vector<char> toBlob(const std::vector<T>& items) {
            std::vector<char> blob(items.size() * sizeof(T));
            if (!blob.empty()) {
                std::memcpy(blob.data(), items.data(), blob.size());
            }
            return blob;
        }
    }

    EditorCore::EditorCore(std::string dbPath) :
        path(std::move(dbPath)),
        editor(MapEditor::Game{[this](const std::string& name) {
                                   return this->roadKind(name);
                               },
                               [this](bool bridge) {
                                   for (const auto& type: this->roadTypes) {
                                       if (type.bridge == bridge) {
                                           return type.name;
                                       }
                                   }
                                   return std::string();
                               },
                               [] {
                                   return std::int64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                                                           std::chrono::steady_clock::now().time_since_epoch())
                                                           .count());
                               }}) {
        this->storage = std::make_unique<Storage>(makeStorage(this->path));
        this->storage->open_forever();
        this->storage->pragma.journal_mode(sqlite_orm::journal_mode::WAL);
        // A view-model store: losing the last commits on a power cut is harmless, and every mouse
        // move of a gesture is a commit.
        this->storage->pragma.synchronous(1);  // NORMAL
        this->storage->sync_schema();
        this->writePolygonTerms();
        this->writeEditorTerms();
        if (auto previous = this->storage->get_pointer<StatusRow>(1)) {
            this->revision = previous->revision;
        }
        // Only the revisions of the last session's model and map rows, not their blobs.
        using namespace sqlite_orm;
        for (const auto modelRevision:
             this->storage->select(&ModelRow::revision, where(c(&ModelRow::id) == 1), limit(1))) {
            this->revision = std::max(this->revision, modelRevision);
        }
        for (const auto& [mapRevision, modelRevision]:
             this->storage->select(columns(&MapRow::revision, &MapRow::modelRevision),
                                   where(c(&MapRow::id) == 1),
                                   limit(1))) {
            this->revision = std::max({this->revision, mapRevision, modelRevision});
        }
        this->setStatus("idle", "", "", 0);
        this->setModelState("", "idle", "");
        this->storage->transaction([&] {
            const TriggerPublisher triggerPublisher(*this->storage, etg::builtInFunctionTable());
            triggerPublisher.publishFunctions();
            triggerPublisher.clear();
            this->storage->remove_all<MapTriggerApplyRow>();
            return true;
        });
        this->storage->transaction([&] {
            this->storage->remove_all<MapListRow>();
            this->storage->remove_all<RoadTypeRow>();
            this->clearMap();
            this->setMapState("", "idle", "");
            if (auto previous = this->storage->get_pointer<MapEditorRow>(1)) {
                this->revision = std::max(this->revision, previous->revision);
            }
            this->publishEditor();
            this->storage->remove_all<FactionRow>();
            this->storage->remove_all<PlayerColorRow>();
            // The Play settings stay from the last session; a game it started then is not ours.
            if (auto previous = this->storage->get_pointer<PlayRow>(1)) {
                this->play = *previous;
            }
            this->play.state = "idle";
            this->play.message.clear();
            this->play.pid = 0;
            this->writePlay();
            return true;
        });
    }

    bool EditorCore::NoCaseLess::operator()(std::string_view a, std::string_view b) const {
        return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) {
            return std::tolower(static_cast<unsigned char>(x)) < std::tolower(static_cast<unsigned char>(y));
        });
    }

    std::string EditorCore::send(std::string_view command) {
        auto parsed = commands::parse(command);
        if (const auto* error = std::get_if<commands::Error>(&parsed)) {
            // A trigger text the text view applied that does not parse: where, for the view.
            if (error->sourceSpan && command.substr(0, 18) == "triggers.set_text\t") {
                const auto rest = command.substr(18);
                this->writeTriggerApply(rest.substr(0, rest.find('\t')),
                                        false,
                                        *error->sourceSpan,
                                        error->sourceMessage);
            }
            // The map editor's commands tell the user why too.
            return error->note.empty() ? error->code : this->refuse(error->code, error->note);
        }
        return std::visit(
            [this](auto&& accepted) {
                return this->accept(std::move(accepted));
            },
            std::get<commands::Command>(std::move(parsed)));
    }

    std::string EditorCore::accept(commands::OpenGame&& command) {
        // Status changes now so the client shows "loading" before the work in update() starts.
        this->setStatus("loading", "Reading game data", command.folder, 0);
        this->jobs.push_back(std::move(command));
        return "";
    }

    std::string EditorCore::accept(commands::OpenModel&& command) {
        if (!this->loader) {
            return "error:no_game";
        }
        this->setModelState(command.name, "loading", "");
        this->jobs.push_back(std::move(command));
        return "";
    }

    std::string EditorCore::accept(commands::PlayAnimation&& command) {
        if (!this->loader) {
            return "error:no_game";
        }
        this->jobs.push_back(std::move(command));
        return "";
    }

    std::string EditorCore::accept(commands::OpenMap&& command) {
        if (!this->loader) {
            return "error:no_game";
        }
        this->setMapState(command.path, "loading", "Reading the map");
        this->jobs.push_back(std::move(command));
        return "";
    }

    std::string EditorCore::accept(commands::SetUserMaps&& command) {
        this->userMapsFolder = std::move(command.folder);
        this->writePlay();  // the default game app follows the game of the Maps folder
        if (this->loader) {
            this->jobs.push_back(ListMaps{});
        }
        return "";
    }

    std::string EditorCore::accept(commands::SetEndGame&& command) {
        this->endGame = std::move(command.app);
        this->writePlay();  // the default game app is that END
        if (this->loader) {
            this->jobs.push_back(ListMaps{});
        }
        return "";
    }

    bool EditorCore::hasMap() const {
        return this->document || this->queued<commands::OpenMap, NewMap>();
    }

    std::string EditorCore::accept(commands::SaveMap&& command) {
        if (!this->hasMap()) {
            return "error:no_map";
        }
        this->queueBeforeModelLoading(SaveMapTo{std::move(command.file)});
        return "";
    }

    std::string EditorCore::accept(commands::SaveMapAs&& command) {
        if (!this->hasMap()) {
            return this->refuse("error:no_map", "No map is open");
        }
        if (this->userMapsFolder.empty()) {
            return this->refuse("error:no_user_maps", "No user Maps folder to save into (maps.user)");
        }
        // Always an END map (Save writes .endmap, like .doc becomes .docx).
        const auto target = std::filesystem::path(this->userMapsFolder) / command.name /
                            (command.name + std::string(end_map::Format::extension));
        this->queueBeforeModelLoading(SaveMapTo{target.string(), true, command.replace});
        return "";
    }

    std::string EditorCore::accept(commands::PlayMap&& command) {
        if (!this->hasMap()) {
            return this->refuse("error:no_map", "No map is open");
        }
        if (this->userMapsFolder.empty()) {
            return this->refuse("error:no_user_maps", "Play needs the game's user Maps folder (maps.user)");
        }
        this->queueBeforeModelLoading(command);
        return "";
    }

    std::string EditorCore::accept(commands::PlaySetting&& command) {
        return this->setPlaySetting(command);
    }

    std::string EditorCore::accept(commands::ReadPlayLog&& command) {
        if (!this->hasMap()) {
            return this->refuse("error:no_map", "Open a map first: the errors are of its triggers");
        }
        std::error_code errorCode;
        if (!std::filesystem::is_regular_file(std::filesystem::path(command.path), errorCode)) {
            return this->refuse("error:no_such_file", "No such file: " + command.path);
        }
        this->queueBeforeModelLoading(std::move(command));
        return "";
    }

    std::string EditorCore::accept(commands::Edit&& command) {
        if (commands::needsMap(command) && !this->hasMap()) {
            return this->refuse("error:no_map", "No map is open");
        }
        if (auto error = this->checkNames(command); !error.empty()) {
            return error;
        }
        if (auto error = this->checkTextures(command); !error.empty()) {
            return error;
        }
        this->queueBeforeModelLoading(EditMap{std::move(command)});
        return "";
    }

    std::string EditorCore::refuse(const std::string& error, const std::string& note) {
        this->editor.setNote(note, "error");
        this->storage->transaction([&] {
            this->publishEditor();
            return true;
        });
        return error;
    }

    MapEditor::RoadKind EditorCore::roadKind(const std::string& name) const {
        for (const auto& type: this->roadTypes) {
            if (type.name == name) {
                return type.bridge ? MapEditor::RoadKind::bridge : MapEditor::RoadKind::road;
            }
        }
        return MapEditor::RoadKind::unknown;
    }

    std::string EditorCore::checkNames(const commands::Edit& edit) {
        const auto checkTemplate = [this](const std::string& name) {
            return this->findObject(name)
                       ? std::string()
                       : this->refuse("error:unknown_template", "No object " + name + " in this game");
        };
        return std::visit(Overloaded{[&](const commands::PlaceObject& place) {
                                         return checkTemplate(place.templateName);
                                     },
                                     [&](const commands::ChooseTemplate& choose) {
                                         return checkTemplate(choose.templateName);
                                     },
                                     [this](const commands::UseRoadTool& tool) {
                                         const auto kind =
                                             tool.bridge ? MapEditor::RoadKind::bridge : MapEditor::RoadKind::road;
                                         if (tool.type.empty() || this->roadKind(tool.type) == kind) {
                                             return std::string();
                                         }
                                         return this->refuse("error:unknown_road",
                                                             std::string("No ") + (tool.bridge ? "bridge " : "road ") +
                                                                 tool.type + " in Roads.ini");
                                     },
                                     [](const auto&) {
                                         return std::string();
                                     }},
                          edit);
    }

    void EditorCore::queueBeforeModelLoading(Job job) {
        // Model loading re-queues itself at the back; an edit or a save goes before it so it runs
        // in the next update and the client sees it at once.
        auto at = this->jobs.end();
        while (at != this->jobs.begin() && std::holds_alternative<LoadMapModels>(*std::prev(at))) {
            --at;
        }
        this->jobs.insert(at, std::move(job));
    }

    void EditorCore::update() {
        // The agent server first (new requests), then the work, then the answers that waited for it.
        if (this->agentService) {
            this->agentService->serve();
        }
        this->runJobs();
        if (this->agentService) {
            this->agentService->answer();
        }
    }

    void EditorCore::runJobs() {
        // A later request can make a queued one pointless (the user clicked on); those are
        // dropped without using up the update.
        using commands::OpenGame, commands::OpenModel, commands::PlayAnimation, commands::OpenMap;
        this->pollPlay();
        this->readPlayLog(false);
        while (!this->jobs.empty()) {
            auto job = std::move(this->jobs.front());
            this->jobs.pop_front();
            const bool ran = std::visit(Overloaded{[this](const OpenGame& open) {
                                                       this->runOpenGame(open);
                                                       return true;
                                                   },
                                                   [this](const OpenModel& open) {
                                                       if (this->queued<OpenModel, OpenGame>()) {
                                                           return false;
                                                       }
                                                       this->runOpenModel(open);
                                                       return true;
                                                   },
                                                   [this](const PlayAnimation& play) {
                                                       if (this->queued<PlayAnimation, OpenModel, OpenGame>()) {
                                                           return false;
                                                       }
                                                       this->runPlayAnimation(play.name);
                                                       return true;
                                                   },
                                                   [this](const OpenMap& open) {
                                                       if (this->queued<OpenMap, NewMap, OpenGame>()) {
                                                           return false;
                                                       }
                                                       this->runOpenMap(open.path);
                                                       return true;
                                                   },
                                                   [this](const NewMap& newMap) {
                                                       if (this->queued<OpenMap, NewMap, OpenGame>()) {
                                                           return false;
                                                       }
                                                       this->runNewMap(newMap);
                                                       return true;
                                                   },
                                                   [this](const ContinueOpenMap&) {
                                                       if (this->queued<OpenMap, NewMap, OpenGame>()) {
                                                           this->opening.reset();  // the newer one clears the store
                                                           return false;
                                                       }
                                                       // The preview does not wait for the map.
                                                       if (this->previewFirst()) {
                                                           return false;
                                                       }
                                                       this->continueOpenMap();
                                                       return true;
                                                   },
                                                   [this](const LoadMapModels&) {
                                                       if (this->queued<OpenMap, NewMap, OpenGame>()) {
                                                           return false;
                                                       }
                                                       this->runLoadMapModels();
                                                       return true;
                                                   },
                                                   [this](const EditMap& edit) {
                                                       // Edits are quick: every one queued runs now, in order, in one transaction.
                                                       this->storage->transaction([&] {
                                                           this->runEditMap(edit.edit);
                                                           while (!this->jobs.empty() &&
                                                                  std::holds_alternative<EditMap>(this->jobs.front())) {
                                                               const auto next = std::move(this->jobs.front());
                                                               this->jobs.pop_front();
                                                               this->runEditMap(std::get<EditMap>(next).edit);
                                                           }
                                                           return true;
                                                       });
                                                       return true;
                                                   },
                                                   [this](const ReadTextureSwatches&) {
                                                       // Any other work goes first: the swatches wait.
                                                       if (!this->jobs.empty()) {
                                                           this->jobs.push_back(ReadTextureSwatches{});
                                                           return false;
                                                       }
                                                       this->runReadTextureSwatches();
                                                       return true;
                                                   },
                                                   [this](const SaveMapTo& save) {
                                                       this->runSaveMap(save);
                                                       return true;
                                                   },
                                                   [this](const commands::PlayMap&) {
                                                       this->runPlayMap();
                                                       return true;
                                                   },
                                                   [this](const commands::ReadPlayLog& readPlayLog) {
                                                       this->runReadPlayLog(readPlayLog);
                                                       return true;
                                                   },
                                                   [this](const ListMaps&) {
                                                       std::vector<std::string> warnings;  // listed on game.open
                                                       this->mountEndMaps(warnings);
                                                       this->relistMaps();
                                                       return true;
                                                   },
                                                   [this](const EditLayer& edit) {
                                                       this->storage->transaction([&] {
                                                           this->runEditLayer(edit.edit);
                                                           return true;
                                                       });
                                                       return true;
                                                   },
                                                   [this](EditTriggers& edit) {
                                                       this->storage->transaction([&] {
                                                           this->runEditTriggers(std::move(edit.edit));
                                                           return true;
                                                       });
                                                       return true;
                                                   },
                                                   [this](const EditSlotRules& edit) {
                                                       this->storage->transaction([&] {
                                                           this->runEditSlotRules(edit.edit);
                                                           return true;
                                                       });
                                                       return true;
                                                   },
                                                   [this](const EditMapAudio& edit) {
                                                       this->storage->transaction([&] {
                                                           this->runEditMapAudio(edit.edit);
                                                           return true;
                                                       });
                                                       return true;
                                                   }},
                                        job);
            if (ran) {
                return;
            }
        }
    }

    void EditorCore::setStatus(const std::string& state,
                               const std::string& message,
                               const std::string& gameDir,
                               std::int64_t objectCount) {
        StatusRow row;
        row.state = state;
        row.message = message;
        row.gameDir = gameDir;
        row.objectCount = objectCount;
        row.revision = ++this->revision;
        row.mapListRevision = this->mapListRevision;
        row.textureSwatchRevision = this->textureSwatchRevision;
        row.endMapsNote = this->endMapsNote;
        this->storage->replace(row);
    }

    void EditorCore::setModelState(const std::string& name, const std::string& state, const std::string& message) {
        ModelRow row;
        row.name = name;
        row.state = state;
        row.message = message;
        row.revision = ++this->revision;
        this->storage->replace(row);
    }

    void EditorCore::runOpenGame(const commands::OpenGame& command) {
        std::vector<std::filesystem::path> folders{command.folder};
        if (command.baseFolder) {
            folders.emplace_back(*command.baseFolder);
        }
        this->gameFolders = folders;
        this->loader.reset();
        this->model = end_model::LoadedModel{};
        auto scan = scanGameData(folders, this->files);
        this->mountEndMaps(scan.warnings);
        const auto& gameDir = command.folder;
        this->storage->transaction([&] {
            this->storage->remove_all<ObjectRow>();
            this->storage->remove_all<WarningRow>();
            this->storage->remove_all<ModelPartRow>();
            this->storage->remove_all<ModelBoneRow>();
            this->storage->remove_all<ModelTextureRow>();
            this->storage->remove_all<ModelAnimationRow>();
            this->setModelState("", "idle", "");
            for (const auto& warning: scan.warnings) {
                this->storage->insert(WarningRow{0, warning});
            }
            this->storage->remove_all<MapListRow>();
            this->storage->remove_all<RoadTypeRow>();
            this->roadTypes.clear();
            this->clearMap();
            this->setMapState("", "idle", "");
            if (!scan.error.empty()) {
                this->setStatus("error", scan.error, gameDir, 0);
                return true;
            }
            std::vector<std::string> catalogWarnings;
            this->catalog.read(this->files, catalogWarnings);
            for (const auto& warning: catalogWarnings) {
                this->storage->insert(WarningRow{0, warning});
            }
            for (const auto& object: scan.objects) {
                const auto* text = this->catalog.strings.find(object.displayName);
                this->storage->insert(this->objectRow(object, "", text ? std::string_view(*text) : std::string_view()));
            }
            this->storage->remove_all<CommandSetSlotRow>();
            for (const auto& [name, set]: this->catalog.commandSets) {
                for (std::size_t slot = 0; slot < commandSetSlots; ++slot) {
                    if (!set.slots[slot].empty()) {
                        this->storage->insert(CommandSetSlotRow{0, name, int(slot + 1), set.slots[slot], "game"});
                    }
                }
            }
            this->storage->remove_all<CommandButtonRow>();
            for (const auto& [name, button]: this->catalog.buttons) {
                const auto* text = this->catalog.strings.find(button.textLabel);
                this->storage->insert(CommandButtonRow{0,
                                                       name,
                                                       button.command,
                                                       button.object,
                                                       button.weaponSlot,
                                                       button.specialPower,
                                                       button.textLabel,
                                                       text ? *text : std::string(),
                                                       button.buttonImage,
                                                       "game"});
            }
            this->storage->remove_all<ArmorRow>();
            for (const auto& armor: this->catalog.armors) {
                this->storage->insert(ArmorRow{0, armor});
            }
            this->listMaps();
            this->roadTypes.clear();
            this->files.readEach("data/ini/roads.ini", [&](const std::string& text) {
                for (auto& type: parseRoadTypes(text)) {  // the first copy wins
                    if (this->roadKind(type.name) == MapEditor::RoadKind::unknown) {
                        this->roadTypes.push_back(std::move(type));
                    }
                }
            });
            for (const auto& type: this->roadTypes) {
                this->storage->insert(RoadTypeRow{0, type.name, type.bridge});
            }
            this->storage->remove_all<FactionRow>();
            this->factionNames.clear();
            std::vector<Faction> factions;
            this->files.readEach("data/ini/playertemplate.ini", [&](const std::string& text) {
                for (auto& faction: parsePlayableFactions(text)) {  // the first copy wins
                    if (std::find(this->factionNames.begin(), this->factionNames.end(), faction.name) ==
                        this->factionNames.end()) {
                        this->factionNames.push_back(faction.name);
                        this->storage->insert(FactionRow{0, faction.name, faction.side});
                        factions.push_back(std::move(faction));
                    }
                }
            });
            this->loadScriptNames(factions);
            this->playableFactions = factions;
            this->writeNewMapDefaults();
            this->storage->remove_all<PlayerColorRow>();
            this->colorNames.clear();
            // The game reads one copy of each, the default first (GameEngine.cpp: TheMultiplayerSettings).
            std::string multiplayer;
            for (const auto* path: {"data/ini/default/multiplayer.ini", "data/ini/multiplayer.ini"}) {
                if (this->files.read(path, multiplayer)) {
                    for (auto& color: parsePlayerColors(multiplayer)) {
                        this->storage->insert(
                            PlayerColorRow{0, int(this->colorNames.size()), color.name, int(color.rgb)});
                        this->colorNames.push_back(std::move(color.name));
                    }
                }
            }
            this->writePlay();  // the default app follows the game
            this->setStatus("ready",
                            std::to_string(scan.objects.size()) + " objects from " + std::to_string(scan.iniFileCount) +
                                " INI files in " + std::to_string(scan.archiveCount) + " archives, " +
                                std::to_string(scan.warnings.size()) + " warnings",
                            gameDir,
                            std::int64_t(scan.objects.size()));
            return true;
        });
        this->objectsByName.clear();  // views of objectInfos' names
        this->objectInfos.clear();
        if (scan.error.empty()) {
            this->loader = std::make_unique<end_model::ModelLoader>(this->files);
            this->objectInfos = std::move(scan.objects);
            for (std::size_t i = 0; i < this->objectInfos.size(); ++i) {
                this->objectsByName.emplace(this->objectInfos[i].name, i);
            }
        }
        this->layer.setGame(MapLayer::Game{&this->files,
                                           &this->catalog,
                                           [this](std::string_view name) {
                                               return this->findGameObject(name);
                                           },
                                           &this->objectInfos});
        this->publishedLayerObjects.clear();
        this->publishedLayerSets.clear();
        this->publishedLayerButtons.clear();
    }

    void EditorCore::runOpenModel(const commands::OpenModel& command) {
        const std::string& name = command.name;
        const end_model::ModelLoader::Hiding hiding{command.muzzleFlashes, command.hiddenSubObjects};
        this->model = this->loader->load(name, hiding);
        std::string poseError;
        const auto pose =
            this->model.error.empty() ? this->loader->pose(this->model, "", poseError) : end_model::ModelPose{};
        this->storage->transaction([&] {
            this->storage->remove_all<ModelPartRow>();
            this->storage->remove_all<ModelBoneRow>();
            this->storage->remove_all<ModelTextureRow>();
            this->storage->remove_all<ModelAnimationRow>();
            if (!this->model.error.empty()) {
                this->setModelState(name, "error", this->model.error);
                return true;
            }
            for (const auto& part: this->model.parts) {
                ModelPartRow row;
                row.mesh = part.mesh;
                row.texture = part.texture;
                row.bone = int(part.bone);
                row.skinned = part.skinned;
                row.twoSided = part.twoSided;
                row.hidden = part.hidden;
                row.blend = int(part.blend);
                row.houseColor = part.houseColor;
                row.vertices = toBlob(part.vertices);
                row.indices = toBlob(part.indices);
                this->storage->insert(row);
            }
            const auto& pivots = this->model.hierarchy.pivots;
            for (std::size_t i = 0; i < pivots.size(); ++i) {
                this->storage->insert(ModelBoneRow{0, int(i), pivots[i].name, pivots[i].parent});
            }
            for (const auto& [textureName, image]: this->model.textures) {
                this->storage->insert(
                    ModelTextureRow{0, textureName, int(image.width), int(image.height), toBlob(image.rgba)});
            }
            for (const auto& animation: this->model.animations) {
                this->storage->insert(
                    ModelAnimationRow{0, animation.name, int(animation.frameCount), int(animation.frameRate)});
            }
            ModelRow row;
            row.name = name;
            row.state = "ready";
            row.message = std::to_string(this->model.parts.size()) + " parts, " + std::to_string(pivots.size()) +
                          " bones, " + std::to_string(this->model.animations.size()) + " animations, " +
                          std::to_string(this->model.warnings.size()) + " warnings";
            row.revision = ++this->revision;
            row.boneCount = int(pivots.size());
            row.frameCount = int(pose.frameCount);
            row.frameRate = int(pose.frameRate);
            row.pose = toBlob(pose.matrices);
            row.visible = toBlob(pose.visible);
            row.minX = this->model.boundsMin[0];
            row.minY = this->model.boundsMin[1];
            row.minZ = this->model.boundsMin[2];
            row.maxX = this->model.boundsMax[0];
            row.maxY = this->model.boundsMax[1];
            row.maxZ = this->model.boundsMax[2];
            this->storage->replace(row);
            return true;
        });
    }

    void EditorCore::runPlayAnimation(const std::string& name) {
        using namespace sqlite_orm;
        // The model row's state and message, not the pose blob that is replaced anyway.
        std::optional<std::string> message;
        for (auto&& [state, text]: this->storage->select(columns(&ModelRow::state, &ModelRow::message),
                                                         where(c(&ModelRow::id) == 1),
                                                         limit(1))) {
            if (state == "ready") {
                message = std::move(text);
            }
        }
        if (!message || !this->model.error.empty() || this->model.parts.empty()) {
            return;
        }
        std::string error;
        const auto pose = this->loader->pose(this->model, name, error);
        this->storage->update_all(set(c(&ModelRow::animation) = error.empty() ? name : std::string(),
                                      c(&ModelRow::message) = error.empty() ? *message : error,
                                      c(&ModelRow::frameCount) = int(pose.frameCount),
                                      c(&ModelRow::frameRate) = int(pose.frameRate),
                                      c(&ModelRow::pose) = toBlob(pose.matrices),
                                      c(&ModelRow::visible) = toBlob(pose.visible),
                                      c(&ModelRow::revision) = ++this->revision),
                                  where(c(&ModelRow::id) == 1));
    }

    void EditorCore::setMapState(const std::string& path, const std::string& state, const std::string& message) {
        MapRow row;
        row.path = path;
        row.state = state;
        row.message = message;
        row.revision = ++this->revision;
        this->storage->replace(row);
    }

    void EditorCore::clearMap() {
        this->sideFiles = MapSideFiles{};
        this->audioFilesEdited = false;
        this->storage->remove_all<MapTextureRow>();
        this->storage->remove_all<MapTerrainRow>();
        this->storage->remove_all<MapWaterRow>();
        this->storage->remove_all<MapObjectRow>();
        this->storage->remove_all<MapPropertyRow>();
        this->storage->remove_all<MapModelRow>();
        this->storage->remove_all<MapModelPartRow>();
        this->storage->remove_all<MapModelTextureRow>();
        this->storage->remove_all<MapWarningRow>();
        this->storage->remove_all<MapPlayerRow>();
        this->storage->remove_all<MapLinkRow>();
        this->storage->remove_all<MapPolygonRow>();
        this->storage->remove_all<MapPolygonPointRow>();
        this->storage->remove_all<MapPropertiesRow>();
        this->storage->remove_all<MapWorldInfoRow>();
        this->storage->remove_all<MapStringEntryRow>();
        this->storage->remove_all<MapScriptPlayerRow>();
        this->storage->remove_all<MapScriptRow>();
        this->storage->remove_all<MapScriptLineRow>();
        this->storage->remove_all<MapScriptPartRow>();
        this->storage->remove_all<MapScriptHintRow>();
        TerrainPublisher().clear(*this->storage);
        TextureUsagePublisher().clear(*this->storage);
        TriggerPublisher(*this->storage, etg::builtInFunctionTable()).clear();
        this->triggers.clear();
        this->triggerErrorCount = 0;
        // The last test play's errors were of the map before.
        this->playLogReader.stop();
        this->playTriggerErrors.clear();
        this->mapModels.clear();
        this->nextMapModel = 0;
        this->mapTextures.clear();
        this->mapModelIds.clear();
        this->mapModelJobQueued = false;
        this->opening.reset();
        this->editor.open(nullptr, {}, "", {});
        this->document.reset();
        this->tileColors.clear();
        this->terrainAtlasLayout = TerrainAtlasLayout{};
        this->atlasTextureClasses.clear();
        this->publishEditor();
        if (!this->layer.objects().empty() || !this->publishedLayerObjects.empty() ||
            !this->publishedLayerSets.empty()) {
            this->layer.clear();
            this->publishLayer("");
        } else {
            this->layer.clear();
        }
    }

    namespace {
        // "Maps/Alpine Assault/Alpine Assault.map" -> "Alpine Assault": the map's folder.
        std::string mapFolderName(const std::string& original) {
            const auto slash = original.rfind('/');
            const auto folderStart = original.rfind('/', slash == std::string::npos || slash == 0 ? 0 : slash - 1);
            if (slash == std::string::npos || folderStart == std::string::npos || folderStart >= slash) {
                return original;
            }
            return original.substr(folderStart + 1, slash - folderStart - 1);
        }

        std::string lowerCase(std::string text) {
            std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
                return char(std::tolower(c));
            });
            return text;
        }
    }

    std::string EditorCore::officialMapName(std::string_view name) const {
        const auto wanted = lowerCase(std::string(name));
        std::string found;
        this->endMapFiles.forEachPath([&](const std::string& path) {
            if (found.empty() && path.starts_with("maps/") && path.ends_with(end_map::Format::extension)) {
                auto official = mapFolderName(this->endMapFiles.originalPath(path));
                if (lowerCase(official) == wanted) {
                    found = std::move(official);
                }
            }
        });
        return found;
    }

    void EditorCore::allowOfficialMapSaves() {
        this->officialMapSavesAllowed = true;
    }

    std::string EditorCore::officialSaveRefusal(const std::filesystem::path& target) const {
        if (this->officialMapSavesAllowed) {
            return "";
        }
        const auto official = this->officialMapName(target.stem().string());
        if (official.empty()) {
            return "";
        }
        return "error: not saved, \"" + official +
               "\" is one of END's official maps (they open read only); save it under another name, for example \"" +
               official + " (my edit)\"";
    }

    void EditorCore::listMaps() {
        MapListRow row;  // one row for every map: its strings keep their buffers
        // END's official maps first: the game mounts END's archives over the game data, so a path in
        // both is END's.
        for (const GameFiles* gameFiles: {&this->endMapFiles, &this->files}) {
            gameFiles->forEachPath([&](const std::string& path) {
                // Paths are in lower case: EA's .map and END's .endmap (the official maps of EndMaps.big).
                const bool mapFile = path.ends_with(".map") || path.ends_with(end_map::Format::extension);
                if (!path.starts_with("maps/") || !mapFile) {
                    return;
                }
                if (gameFiles == &this->files && this->endMapFiles.exists(path)) {
                    return;
                }
                row.path = path;
                row.name = mapFolderName(gameFiles->originalPath(path));
                row.source = gameFiles->sourceOf(path);
                this->storage->insert(row);
            });
        }
        // The game's user maps: Maps/<name>/<name>.map (MapCache::loadMapsFromDisk), opened by
        // their path on disk.
        this->listUserMaps();
        // Two maps of one name are told apart by where they are: "Bay of Pigs (Official)" and
        // "Bay of Pigs (My map)", never two "Bay of Pigs".
        using namespace sqlite_orm;
        std::map<std::string, std::vector<MapListRow>> byName;
        for (auto& listed: this->storage->get_all<MapListRow>()) {
            byName[lowerCase(listed.name)].push_back(std::move(listed));
        }
        for (auto& [name, rows]: byName) {
            if (rows.size() < 2) {
                continue;
            }
            for (auto& listed: rows) {
                const auto label = listed.source == "User maps"                      ? std::string("My map")
                                   : lowerCase(listed.source).starts_with("endmaps") ? std::string("Official")
                                                                                     : listed.source;
                listed.name += " (" + label + ")";
                this->storage->update(listed);
            }
        }
    }

    void EditorCore::listUserMaps() {
        std::error_code error;
        if (this->userMapsFolder.empty() || !std::filesystem::is_directory(this->userMapsFolder, error)) {
            return;
        }
        std::vector<std::filesystem::path> userMaps;
        for (const auto& folder: std::filesystem::directory_iterator(this->userMapsFolder, error)) {
            if (!folder.is_directory(error) || folder.path().filename() == testMapName) {
                continue;  // the Play button's test copy is not one of the user's maps
            }
            for (const auto& file: std::filesystem::directory_iterator(folder.path(), error)) {
                auto extension = file.path().extension().string();
                std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) {
                    return char(std::tolower(c));
                });
                if (file.is_regular_file(error) && (extension == ".map" || extension == end_map::Format::extension)) {
                    userMaps.push_back(file.path());
                }
            }
        }
        std::sort(userMaps.begin(), userMaps.end());
        for (const auto& file: userMaps) {
            MapListRow row;
            row.path = file.string();
            row.name = file.parent_path().filename().string();
            row.source = "User maps";
            row.size = std::int64_t(std::filesystem::file_size(file, error));
            this->storage->insert(row);
        }
    }

    std::vector<std::filesystem::path> EditorCore::endArchiveFolders() const {
        std::vector<std::filesystem::path> folders;
        std::error_code error;
        // The default game app only when neither is known (~/GeneralsX/Apps, /Applications/END.app).
        const auto fallback = this->play.app.empty() && this->endGame.empty() ? this->defaultGameApp() : std::string();
        for (const auto& app: {this->play.app, this->endGame, fallback}) {
            if (app.empty()) {
                continue;
            }
            const std::filesystem::path appPath(app);
            if (std::filesystem::is_directory(appPath, error)) {
                folders.push_back(appPath);  // a folder with END.exe, the Flatpak's bin
                folders.push_back(appPath / "Contents" / "Resources");  // END.app
            } else {
                folders.push_back(appPath.parent_path());  // END.exe, a launcher script
            }
        }
        return folders;
    }

    void EditorCore::mountEndMaps(std::vector<std::string>& warnings) {
        this->endMapFiles.mountArchives(this->endArchiveFolders(), "endmaps", warnings);
        bool found = false;
        this->endMapFiles.forEachPath([&found](const std::string& path) {
            found = found || path.starts_with("maps/");
        });
        const auto app = this->play.app.empty() ? this->defaultGameApp() : this->play.app;
        this->endMapsNote =
            found ? std::string()
                  : "END's official maps are not listed: END was not found next to the editor, and the game Play "
                    "starts (" +
                        app +
                        ") has no EndMaps.big. Keep the editor in END's folder (Editor next to Game) or choose END in "
                        "the Play settings.";
    }

    void EditorCore::relistMaps() {
        this->storage->transaction([&] {
            this->storage->remove_all<MapListRow>();
            this->listMaps();
            // Only the list changed: the status revision stays (a client re-reads everything on it).
            using namespace sqlite_orm;
            this->storage->update_all(set(c(&StatusRow::mapListRevision) = ++this->mapListRevision,
                                          c(&StatusRow::endMapsNote) = this->endMapsNote),
                                      where(c(&StatusRow::id) == 1));
            return true;
        });
    }

    const ObjectInfo* EditorCore::findObject(const std::string& templateName) const {
        if (const auto* info = this->layer.effective(templateName)) {
            return info;
        }
        return this->findGameObject(templateName);
    }

    void EditorCore::runOpenMap(const std::string& path) {
        // A game path ("maps/x/x.map", "maps/x/x.endmap") or a map file anywhere on disk.
        std::string bytes;
        std::string name;
        const auto normalized = normalizeArchivePath(path);
        // END's official maps first, as listed (listMaps).
        const GameFiles* gameFiles = this->endMapFiles.exists(normalized) ? &this->endMapFiles : &this->files;
        if (gameFiles->exists(normalized)) {
            gameFiles->read(normalized, bytes);
            name = std::filesystem::path(gameFiles->originalPath(normalized)).stem().string();
        } else {
            std::ifstream file(std::filesystem::path(path), std::ios::binary);
            if (!file) {
                this->storage->transaction([&] {
                    this->clearMap();
                    this->setMapState(path, "error", "no such map");
                    return true;
                });
                return;
            }
            bytes.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
            name = std::filesystem::path(path).stem().string();
        }

        // An END map: its chunks are the .map, its layer and side files are inside it.
        MapSources mapSources;
        mapSources.path = path;
        mapSources.name = std::move(name);
        mapSources.endMap = mapFileFormatOf(path) == MapFileFormat::end;
        if (mapSources.endMap) {
            const auto error = this->readEndMap(std::move(bytes),
                                                mapSources.mapBytes,
                                                mapSources.iniText,
                                                mapSources.stringsText,
                                                mapSources.mapSideFiles,
                                                mapSources.triggersText,
                                                mapSources.mapSlotRules);
            if (!error.empty()) {
                this->storage->transaction([&] {
                    this->clearMap();
                    this->setMapState(path, "error", error);
                    return true;
                });
                return;
            }
        } else {
            mapSources.mapBytes = std::move(bytes);
        }
        this->openMapSources(std::move(mapSources));
    }

    void EditorCore::openMapSources(MapSources mapSources) {
        const auto& path = mapSources.path;
        MapFile map;
        std::string error;
        if (!parseMap(mapSources.mapBytes, map, error)) {
            this->storage->transaction([&] {
                this->clearMap();
                this->setMapState(path, "error", error);
                return true;
            });
            return;
        }
        mapSources.mapBytes.clear();
        auto scene = buildMapScene(map, this->files);
        this->storage->transaction([&] {
            this->clearMap();
            for (const auto& warning: map.warnings) {
                this->storage->insert(MapWarningRow{0, warning});
            }
            for (const auto& warning: scene.warnings) {
                this->storage->insert(MapWarningRow{0, warning});
            }
            OpeningMap opened;
            opened.path = path;
            opened.name = std::move(mapSources.name);
            opened.players = mapPlayers(map);
            for (const auto& player: opened.players) {
                this->storage->insert(MapPlayerRow{0,
                                                   player.name,
                                                   player.displayName,
                                                   player.team,
                                                   int(player.color),
                                                   player.neutral,
                                                   player.start});
            }
            opened.objectCount = map.objects.size();
            opened.startPositions = mapStartPositions(map);
            opened.warningCount = map.warnings.size() + scene.warnings.size();
            // Before the document takes the objects (the start waypoints give the start positions' teams).
            opened.teams = mapTeams(map);
            opened.scene = std::move(scene);
            this->document = std::make_unique<MapDocument>(std::move(map));
            // Its own objects first: the placed ones may be of them.
            if (mapSources.endMap) {
                this->layer.load(std::move(mapSources.iniText), std::move(mapSources.stringsText));
                this->sideFiles = std::move(mapSources.mapSideFiles);
                this->audioFilesEdited = false;
                this->triggers.load(mapSources.triggersText);
            } else {
                this->loadMapLayer(path);
                this->triggers.clear();
            }
            this->layer.loadTriggers(this->triggers.text());
            this->layer.loadSlotRules(std::move(mapSources.mapSlotRules));
            this->opening = std::move(opened);
            return true;
        });
        // The rest, as long as this update's slice lasts, then in the next updates.
        this->continueOpenMap();
    }

    bool EditorCore::previewFirst() {
        const auto preview = std::find_if(this->jobs.begin(), this->jobs.end(), [](const Job& job) {
            return std::holds_alternative<commands::OpenModel>(job) ||
                   std::holds_alternative<commands::PlayAnimation>(job);
        });
        if (preview == this->jobs.end()) {
            return false;
        }
        auto job = std::move(*preview);
        this->jobs.erase(preview);
        this->jobs.push_front(ContinueOpenMap{});
        this->jobs.push_front(std::move(job));
        return true;
    }

    void EditorCore::continueOpenMap() {
        // The store is written in steps (the textures, a terrain chunk, the water, an object, the
        // rest) for as long as the slice lasts; at least one step per update. The bytes count too:
        // SQLite writes them when the slice commits, after its time was measured.
        const auto start = std::chrono::steady_clock::now();
        std::size_t bytes = 0;
        auto& opened = *this->opening;
        auto& scene = opened.scene;
        const auto& entries = this->document->objects();
        bool done = false;
        this->storage->transaction([&] {
            int steps = 0;
            while (!done && (steps == 0 ||
                             (bytes < sliceBytes && std::chrono::steady_clock::now() - start < this->sliceBudget))) {
                ++steps;
                if (!opened.texturesWritten) {
                    opened.texturesWritten = true;
                    this->storage->insert(MapTextureRow{0,
                                                        "terrain",
                                                        int(scene.atlas.width),
                                                        int(scene.atlas.height),
                                                        toBlob(scene.atlas.rgba)});
                    if (scene.waterTexture.width > 0) {
                        this->storage->insert(MapTextureRow{0,
                                                            "water",
                                                            int(scene.waterTexture.width),
                                                            int(scene.waterTexture.height),
                                                            toBlob(scene.waterTexture.rgba)});
                    }
                    bytes += scene.atlas.rgba.size() + scene.waterTexture.rgba.size();
                    scene.atlas = end_model::Image{};
                    scene.waterTexture = end_model::Image{};
                } else if (opened.nextChunk < scene.chunks.size()) {
                    auto& chunk = scene.chunks[opened.nextChunk++];
                    bytes +=
                        chunk.vertices.size() * sizeof(TerrainVertex) + chunk.indices.size() * sizeof(std::uint32_t);
                    this->storage->insert(MapTerrainRow{0,
                                                        chunk.x,
                                                        chunk.y,
                                                        toBlob(chunk.vertices),
                                                        toBlob(chunk.indices),
                                                        0,
                                                        toBlob(chunk.impassableIndices)});
                    chunk = TerrainChunk{};
                    if (opened.nextChunk == scene.chunks.size()) {
                        for (const auto& water: scene.water) {
                            this->storage->insert(MapWaterRow{0,
                                                              water.name,
                                                              water.river,
                                                              water.height,
                                                              toBlob(water.vertices),
                                                              toBlob(water.indices)});
                        }
                    }
                } else if (opened.nextObject < entries.size()) {
                    // The document numbers the objects the engine keeps 1.. in file order, like the scene.
                    const auto id = entries[opened.nextObject++].id;
                    if (id != 0) {
                        this->writeMapObject(id, true);
                    }
                } else if (!opened.scriptsWritten) {
                    bytes += this->writeMapScriptStep();
                } else {
                    done = true;
                }
            }
            if (!done) {
                const auto chunks = scene.chunks.size();
                const double terrain = chunks == 0 ? 1.0 : double(opened.nextChunk) / double(chunks);
                const double objects = entries.empty() ? 1.0 : double(opened.nextObject) / double(entries.size());
                using namespace sqlite_orm;
                this->storage->update_all(
                    set(c(&MapRow::progress) = 0.05 + 0.45 * terrain + 0.5 * objects,
                        c(&MapRow::message) =
                            opened.nextChunk < chunks
                                ? "Terrain " + std::to_string(opened.nextChunk) + " of " + std::to_string(chunks)
                            : opened.nextObject < entries.size()
                                ? "Objects " + std::to_string(opened.nextObject) + " of " +
                                      std::to_string(entries.size())
                                : "Scripts of player " + std::to_string(opened.nextScriptList + 1)),
                    where(c(&MapRow::id) == 1));
                return true;
            }

            const auto& map = this->document->map();
            this->tileColors = std::move(scene.tileColors);
            this->terrainAtlasLayout = std::move(scene.atlasLayout);
            this->atlasTextureClasses = map.terrain.textureClasses;
            this->document->takeChangedTerrain();
            this->writeMapLinks();
            this->publishLayer("");
            this->editor.open(this->document.get(),
                              std::move(opened.teams),
                              opened.players.empty() ? std::string() : opened.players.front().team,
                              MapEditor::Point{(scene.playable[0] + scene.playable[2]) / 2,
                                               (scene.playable[1] + scene.playable[3]) / 2});
            this->publishEditor();
            TerrainPublisher().publish(*this->storage, map.terrain);
            TextureUsagePublisher().publish(*this->storage,
                                            map.terrain,
                                            this->editor.texturePalette(),
                                            ++this->revision);

            MapRow row;
            row.path = opened.path;
            row.name = opened.name;
            row.state = "ready";
            row.message = std::to_string(map.terrain.width) + "×" + std::to_string(map.terrain.height) + ", " +
                          std::to_string(opened.objectCount) + " objects, " + std::to_string(this->mapModelIds.size()) +
                          " models, " + std::to_string(scene.water.size()) + " water areas, " +
                          std::to_string(opened.warningCount) + " warnings";
            row.revision = ++this->revision;
            row.terrainRevision = row.revision;
            row.progress = 1;
            row.width = map.terrain.width;
            row.height = map.terrain.height;
            row.border = map.terrain.border;
            row.playableX0 = scene.playable[0];
            row.playableY0 = scene.playable[1];
            row.playableX1 = scene.playable[2];
            row.playableY1 = scene.playable[3];
            row.timeOfDay = map.lighting.timeOfDay;
            const auto time = std::size_t(std::clamp(map.lighting.timeOfDay, 1, 4) - 1);
            std::vector<float> lighting;
            lighting.reserve(18);
            for (const auto* light: {&map.lighting.terrain[time], &map.lighting.objects[time]}) {
                lighting.insert(lighting.end(), light->ambient.begin(), light->ambient.end());
                lighting.insert(lighting.end(), light->diffuse.begin(), light->diffuse.end());
                lighting.insert(lighting.end(), light->direction.begin(), light->direction.end());
            }
            if (!map.hasLighting) {  // no GlobalLighting chunk: a plain afternoon sun
                lighting = {0.4f,
                            0.4f,
                            0.4f,
                            0.8f,
                            0.8f,
                            0.8f,
                            -0.8f,
                            0.4f,
                            -0.45f,
                            0.4f,
                            0.4f,
                            0.4f,
                            0.8f,
                            0.8f,
                            0.8f,
                            -0.8f,
                            0.4f,
                            -0.45f};
            }
            row.lighting = toBlob(lighting);
            row.heights = toBlob(map.terrain.heights);
            row.objectCount = int(opened.objectCount);
            row.modelCount = int(this->mapModelIds.size());
            row.modelRevision = row.revision;
            row.objectRevision = row.revision;
            const auto& look = scene.waterLook;
            row.waterR = look.standingColor[0] * look.diffuse[0];
            row.waterG = look.standingColor[1] * look.diffuse[1];
            row.waterB = look.standingColor[2] * look.diffuse[2];
            row.waterA = look.transparentDiffuse[3];
            row.waterRepeat = look.repeatCount;
            // Save writes an END map: an opened .endmap is saved over (like an opened .docx), an EA
            // .map is not (Save asks for an .endmap name, like Save As).
            // One of END's official maps (EndMaps*.big) opens read only: Save asks for a new name.
            const bool official = this->endMapFiles.exists(normalizeArchivePath(opened.path));
            if (mapFileFormatOf(opened.path) == MapFileFormat::end && !official &&
                std::none_of(this->gameFolders.begin(), this->gameFolders.end(), [&](const auto& folder) {
                    return isInside(opened.path, folder);
                })) {
                row.savedPath = opened.path;
            }
            row.saveName = official ? opened.name + " (my edit)" : opened.name;
            this->storage->replace(row);
            this->publishTriggers();
            this->publishPolygons(false);  // the water areas are written already, from the scene
            this->publishProperties();
            return true;
        });
        if (done) {
            this->opening.reset();
        } else {
            this->jobs.push_front(ContinueOpenMap{});  // before the edits and saves queued meanwhile
        }
        // writeMapObject() queued the model loading when the map uses any model.
    }

    void EditorCore::runLoadMapModels() {
        // Loads models for a slice per update so the client stays responsive, then queues itself
        // again.
        const auto start = std::chrono::steady_clock::now();
        int loaded = 0;
        std::size_t bytes = 0;  // written by this slice (see continueOpenMap)
        this->storage->transaction([&] {
            while (
                this->nextMapModel < this->mapModels.size() &&
                (loaded == 0 || (bytes < sliceBytes && std::chrono::steady_clock::now() - start < this->sliceBudget))) {
                const auto& pending = this->mapModels[this->nextMapModel++];
                ++loaded;
                auto model = this->loader->load(pending.model, pending.hiding, false);
                MapModelRow row;
                row.id = pending.id;
                row.name = pending.model;
                if (!model.error.empty()) {
                    row.state = "error";
                    row.message = model.error;
                    this->storage->replace(row);
                    continue;
                }
                std::array<float, 3> low{1e30f, 1e30f, 1e30f}, high{-1e30f, -1e30f, -1e30f};
                int parts = 0;
                // One model's visible parts into the bind pose, moved by its offset, as rows of this map model.
                auto writeParts =
                    [&](end_model::LoadedModel& loadedModel, const std::array<float, 3>& offset, float modelScale) {
                        std::string poseError;
                        const auto pose = this->loader->pose(loadedModel, "", poseError);
                        const auto boneCount = loadedModel.hierarchy.pivots.size();
                        for (auto& part: loadedModel.parts) {
                            const bool boneHidden =
                                !part.skinned && part.bone < pose.visible.size() && pose.visible[part.bone] == 0;
                            if (part.hidden || boneHidden || part.vertices.empty()) {
                                continue;
                            }
                            // Into the bind pose: the map draws every model standing still.
                            for (auto& vertex: part.vertices) {
                                const auto bone =
                                    vertex.bone < boneCount && vertex.bone < pose.matrices.size() ? vertex.bone : 0;
                                if (bone < pose.matrices.size()) {
                                    const auto& m = pose.matrices[bone];
                                    const float p[3] = {vertex.position[0], vertex.position[1], vertex.position[2]};
                                    const float n[3] = {vertex.normal[0], vertex.normal[1], vertex.normal[2]};
                                    for (int i = 0; i < 3; ++i) {
                                        vertex.position[i] = m[std::size_t(i)] * p[0] + m[std::size_t(4 + i)] * p[1] +
                                                             m[std::size_t(8 + i)] * p[2] + m[std::size_t(12 + i)];
                                        vertex.normal[i] = m[std::size_t(i)] * n[0] + m[std::size_t(4 + i)] * n[1] +
                                                           m[std::size_t(8 + i)] * n[2];
                                    }
                                }
                                vertex.bone = 0;
                                for (int i = 0; i < 3; ++i) {
                                    vertex.position[i] = vertex.position[i] * modelScale + offset.at(std::size_t(i));
                                    low[std::size_t(i)] = std::min(low[std::size_t(i)], vertex.position[i]);
                                    high[std::size_t(i)] = std::max(high[std::size_t(i)], vertex.position[i]);
                                }
                            }
                            MapModelPartRow partRow;
                            partRow.modelId = pending.id;
                            partRow.texture = part.texture;
                            partRow.blend = int(part.blend);
                            partRow.houseColor = part.houseColor;
                            partRow.twoSided = part.twoSided;
                            partRow.vertices = toBlob(part.vertices);
                            partRow.indices = toBlob(part.indices);
                            bytes += partRow.vertices.size() + partRow.indices.size();
                            this->storage->insert(partRow);
                            ++parts;
                            if (!part.texture.empty() && !this->mapTextures.count(part.texture)) {
                                const auto found = loadedModel.textures.find(part.texture);
                                if (found != loadedModel.textures.end()) {
                                    this->mapTextures.insert(part.texture);
                                    // The texture goes once (mapTextures): the model's copy is not needed again.
                                    auto image = shrinkImage(std::move(found->second), 512);
                                    bytes += image.rgba.size();
                                    this->storage->insert(MapModelTextureRow{0,
                                                                             part.texture,
                                                                             int(image.width),
                                                                             int(image.height),
                                                                             toBlob(image.rgba)});
                                }
                            }
                        }
                    };
                writeParts(model, pending.modelOffset, 1.0f);
                // The template's further Draw modules with an Offset (a model that does not load is left out).
                for (const auto& piece: pending.pieces) {
                    auto pieceModel = this->loader->load(piece.model,
                                                         end_model::ModelLoader::Hiding{"", piece.hiddenSubObjects},
                                                         false);
                    if (pieceModel.error.empty()) {
                        writeParts(pieceModel, piece.offset, piece.modelScale);
                    }
                }
                row.state = parts > 0 ? "ready" : "error";
                row.message = parts > 0 ? std::to_string(parts) + " parts" : "nothing visible";
                if (parts > 0) {
                    row.minX = low[0];
                    row.minY = low[1];
                    row.minZ = low[2];
                    row.maxX = high[0];
                    row.maxY = high[1];
                    row.maxZ = high[2];
                }
                this->storage->replace(row);
            }
            // Two numbers of the map row: its blobs are not read and written again.
            using namespace sqlite_orm;
            this->storage->update_all(
                set(c(&MapRow::modelsLoaded) = int(this->nextMapModel), c(&MapRow::modelRevision) = ++this->revision),
                where(c(&MapRow::id) == 1));
            return true;
        });
        this->mapModelJobQueued = this->nextMapModel < this->mapModels.size();
        if (this->mapModelJobQueued) {
            this->jobs.push_back(LoadMapModels{});
        }
    }

    void EditorCore::writeMapObject(std::int64_t id, bool fresh) {
        using namespace sqlite_orm;
        if (!fresh) {
            this->storage->remove_all<MapPropertyRow>(where(c(&MapPropertyRow::objectId) == id));
        }
        const auto* entry = this->document ? this->document->find(id) : nullptr;
        if (!entry) {
            this->storage->remove<MapObjectRow>(id);
            return;
        }
        const auto placed = resolveObject(this->document->map(), entry->object, [&](const std::string& name) {
            return this->findObject(name);
        });
        MapObjectRow row;
        row.id = id;
        row.templateName = placed.templateName;
        row.kind = placed.kind;
        row.x = placed.x;
        row.y = placed.y;
        row.z = placed.z;
        row.height = entry->object.z;
        row.angle = placed.angle;
        row.flags = placed.flags;
        row.owner = placed.owner;
        row.color = int(placed.color);
        row.start = placed.start;
        row.side = this->document->objectForSide(id);
        row.hidden = !this->editor.state().showsObjectFor(row.side);
        if (const auto* info = this->findObject(placed.templateName)) {
            row.scale = info->scale.value_or(1);
            const auto tint = info->tint.value_or(std::array<float, 3>{1, 1, 1});
            row.tintR = tint[0];
            row.tintG = tint[1];
            row.tintB = tint[2];
        }
        if (!placed.model.empty()) {
            // One map_models row per distinct model, hidden parts and pieces, in first-use order.
            const auto offsetText = [](const std::array<float, 3>& offset) {
                return formatNumber(offset.at(0)) + "," + formatNumber(offset.at(1)) + "," + formatNumber(offset.at(2));
            };
            std::string piecesKey = offsetText(placed.modelOffset);
            for (const auto& piece: placed.pieces) {
                piecesKey += ";" + piece.model + "|" + piece.hiddenSubObjects + "|" + offsetText(piece.offset) + "|" +
                             formatNumber(piece.modelScale);
            }
            auto [it, added] = this->mapModelIds.emplace(
                ModelKey{placed.model, placed.muzzleFlashes, placed.hiddenSubObjects, piecesKey},
                std::int64_t(this->mapModelIds.size() + 1));
            if (added) {
                MapModelRow model;
                model.id = it->second;
                model.name = placed.model;
                model.state = "pending";
                this->storage->replace(model);
                this->mapModels.push_back(
                    PendingMapModel{it->second,
                                    placed.model,
                                    end_model::ModelLoader::Hiding{placed.muzzleFlashes, placed.hiddenSubObjects},
                                    placed.modelOffset,
                                    placed.pieces});
                if (!this->mapModelJobQueued && this->loader) {
                    this->jobs.push_back(LoadMapModels{});
                    this->mapModelJobQueued = true;
                }
            }
            row.modelId = it->second;
        }
        this->storage->replace(row);
        if (entry->object.properties.empty()) {
            return;
        }
        // One statement for all its properties (an object has ten or more, a map thousands of objects).
        auto insertProperty = this->storage->prepare(insert(
            into<MapPropertyRow>(),
            columns(&MapPropertyRow::objectId, &MapPropertyRow::key, &MapPropertyRow::type, &MapPropertyRow::value),
            values(std::make_tuple(id, std::string(), std::string(), std::string()))));
        for (const auto& value: entry->object.properties) {
            get<1>(insertProperty) = value.key;
            get<2>(insertProperty) = dictTypeName(value);
            get<3>(insertProperty) = value.toString();
            this->storage->execute(insertProperty);
        }
    }

    void EditorCore::updateMapEditState(const std::string& message) {
        if (!this->document) {
            return;
        }
        // The editing columns of the map row only: its blobs are not read and written again.
        using namespace sqlite_orm;
        const auto objectCount = int(
            std::count_if(this->document->objects().begin(), this->document->objects().end(), [](const auto& entry) {
                return entry.id != 0 && !entry.removed;
            }));
        this->storage->update_all(set(c(&MapRow::objectRevision) = ++this->revision,
                                      c(&MapRow::undoCount) = int(this->document->undoCount()),
                                      c(&MapRow::redoCount) = int(this->document->redoCount()),
                                      c(&MapRow::edited) =
                                          this->document->edited() || this->layer.edited() || this->audioFilesEdited,
                                      c(&MapRow::lastObject) = this->document->lastChangedId(),
                                      c(&MapRow::editMessage) = message,
                                      c(&MapRow::modelCount) = int(this->mapModelIds.size()),
                                      c(&MapRow::objectCount) = objectCount),
                                  where(c(&MapRow::id) == 1));
    }

    void EditorCore::runEditMap(const commands::Edit& edit) {
        const auto revision = this->document ? this->document->revision() : -1;
        const auto startPositions = this->document ? this->document->startPositions() : 0;
        const auto sideShown = this->editor.state().sideShown;
        this->editor.run(edit);
        if (this->editor.state().sideShown != sideShown) {
            this->publishSideFilter();
        }
        if (this->document) {
            // The view's terrain while a stroke goes on too (its step is still open); all of it with a new
            // terrain texture when the map's texture classes changed.
            if (this->document->terrain().textureClasses != this->atlasTextureClasses) {
                this->rebuildTerrainAtlas();
            } else if (const auto changedTerrain = this->document->takeChangedTerrain()) {
                this->refreshTerrainView(*changedTerrain);
            }
        }
        if (this->document && this->document->revision() != revision) {
            if (this->document->startPositions() != startPositions) {
                this->publishStartPositions();
            }
            for (const auto id: this->document->lastChanged()) {
                this->writeMapObject(id);
            }
            this->writeMapLinks();
            if (this->document->lastLayer()) {
                this->restoreLayer(std::holds_alternative<commands::Undo>(edit));
            }
            if (this->document->lastChangedPolygons()) {
                this->publishPolygons(true);
            }
            if (this->document->lastChangedWorldInfo()) {
                this->publishProperties();
            }
            if (this->document->lastChangedSidesList()) {
                // New teams are owners map.place takes; the scripts are rows of their own.
                this->publishStartPositions();
                this->rewriteMapScripts();
            }
            if (this->document->lastChangedTerrain()) {
                // The model's rows (the view's chunks and the heights are refreshTerrainView's).
                TerrainPublisher().publish(*this->storage, this->document->terrain());
                TextureUsagePublisher().publish(*this->storage,
                                                this->document->terrain(),
                                                this->editor.texturePalette(),
                                                ++this->revision);
            }
            this->updateMapEditState(this->editor.state().note);
        }
        this->publishEditor();
    }

    void EditorCore::publishSideFilter() {
        using namespace sqlite_orm;
        const auto& state = this->editor.state();
        // A map has a few sides among its objects: one statement for each.
        for (const auto& side: this->storage->select(distinct(&MapObjectRow::side))) {
            this->storage->update_all(set(c(&MapObjectRow::hidden) = !state.showsObjectFor(side)),
                                      where(c(&MapObjectRow::side) == side));
        }
        // The clients read map_objects again when its revision grows.
        this->storage->update_all(set(c(&MapRow::objectRevision) = ++this->revision), where(c(&MapRow::id) == 1));
    }

    void EditorCore::writeMapLinks() {
        this->storage->remove_all<MapLinkRow>();
        if (!this->document) {
            return;
        }
        for (const auto& link: this->document->links()) {
            const auto from = this->document->waypointObject(link[0]), to = this->document->waypointObject(link[1]);
            if (from != 0 && to != 0) {
                this->storage->insert(MapLinkRow{0, "waypoint", from, to});
            }
        }
        for (const auto& entry: this->document->objects()) {
            if (entry.id == 0 || entry.removed ||
                !(entry.object.flags & (mapObjectRoadPoint1 | mapObjectBridgePoint1))) {
                continue;
            }
            if (const auto partner = this->document->roadPartner(entry.id); partner != 0) {
                const bool bridge = entry.object.flags & mapObjectBridgePoint1;
                this->storage->insert(MapLinkRow{0, bridge ? "bridge" : "road", entry.id, partner});
            }
        }
    }

    void EditorCore::publishEditor() {
        const auto& state = this->editor.state();
        if (state == this->published && this->publishedSelection == state.selectionRevision) {
            return;
        }
        if (this->publishedSelection != state.selectionRevision) {
            this->storage->remove_all<MapSelectionRow>();
            for (const auto id: state.selection) {
                this->storage->insert(MapSelectionRow{0, id});
            }
            this->publishedSelection = state.selectionRevision;
        }
        MapEditorRow row;
        row.tool = state.tool;
        row.templateName = state.templateName;
        row.roadType = state.roadType;
        row.team = state.team;
        row.angle = state.angle;
        row.picker = state.picker;
        row.pending = state.pending.has_value();
        if (state.pending) {
            row.pendingX = state.pending->x;
            row.pendingY = state.pending->y;
        }
        row.roadStart = state.roadStart.has_value();
        if (state.roadStart) {
            row.roadX = state.roadStart->x;
            row.roadY = state.roadStart->y;
        }
        row.gesture = state.gesture;
        row.dragX = state.drag.x;
        row.dragY = state.drag.y;
        row.note = state.note;
        row.noteKind = state.noteKind;
        row.noteSerial = state.noteSerial;
        row.selectionRevision = state.selectionRevision;
        row.selectionCount = int(state.selection.size());
        row.clipboardCount = int(state.clipboardCount);
        const auto& polygonTriggerState = state.polygonTriggerState;
        row.polygonsShown = polygonTriggerState.shown;
        row.polygonsVisible = state.polygonTriggersVisible();
        row.polygonSelected = polygonTriggerState.selected.has_value();
        row.polygon = polygonTriggerState.selected.value_or(0);
        row.polygonPoint = polygonTriggerState.point;
        row.polygonPressX = polygonTriggerState.press.x;
        row.polygonPressY = polygonTriggerState.press.y;
        row.draftCount = int(polygonTriggerState.draft.size());
        row.waterAreasVisible = state.waterAreasVisible();
        row.waterMode = state.waterToolState.waterToolMode == WaterToolMode::fill ? "fill" : "area";
        row.waterHeight = state.waterToolState.height;
        const auto& heightToolState = state.heightToolState;
        row.brushShape = heightToolState.brushShape == BrushShape::square ? "square" : "round";
        row.brushWidth = double(heightToolState.width) * mapXYFactor;
        row.brushFeather = double(heightToolState.feather) * mapXYFactor;
        row.heightStrength = double(heightToolState.strength) * mapHeightScale;
        row.heightTarget = double(heightToolState.target) * mapHeightScale;
        row.smoothRate = heightToolState.smoothRate;
        row.smoothRadius = heightToolState.smoothRadius;
        row.rampWidth = heightToolState.rampWidth;
        row.rampActive = state.rampStart.has_value();
        if (state.rampStart) {
            row.rampX0 = state.rampStart->x;
            row.rampY0 = state.rampStart->y;
            row.rampX1 = state.rampEnd.x;
            row.rampY1 = state.rampEnd.y;
        }
        row.texture = state.textureToolState.texture;
        const auto& passabilityToolState = state.passabilityToolState;
        row.passabilityMode =
            passabilityToolState.passabilityMode == PassabilityMode::passable ? "passable" : "impassable";
        row.passabilityShown = passabilityToolState.shown;
        row.passabilityVisible = state.passabilityVisible();
        row.sideShown = state.sideShown;
        this->publishPolygonDraft();
        row.revision = ++this->revision;
        this->storage->replace(row);
        this->published = state;
    }

    std::string EditorCore::writeMapFiles(const std::filesystem::path& target) {
        for (const auto& folder: this->gameFolders) {
            if (isInside(target, folder)) {
                return "error: not saved, " + target.string() + " is inside the game folder";
            }
        }
        // Always an END map: map.save refuses any other name (commands.cpp), Save As and Play
        // name an .endmap.
        return this->writeEndMapFile(target);
    }

    void EditorCore::runSaveMap(const SaveMapTo& save) {
        if (!this->document) {
            return;
        }
        const auto& path = save.path;
        const bool saveAs = save.saveAs;
        const bool replace = save.replace;
        const std::filesystem::path target(path);
        using namespace sqlite_orm;
        std::error_code error;
        // The file the map is (savedPath) is saved over; any other takes no official map's name.
        const bool savedOver =
            this->storage->count<MapRow>(where(c(&MapRow::id) == 1 and c(&MapRow::savedPath) == path)) != 0;
        const auto refusal = savedOver ? std::string() : this->officialSaveRefusal(target);
        // Save As into the Maps folder does not silently replace another map: the store says
        // which file is in the way, and the client asks before sending "replace".
        if (refusal.empty() && saveAs && !replace && std::filesystem::exists(target, error) &&
            this->storage->count<MapRow>(where(c(&MapRow::id) == 1 and c(&MapRow::savedPath) == path)) == 0) {
            const auto message = "error: " + target.parent_path().filename().string() +
                                 " already exists in the Maps folder; save again to replace it";
            this->storage->transaction([&] {
                this->storage->update_all(set(c(&MapRow::saveConflict) = path), where(c(&MapRow::id) == 1));
                this->updateMapEditState(message);
                this->editor.setNote(message, "error");
                this->publishEditor();
                return true;
            });
            return;
        }
        auto message = refusal.empty() ? this->writeMapFiles(target) : refusal;
        std::string warning;
        this->storage->transaction([&] {
            if (message.empty()) {
                this->document->markSaved();
                this->layer.markSaved();
                this->audioFilesEdited = false;
                this->publishLayer("");
                this->storage->update_all(set(c(&MapRow::saveConflict) = "", c(&MapRow::savedPath) = path),
                                          where(c(&MapRow::id) == 1));
                message = save.what.empty() ? "Saved " + path : save.what + ", saved as " + path;
                warning = this->startPositionWarning();
            } else {
                this->storage->update_all(set(c(&MapRow::saveConflict) = ""), where(c(&MapRow::id) == 1));
            }
            if (!warning.empty()) {
                message += ". " + warning;
            }
            this->updateMapEditState(message);
            this->editor.setNote(message,
                                 message.rfind("error", 0) == 0 ? "error"
                                 : warning.empty()              ? "info"
                                                                : "warning");
            this->publishEditor();
            return true;
        });
        this->publishProperties();  // a map without a name is listed by its new file name
        if (!this->userMapsFolder.empty() && isInside(target, this->userMapsFolder)) {
            this->relistMaps();
        }
    }

    std::string EditorCore::defaultGameApp() const {
        if (!this->endGame.empty() && !programForApp(this->endGame).empty()) {
            return this->endGame;
        }
        const bool baseGame = !this->userMapsFolder.empty() && isBaseGameUserMaps(this->userMapsFolder);
        return end_editor::defaultGameApp(homeFolder(), baseGame);
    }

    std::optional<int> EditorCore::colorIndex(std::string_view name) const {
        const auto found = std::find(this->colorNames.begin(), this->colorNames.end(), name);
        if (found == this->colorNames.end()) {
            return std::nullopt;
        }
        return int(found - this->colorNames.begin());
    }

    void EditorCore::writePlay() {
        this->play.id = 1;
        this->play.appResolved = this->play.app.empty() ? this->defaultGameApp() : this->play.app;
        this->play.revision = ++this->revision;
        this->storage->replace(this->play);
    }

    std::string EditorCore::setPlaySetting(const commands::PlaySetting& setting) {
        auto error =
            std::visit(Overloaded{[this](const commands::SetPlayApp& app) {
                                      this->play.app = app.app;  // "" goes back to the default
                                      if (this->loader) {
                                          this->jobs.push_back(ListMaps{});  // that game's official maps
                                      }
                                      return std::string();
                                  },
                                  [this](const commands::SetPlayFaction& faction) {
                                      const auto& name = faction.faction;
                                      const bool known =
                                          name == "Random" || this->factionNames.empty() ||
                                          std::find(this->factionNames.begin(), this->factionNames.end(), name) !=
                                              this->factionNames.end();
                                      if (!known) {
                                          return this->refuse("error:unknown_faction",
                                                              "No playable faction " + name + " in PlayerTemplate.ini");
                                      }
                                      this->play.faction = name;
                                      return std::string();
                                  },
                                  [this](const commands::SetPlayColor& color) {
                                      const auto& name = color.color;
                                      if (name != "Random" && !this->colorNames.empty() && !this->colorIndex(name)) {
                                          return this->refuse("error:unknown_color",
                                                              "No player color " + name + " in Multiplayer.ini");
                                      }
                                      this->play.color = name;
                                      return std::string();
                                  },
                                  [this](const commands::SetPlayAiCount& ai) {
                                      this->play.aiCount = ai.count;
                                      return std::string();
                                  },
                                  [this](const commands::SetPlayStart& start) {
                                      this->play.startPosition = start.position;
                                      return std::string();
                                  },
                                  [this](const commands::SetPlayDifficulty& difficulty) {
                                      this->play.aiDifficulty = difficulty.difficulty;
                                      return std::string();
                                  },
                                  [this](const commands::StopPlay&) {
                                      if (this->play.state == "running") {
                                          stopProcess(this->play.pid);
                                          this->playStopAsked = std::chrono::steady_clock::now();
                                      }
                                      return std::string();
                                  }},
                       setting);
        if (!error.empty()) {
            return error;
        }
        this->storage->transaction([&] {
            this->writePlay();
            return true;
        });
        return "";
    }

    void EditorCore::pollPlay() {
        if (this->play.state != "running") {
            return;
        }
        const auto code = pollProcess(this->play.pid);
        if (!code) {
            // A game that does not quit when asked (SIGTERM while it loads) is ended.
            if (this->playStopAsked &&
                std::chrono::steady_clock::now() - *this->playStopAsked > std::chrono::seconds(3)) {
                stopProcess(this->play.pid, true);
                this->playStopAsked.reset();
            }
            return;
        }
        this->playStopAsked.reset();
        this->play.state = "exited";
        this->play.exitCode = *code;
        this->play.message = "The game ended (exit code " + std::to_string(*code) + ")";
        this->play.pid = 0;
        this->storage->transaction([&] {
            this->writePlay();
            return true;
        });
    }

    void EditorCore::runPlayMap() {
        if (!this->document) {
            return;
        }
        std::string message;
        std::string warning;
        // The test copy is an END map file (END-TRIGGERS-DESIGN.md 7.10), what Save as END map
        // writes: the game reads every map as END map content, so this is the file it plays.
        const auto testFolder = std::filesystem::path(this->userMapsFolder) / testMapName;
        const auto target = testFolder / (std::string(testMapName) + std::string(end_map::Format::extension));
        // Play writes only that file. A test copy an older editor left (the .map with its preview
        // and side files) would be a second map in the folder.
        for (const auto& staleName: {std::string(testMapName) + ".map",
                                     std::string(testMapName) + ".tga",
                                     std::string("map.ini"),
                                     std::string("map.str")}) {
            std::error_code error;
            std::filesystem::remove(testFolder / staleName, error);
        }
        // Type errors in the triggers are compile errors: the game would refuse the map
        // (END-TRIGGERS-DESIGN.md 10.2, 12.3).
        if (this->triggerErrorCount > 0) {
            message = "error: the triggers have errors: " + std::to_string(this->triggerErrorCount) +
                      "; fix them before Play";
        } else {
            message = this->writeMapFiles(target);
        }
        const auto app = this->play.app.empty() ? this->defaultGameApp() : this->play.app;
        const auto program = programForApp(app);
        if (message.empty() && program.empty()) {
            message = "error: no game app at " + app + " (choose it in the Play settings)";
        }
        if (message.empty()) {
            // Play again restarts the test: the game the last Play started is closed first.
            if (this->play.state == "running") {
                // Asked to quit; ended for good when it has not after 3 s.
                stopProcess(this->play.pid);
                bool ended = false;
                for (int i = 0; i < 150 && !ended; ++i) {
                    ended = pollProcess(this->play.pid).has_value();
                    if (!ended) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(20));
                    }
                }
                if (!ended) {
                    stopProcess(this->play.pid, true);
                    for (int i = 0; i < 50 && !pollProcess(this->play.pid); ++i) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(20));
                    }
                }
                this->playStopAsked.reset();
            }
            LaunchRequest request;
            request.program = program;
            request.arguments = {"-testMap",
                                 target.string(),
                                 "-testMapFaction",
                                 this->play.faction,
                                 "-testMapAI",
                                 std::to_string(this->play.aiCount),
                                 "-testMapAIDifficulty",
                                 this->play.aiDifficulty,
                                 "-testMapStart",
                                 std::to_string(this->play.startPosition)};
            // Random (or a color this game does not have) leaves the color to the game.
            if (const auto color = this->colorIndex(this->play.color)) {
                request.arguments.emplace_back("-testMapColor");
                request.arguments.push_back(std::to_string(*color));
            }
            // The game reads the same data the editor shows.
            if (!this->gameFolders.empty()) {
                request.environment.emplace_back("CNC_GENERALS_ZH_PATH", this->gameFolders.front().string());
            }
            if (this->gameFolders.size() > 1) {
                request.environment.emplace_back("CNC_GENERALS_PATH", this->gameFolders[1].string());
            }
            // Its user data folder is the one whose Maps folder has the test copy (the same one by
            // default; GeneralsX reads GENERALSX_USER_DATA_DIR).
            request.environment.emplace_back("GENERALSX_USER_DATA_DIR",
                                             std::filesystem::path(this->userMapsFolder).parent_path().string());
            request.logPath = (std::filesystem::path(this->path).parent_path() / "play.log").string();
            // A new test play: the errors of the last one are gone, its play.log is followed.
            this->followPlayLog(request.logPath);
            const auto launched = launchProcess(request);
            std::string command = request.program;
            for (const auto& argument: request.arguments) {
                command.append(1, '\t').append(argument);
            }
            this->play.command = command;
            this->play.mapPath = target.string();
            this->play.logPath = request.logPath;
            if (launched.error.empty()) {
                this->play.state = "running";
                this->play.pid = launched.pid;
                this->play.exitCode = 0;
                ++this->play.runs;
                using namespace sqlite_orm;
                std::string name = "the map";
                for (auto&& mapName: this->storage->select(&MapRow::name, where(c(&MapRow::id) == 1), limit(1))) {
                    name = std::move(mapName);
                }
                message = "Playing " + name + " in " + std::filesystem::path(app).filename().string();
                warning = this->startPositionWarning();
                if (!warning.empty()) {
                    message += ". " + warning + "; Play starts it as a mission";
                }
                this->play.message = message;
            } else {
                message = "error: " + launched.error;
            }
        }
        if (message.rfind("error", 0) == 0) {
            this->play.state = "error";
            this->play.message = message;
            this->play.pid = 0;
        }
        this->storage->transaction([&] {
            this->writePlay();
            this->publishTriggers();
            this->editor.setNote(message,
                                 message.rfind("error", 0) == 0 ? "error"
                                 : warning.empty()              ? "info"
                                                                : "warning");
            this->publishEditor();
            return true;
        });
    }
}
