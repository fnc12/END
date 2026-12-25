#include "model/editor_model.h"

#include "core/command_text.h"
#include "core/number_text.h"
#include "model/tool_kinds.h"

#include <glibmm/main.h>
#include <glibmm/miscutils.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>

namespace end_editor::client {

    EditorModel::EditorModel(std::string_view databasePath,
                             Settings settings,
                             GameFolders gameFolders,
                             bool background) :
        settings(std::move(settings)), gameFolders(std::move(gameFolders)), background(background) {
        std::string path{databasePath};
        if (path.empty()) {
            path = defaultDatabasePath();
        }
        std::error_code error;
        std::filesystem::create_directories(std::filesystem::path(path).parent_path(), error);
        if (!this->coreLibrary.initialize(path)) {
            this->coreError = "The editor core could not open " + path;
            return;
        }
        this->coreStarted = true;
        const auto storePath = this->coreLibrary.databasePath();
        this->storeReader.emplace(storePath);
        this->coreStoreReader.emplace(storePath);
        if (this->storeReader->sqliteVersion() != this->coreLibrary.sqliteVersion()) {
            this->coreError = "The store is read with SQLite " + this->storeReader->sqliteVersion() +
                              ", not the core's " + std::string(this->coreLibrary.sqliteVersion());
        }
        this->dispatcher.connect(sigc::mem_fun(*this, &EditorModel::takePosted));
        this->coreQueue.emplace(
            this->coreLibrary,
            *this->coreStoreReader,
            [this](StoreChanges storeChanges) {
                if (!this->background) {
                    this->apply(std::move(storeChanges));
                    return;
                }
                {
                    const std::lock_guard lock(this->postedMutex);
                    this->posted.push_back([this, storeChanges = std::move(storeChanges)]() mutable {
                        this->apply(std::move(storeChanges));
                    });
                }
                this->dispatcher.emit();
            },
            background);
        this->coreQueue->startAgentTicks();
    }

    EditorModel::~EditorModel() {
        this->shutdown();
    }

    std::string EditorModel::defaultDatabasePath() {
        return (std::filesystem::path(Glib::get_user_cache_dir()) / "END Editor" / "editor.sqlite").string();
    }

    bool EditorModel::start(std::string_view gameDirectory, std::string_view baseDirectory) {
        if (this->background) {
            this->timer = Glib::signal_timeout().connect(
                [this] {
                    if (this->coreQueue) {
                        this->coreQueue->poll();
                    }
                    return true;
                },
                100);
        }
        std::string game{gameDirectory};
        if (game.empty()) {
            if (auto found = this->gameFolders.initialGameDirectory(this->settings.lastGameDirectory)) {
                game = found->string();
            }
        }
        if (game.empty()) {
            return false;
        }
        this->openGame(game, baseDirectory);
        return true;
    }

    void EditorModel::shutdown() {
        this->timer.disconnect();
        if (this->coreQueue) {
            this->coreQueue.reset();  // after what was sent
        }
        this->coreStoreReader.reset();
        this->storeReader.reset();
        if (this->coreStarted) {
            this->coreStarted = false;
            this->coreLibrary.shutdown();
        }
    }

    void EditorModel::takePosted() {
        std::deque<std::function<void()>> works;
        {
            const std::lock_guard lock(this->postedMutex);
            works.swap(this->posted);
        }
        for (auto& work: works) {
            work();
        }
    }

    void EditorModel::send(std::string_view command, Answer answer) {
        if (!this->coreQueue) {
            return;
        }
        if (!answer) {
            this->coreQueue->send(std::string(command));
            return;
        }
        if (!this->background) {
            this->coreQueue->send(std::string(command), [answer = std::move(answer)](std::string result) {
                answer(result);
            });
            return;
        }
        this->coreQueue->send(std::string(command), [this, answer = std::move(answer)](std::string result) {
            {
                const std::lock_guard lock(this->postedMutex);
                this->posted.push_back([answer, result = std::move(result)] {
                    answer(result);
                });
            }
            this->dispatcher.emit();
        });
    }

    void EditorModel::drain() {
        if (this->coreQueue) {
            this->coreQueue->drain();
        }
    }

    void EditorModel::openGame(std::string_view gameDirectory, std::string_view chosenBase) {
        if (!chosenBase.empty()) {
            this->settings.baseGameDirectory = chosenBase;
        }
        const std::filesystem::path game{gameDirectory};
        this->send(CommandText("maps.user").argument(this->gameFolders.userMapsFolder(game).string()).text());
        // END next to the editor (the END Flatpak installed with it, or a native Game folder beside the editor's):
        // Play's default game and where its official maps are.
        std::error_code error;
        const auto program = std::filesystem::read_symlink("/proc/self/exe", error);
        const auto endGame = error ? std::filesystem::path() : this->gameFolders.endNextToEditor(program.parent_path());
        this->send(CommandText("end.game").argument(endGame.string()).text());
        CommandText command("game.open");
        command.argument(game.string());
        const auto base = this->gameFolders.baseGameDirectory(game, this->settings.baseGameDirectory);
        if (base && *base != game) {
            command.argument(base->string());
        }
        this->send(command.text(), [this, game = game.string()](std::string_view result) {
            if (result.empty()) {
                this->settings.lastGameDirectory = game;
                this->settings.save();
            } else {
                this->coreError = "game.open: " + std::string(result);
                this->changed.emit(ChangeSet{Change::status});
            }
        });
    }

    void EditorModel::openMap(std::string_view path) {
        const std::string requested{path};
        this->mapRequest = requested;
        this->mapLoadingName = std::filesystem::path(requested).stem().string();
        this->mapState = "loading";
        this->mapMessage = "Reading the map";
        this->mapProgress = 0;
        this->changed.emit(ChangeSet{Change::map, Change::mapEdit});
        this->send(CommandText("map.open").argument(requested).text(), [this, requested](std::string_view result) {
            if (result.empty() || this->mapRequest != requested) {
                return;
            }
            this->mapRequest.reset();
            this->mapState = "error";
            this->mapMessage = "map.open: " + std::string(result);
            this->changed.emit(ChangeSet{Change::map, Change::mapEdit});
        });
    }

    void EditorModel::createMap(std::string_view name,
                                std::string_view width,
                                std::string_view height,
                                std::string_view border,
                                std::string_view baseHeight,
                                std::string_view texture,
                                int startPositions,
                                bool replace) {
        const auto path = (this->userMapsFolder() / std::string(name) / (std::string(name) + ".endmap")).string();
        this->mapRequest = path;
        this->mapLoadingName = name;
        CommandText command("map.new");
        command.argument(name).argument(width).argument(height).argument(border).argument(baseHeight).argument(texture);
        command.integer(startPositions);
        if (replace) {
            command.argument("replace");
        }
        this->send(command.text(), [this, path](std::string_view result) {
            if (!result.empty() && this->mapRequest == path) {
                this->mapRequest.reset();  // refused at once (the note says why)
            }
        });
    }

    void EditorModel::saveMap(std::string_view file) {
        this->send(CommandText("map.save").argument(file).text());
    }

    void EditorModel::undo() {
        this->send("map.undo");
    }

    void EditorModel::redo() {
        this->send("map.redo");
    }

    void EditorModel::copy() {
        this->send("edit.copy");
    }

    void EditorModel::paste() {
        CommandText command("edit.paste");
        if (this->cursorGround) {
            command.number(this->cursorGround->at(0)).number(this->cursorGround->at(1));
        } else {
            command.raw("").raw("");
        }
        this->send(command.text());
    }

    void EditorModel::duplicate() {
        this->send("edit.duplicate");
    }

    void EditorModel::selectAll() {
        this->send("edit.select_all");
    }

    void EditorModel::playMap() {
        this->send("map.play");
    }

    void EditorModel::stopGame() {
        this->send("play.stop");
    }

    bool EditorModel::canEditMap() const {
        return this->mapState == "ready";
    }

    std::filesystem::path EditorModel::userMapsFolder() const {
        return this->gameFolders.userMapsFolder(this->statusRow.gameDir);
    }

    std::vector<std::string> EditorModel::sideChoices() const {
        std::vector<std::string> sides;
        const auto add = [&sides](const std::string& side) {
            if (!side.empty() && std::find(sides.begin(), sides.end(), side) == sides.end()) {
                sides.push_back(side);
            }
        };
        for (const auto& factionRow: this->factions) {
            add(factionRow.side);
        }
        for (const auto& mapObjectRow: this->mapScene.objects) {
            add(mapObjectRow.side);
        }
        return sides;
    }

    std::vector<MapPropertyRow> EditorModel::mapObjectProperties(std::int64_t objectId) {
        if (!this->storeReader) {
            return {};
        }
        try {
            return this->storeReader->mapObjectProperties(objectId);
        } catch (const std::exception& exception) {
            std::cerr << "END Editor: " << exception.what() << '\n';
            return {};
        }
    }

    ScriptDetail EditorModel::scriptDetail(std::int64_t scriptId) {
        if (!this->storeReader) {
            return {};
        }
        try {
            return this->storeReader->scriptDetail(scriptId);
        } catch (const std::exception& exception) {
            std::cerr << "END Editor: " << exception.what() << '\n';
            return {};
        }
    }

    const EditorTermRow* EditorModel::editorTerm(std::string_view key) const {
        const auto found = this->editorTerms.find(std::string(key));
        return found == this->editorTerms.end() ? nullptr : &found->second;
    }

    const PolygonTriggerTermRow* EditorModel::polygonTriggerTerm(std::string_view term) const {
        const auto found = this->polygonTriggerTerms.find(std::string(term));
        return found == this->polygonTriggerTerms.end() ? nullptr : &found->second;
    }

    bool EditorModel::isHeightTool() const {
        return client::isHeightTool(this->mapEditorRow.tool);
    }

    bool EditorModel::isTextureTool() const {
        return client::isTextureTool(this->mapEditorRow.tool);
    }

    void EditorModel::apply(StoreChanges storeChanges) {
        ChangeSet changeSet;
        if (storeChanges.status) {
            const bool gameChanged = storeChanges.status->revision != this->statusRow.revision;
            this->statusRow = std::move(*storeChanges.status);
            if (gameChanged) {
                this->mapRequest.reset();  // game.open closed the map
            }
            changeSet.add(Change::status);
        }
        if (storeChanges.objectsData) {
            auto& objectsData = *storeChanges.objectsData;
            this->objects = std::move(objectsData.objects);
            this->commandSets = std::move(objectsData.commandSets);
            this->commandButtons = std::move(objectsData.commandButtons);
            this->armors = std::move(objectsData.armors);
            this->layerRow = std::move(objectsData.layerRow);
            this->layerWeapons = std::move(objectsData.layerWeapons);
            this->layerNotes = std::move(objectsData.layerNotes);
            changeSet.add(Change::objects).add(Change::layer);
        }
        if (storeChanges.gameData) {
            auto& gameData = *storeChanges.gameData;
            this->warnings = std::move(gameData.warnings);
            this->maps = std::move(gameData.maps);
            this->roadTypes = std::move(gameData.roadTypes);
            this->factions = std::move(gameData.factions);
            this->playerColors = std::move(gameData.playerColors);
            this->newMapRow = std::move(gameData.newMapRow);
            this->terrainTextures = std::move(gameData.terrainTextures);
            this->editorTerms.clear();
            for (auto& editorTermRow: gameData.editorTerms) {
                this->editorTerms.emplace(editorTermRow.term, editorTermRow);
                this->editorTerms.insert_or_assign(editorTermRow.subject + "/" + editorTermRow.term, editorTermRow);
            }
            changeSet.add(Change::textures)
                .add(Change::objects)
                .add(Change::maps)
                .add(Change::preview)
                .add(Change::play);
        }
        if (storeChanges.terrainTextures) {
            this->terrainTextures = std::move(*storeChanges.terrainTextures);
            changeSet.add(Change::textures);
        }
        if (storeChanges.maps) {
            this->maps = std::move(*storeChanges.maps);
            changeSet.add(Change::maps);
        }
        this->applyMap(storeChanges, changeSet);
        if (storeChanges.editorChange) {
            auto& editorChange = *storeChanges.editorChange;
            auto& fresh = editorChange.mapEditorRow;
            if (fresh.gesture != this->mapEditorRow.gesture || fresh.dragX != this->mapEditorRow.dragX ||
                fresh.dragY != this->mapEditorRow.dragY) {
                changeSet.add(Change::gesture);
            }
            if (editorChange.selection && *editorChange.selection != this->selection) {
                this->selection = std::move(*editorChange.selection);
                changeSet.add(Change::selection);
            }
            if (fresh.polygonsShown != this->mapEditorRow.polygonsShown ||
                fresh.polygonsVisible != this->mapEditorRow.polygonsVisible ||
                fresh.polygonSelected != this->mapEditorRow.polygonSelected ||
                fresh.polygon != this->mapEditorRow.polygon || fresh.polygonPoint != this->mapEditorRow.polygonPoint ||
                fresh.waterAreasVisible != this->mapEditorRow.waterAreasVisible ||
                fresh.waterMode != this->mapEditorRow.waterMode ||
                fresh.waterHeight != this->mapEditorRow.waterHeight ||
                editorChange.draft.size() != this->polygonDraft.size()) {
                changeSet.add(Change::polygons);
            }
            this->polygonDraft = std::move(editorChange.draft);
            changeSet.add(Change::editor);
            this->mapEditorRow = std::move(fresh);
            if (client::isHeightTool(this->mapEditorRow.tool)) {
                this->lastHeightTool = this->mapEditorRow.tool;
            }
            if (client::isTextureTool(this->mapEditorRow.tool)) {
                this->lastTextureTool = this->mapEditorRow.tool;
            }
        }
        if (storeChanges.playRow) {
            this->playRow = std::move(*storeChanges.playRow);
            changeSet.add(Change::play);
            if (!this->playAppOffered) {
                this->playAppOffered = true;
                const char* playApp = std::getenv("END_EDITOR_PLAY_APP");
                if (playApp && *playApp && this->playRow.app.empty()) {
                    this->send(CommandText("play.app").argument(playApp).text());
                }
            }
        }
        if (storeChanges.previewChange) {
            auto& previewChange = *storeChanges.previewChange;
            // A model asked for before the last one: the last one's result follows.
            const auto requested = this->modelRequest.substr(0, this->modelRequest.find('\t'));
            if (requested.empty() || previewChange.name == requested) {
                this->modelState = previewChange.state;
                this->modelMessage = previewChange.state == "loading" ? previewChange.name : previewChange.message;
                if (previewChange.previewModel) {
                    this->previewModel = std::move(*previewChange.previewModel);
                }
                if (previewChange.animations) {
                    this->animations = std::move(*previewChange.animations);
                }
                changeSet.add(Change::preview);
            }
        }
        if (!changeSet.empty()) {
            this->changed.emit(changeSet);
        }
    }

    void EditorModel::showModel(const ObjectRow& objectRow) {
        const auto request = objectRow.model + "\t" + objectRow.muzzleFlashes + "\t" + objectRow.hiddenSubObjects;
        if (request == this->modelRequest) {
            return;
        }
        this->modelRequest = request;
        if (objectRow.model.empty()) {
            this->modelState = "error";
            this->modelMessage = "This object has no model";
            this->previewModel = PreviewModel{};
            this->animations.clear();
            this->changed.emit(ChangeSet{Change::preview});
            return;
        }
        // Shown at once; the store says "loading" too once the core's thread gets to the command.
        this->modelState = "loading";
        this->modelMessage = objectRow.model;
        this->changed.emit(ChangeSet{Change::preview});
        this->send(CommandText("model.open")
                       .argument(objectRow.model)
                       .argument(objectRow.muzzleFlashes)
                       .argument(objectRow.hiddenSubObjects)
                       .text(),
                   [this, request](std::string_view result) {
                       if (result.empty() || this->modelRequest != request) {
                           return;
                       }
                       this->modelState = "error";
                       this->modelMessage = result;
                       this->changed.emit(ChangeSet{Change::preview});
                   });
    }

    void EditorModel::playAnimation(std::string_view animation) {
        this->send(CommandText("model.animation").argument(animation).text());
    }

    std::array<std::string, 18> EditorModel::slots(const ObjectRow& objectRow) const {
        if (!objectRow.commandSet.empty()) {
            const auto found = this->commandSets.find(objectRow.commandSet);
            if (found != this->commandSets.end()) {
                return found->second;
            }
        }
        return {};
    }

    const CommandButtonRow* EditorModel::commandButton(std::string_view name) const {
        if (name.empty()) {
            return nullptr;
        }
        const auto found = this->commandButtons.find(std::string(name));
        return found == this->commandButtons.end() ? nullptr : &found->second;
    }

    void EditorModel::applyMap(StoreChanges& storeChanges, ChangeSet& changeSet) {
        if (this->mapRequest && storeChanges.mapPath != *this->mapRequest) {
            return;
        }
        if (storeChanges.openedMap) {
            auto& openedMap = *storeChanges.openedMap;
            if (openedMap.state != "loading") {
                this->mapRequest.reset();
            }
            this->mapState = std::move(openedMap.state);
            this->mapMessage = std::move(openedMap.message);
            this->mapProgress = openedMap.progress;
            this->mapModels.clear();
            this->mapModelTextures.clear();
            this->mapModelCount = openedMap.modelCount;
            this->mapModelsLoaded = 0;
            this->mapScene = std::move(openedMap.mapScene);
            this->mapWarnings = std::move(openedMap.warnings);
            this->mapEditState = std::move(openedMap.mapEditState);
            this->mapPlayers = std::move(openedMap.players);
            this->mapScripts = std::move(openedMap.scripts);
            this->mapProperties = {};
            changeSet.add(Change::map)
                .add(Change::mapObjects)
                .add(Change::mapEdit)
                .add(Change::mapModels)
                .add(Change::polygons)
                .add(Change::terrain)
                .add(Change::triggers)
                .add(Change::properties);
        }
        if (storeChanges.mapProgress) {
            this->mapProgress = storeChanges.mapProgress->progress;
            this->mapMessage = std::move(storeChanges.mapProgress->message);
            changeSet.add(Change::mapEdit);
        }
        if (storeChanges.mapEditState) {
            if (storeChanges.mapEditState->saveConflict != this->mapEditState.saveConflict) {
                changeSet.add(Change::saveConflict);
            }
            if (storeChanges.mapEditState->triggerRevision != this->mapEditState.triggerRevision) {
                changeSet.add(Change::triggers);
            }
            if (storeChanges.mapEditState->propertiesRevision != this->mapEditState.propertiesRevision) {
                changeSet.add(Change::properties);
            }
            this->mapEditState = std::move(*storeChanges.mapEditState);
            changeSet.add(Change::mapEdit);
        }
        if (storeChanges.mapObjectsChange) {
            this->mapScene.objects = std::move(storeChanges.mapObjectsChange->objects);
            this->mapScene.links = std::move(storeChanges.mapObjectsChange->links);
            this->mapScene.objectsRevision = storeChanges.mapObjectsChange->revision;
            changeSet.add(Change::mapObjects);
        }
        if (storeChanges.polygonTriggersChange) {
            this->mapScene.polygonTriggers = std::move(storeChanges.polygonTriggersChange->polygonTriggers);
            this->mapScene.water = std::move(storeChanges.polygonTriggersChange->water);
            this->mapScene.polygonRevision = storeChanges.polygonTriggersChange->revision;
            changeSet.add(Change::polygons);
        }
        if (storeChanges.terrainChange) {
            // The ground changed: the chunks built again replace theirs, the heights are the new ones.
            auto& terrainChange = *storeChanges.terrainChange;
            this->mapScene.heights = std::move(terrainChange.heights);
            for (auto& chunk: terrainChange.chunks) {
                for (auto& shown: this->mapScene.terrain) {
                    if (shown.id == chunk.id) {
                        shown = std::move(chunk);
                        break;
                    }
                }
            }
            this->mapScene.terrainRevision = terrainChange.revision;
            if (terrainChange.atlas) {
                // The core made the terrain texture again (the map's texture classes changed).
                this->mapScene.atlas = std::move(terrainChange.atlas);
                this->mapScene.atlasRevision = terrainChange.atlasRevision;
            }
            changeSet.add(Change::terrain);
        }
        if (storeChanges.mapTriggers) {
            this->mapTriggers = std::move(*storeChanges.mapTriggers);
            changeSet.add(Change::triggers);
        }
        if (storeChanges.polygonTriggerTerms) {
            this->polygonTriggerTerms.clear();
            for (auto& polygonTriggerTermRow: *storeChanges.polygonTriggerTerms) {
                this->polygonTriggerTerms.insert_or_assign(polygonTriggerTermRow.term, polygonTriggerTermRow);
            }
            changeSet.add(Change::polygons);
        }
        if (storeChanges.editorTerms) {
            this->editorTerms.clear();
            for (auto& editorTermRow: *storeChanges.editorTerms) {
                this->editorTerms.emplace(editorTermRow.term, editorTermRow);
                this->editorTerms.insert_or_assign(editorTermRow.subject + "/" + editorTermRow.term, editorTermRow);
            }
            changeSet.add(Change::properties).add(Change::triggers);
        }
        if (storeChanges.mapProperties) {
            this->mapProperties = std::move(*storeChanges.mapProperties);
            changeSet.add(Change::properties);
        }
        if (storeChanges.textureUsage) {
            this->textureUsage = std::move(*storeChanges.textureUsage);
            this->textureRefusals.clear();
            for (auto& refusal: storeChanges.textureRefusals) {
                this->textureRefusals.insert_or_assign(refusal.name, refusal.note);
            }
            changeSet.add(Change::textures);
        }
        if (storeChanges.mapModelsChange) {
            auto& mapModelsChange = *storeChanges.mapModelsChange;
            this->mapModelCount = mapModelsChange.modelCount;
            this->mapModelsLoaded = mapModelsChange.modelsLoaded;
            for (auto& texture: mapModelsChange.textures) {
                auto name = texture.name;
                this->mapModelTextures.try_emplace(std::move(name), std::move(texture));
            }
            for (auto& model: mapModelsChange.models) {
                this->mapModels.push_back(std::move(model));
            }
            changeSet.add(Change::mapModels);
        }
    }
}
