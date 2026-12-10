#include "core/core_queue.h"

#include <iostream>

namespace end_editor::client {

    namespace {
        // Store reads while work is queued: at most one per this time (each slice of loading is not worth a UI
        // update of its own).
        constexpr auto readInterval = std::chrono::milliseconds(100);

        constexpr auto agentTickInterval = std::chrono::milliseconds(20);
    }

    CoreQueue::CoreQueue(CoreLibrary& coreLibrary, StoreReader& storeReader, Publish publish, bool background) :
        coreLibrary(coreLibrary), storeReader(storeReader), publish(std::move(publish)), background(background) {
        if (this->background) {
            this->thread = std::thread([this] {
                this->run();
            });
        }
    }

    CoreQueue::~CoreQueue() {
        if (!this->background) {
            return;
        }
        {
            const std::lock_guard lock(this->mutex);
            this->stopping = true;
        }
        this->wake.notify_one();
        this->thread.join();
    }

    void CoreQueue::post(std::function<void()> work) {
        if (!this->background) {
            work();
            return;
        }
        {
            const std::lock_guard lock(this->mutex);
            this->works.push_back(std::move(work));
        }
        this->wake.notify_one();
    }

    void CoreQueue::run() {
        auto nextAgentTick = std::chrono::steady_clock::now() + agentTickInterval;
        for (;;) {
            std::function<void()> work;
            {
                std::unique_lock lock(this->mutex);
                if (this->agentTicks) {
                    this->wake.wait_until(lock, nextAgentTick, [this] {
                        return this->stopping || !this->works.empty();
                    });
                } else {
                    this->wake.wait(lock, [this] {
                        return this->stopping || !this->works.empty();
                    });
                }
                if (this->works.empty()) {
                    if (this->stopping) {
                        return;
                    }
                    // The agent server's own tick: one update (a poll of its sockets); work it queued goes on
                    // update after update like the UI's own.
                    nextAgentTick = std::chrono::steady_clock::now() + agentTickInterval;
                    lock.unlock();
                    if (!this->continuing) {
                        this->coreLibrary.update();
                        if (this->coreLibrary.pendingWork() > 0) {
                            this->tick(false);
                        }
                    }
                    continue;
                }
                work = std::move(this->works.front());
                this->works.pop_front();
            }
            try {
                work();
            } catch (const std::exception& exception) {
                std::cerr << "END Editor: " << exception.what() << '\n';
            }
        }
    }

    void CoreQueue::send(std::string command, Answer answer) {
        this->post([this, command = std::move(command), answer = std::move(answer)] {
            auto result = this->coreLibrary.send(command);
            if (result.empty() && command.starts_with("model.open\t")) {
                this->geometryRequested = true;
            }
            if (!result.empty()) {
                std::cerr << "END Editor: " << command.substr(0, command.find('\t')) << ": " << result << '\n';
            }
            this->tick(true);
            if (answer) {
                answer(std::move(result));
            }
        });
    }

    void CoreQueue::poll() {
        this->post([this] {
            if (!this->continuing) {
                this->tick(false);
            }
        });
    }

    void CoreQueue::startAgentTicks() {
        if (!this->background) {
            return;
        }
        this->post([this] {
            if (this->coreLibrary.agentPort() <= 0) {
                return;
            }
            std::cerr << "END Editor: agent server on http://127.0.0.1:" << this->coreLibrary.agentPort() << '\n';
            const std::lock_guard lock(this->mutex);
            this->agentTicks = true;
        });
    }

    void CoreQueue::drain() {
        this->post([this] {
            while (this->coreLibrary.pendingWork() > 0) {
                this->coreLibrary.update();
            }
            this->tick(true);
        });
    }

    void CoreQueue::tick(bool forceRead) {
        this->coreLibrary.update();
        const bool more = this->coreLibrary.pendingWork() > 0;
        const auto now = std::chrono::steady_clock::now();
        if (forceRead || !more || now - this->lastRead >= readInterval) {
            this->lastRead = now;
            StoreChanges storeChanges;
            try {
                storeChanges = this->read();
            } catch (const std::exception& exception) {
                // A read between the core's transactions or of a table it has not made yet: the next tick reads
                // again.
                std::cerr << "END Editor: store read: " << exception.what() << '\n';
            }
            if (!storeChanges.empty()) {
                this->publish(std::move(storeChanges));
            }
        }
        // Queued work goes on at once; commands sent meanwhile are queued between its updates.
        if (more && !this->continuing && this->background) {
            this->continuing = true;
            this->post([this] {
                this->continuing = false;
                this->tick(false);
            });
        }
    }

    StoreChanges CoreQueue::read() {
        StoreChanges storeChanges;
        auto fresh = this->storeReader.status();
        if (fresh) {
            const bool objectsChanged = !this->statusRow || fresh->objectsRevision != this->statusRow->objectsRevision;
            const bool swatchesChanged =
                !this->statusRow || fresh->textureSwatchRevision != this->statusRow->textureSwatchRevision;
            const bool revisionChanged = !this->statusRow || fresh->revision != this->statusRow->revision;
            const bool listChanged = !this->statusRow || fresh->mapListRevision != this->statusRow->mapListRevision;
            if (!revisionChanged && listChanged) {
                // Only the list changed (a map saved into the user Maps folder).
                storeChanges.maps = this->storeReader.maps();
            } else if (revisionChanged && (fresh->state == "ready" || fresh->state == "error")) {
                storeChanges.gameData = this->storeReader.gameData();
                storeChanges.objectsData = this->storeReader.objectsData();
                this->previewModel = PreviewModel{};
            }
            if (objectsChanged && !storeChanges.objectsData) {
                // Only the objects and the map's layer changed (a mapobj.* edit, a map opened or closed): the preview
                // stays.
                storeChanges.objectsData = this->storeReader.objectsData();
            }
            if (swatchesChanged && !storeChanges.gameData) {
                storeChanges.terrainTextures = this->storeReader.terrainTextures();
            }
            if (revisionChanged || listChanged || objectsChanged || swatchesChanged) {
                storeChanges.status = *fresh;
                this->statusRow = std::move(fresh);
            }
        }
        this->readMap(storeChanges);
        if (auto mapEditorRow = this->storeReader.mapEditor()) {
            if (mapEditorRow->revision != this->editorRevision || mapEditorRow->draftCount != this->draftCount) {
                this->editorRevision = mapEditorRow->revision;
                this->draftCount = mapEditorRow->draftCount;
                EditorChange editorChange;
                if (mapEditorRow->selectionRevision != this->selectionRevision) {
                    this->selectionRevision = mapEditorRow->selectionRevision;
                    editorChange.selection = this->storeReader.mapSelection();
                }
                editorChange.draft = this->storeReader.polygonDraft();
                editorChange.mapEditorRow = std::move(*mapEditorRow);
                storeChanges.editorChange = std::move(editorChange);
            }
        }
        if (auto playRow = this->storeReader.play()) {
            if (playRow->revision != this->playRevision) {
                this->playRevision = playRow->revision;
                storeChanges.playRow = std::move(playRow);
            }
        }
        this->readPreview(storeChanges);
        return storeChanges;
    }

    void CoreQueue::readPreview(StoreChanges& storeChanges) {
        auto header = this->storeReader.modelHeader();
        if (!header || header->revision == this->modelRevision) {
            return;
        }
        this->modelRevision = header->revision;
        PreviewChange previewChange;
        previewChange.name = header->name;
        previewChange.state = header->state;
        previewChange.message = header->message;
        if (header->state == "ready") {
            // Same model, new animation: the geometry stays. model.open brings new parts; model.animation a new pose.
            const bool geometryChanged = this->geometryRequested || this->previewModel.parts.empty();
            this->geometryRequested = false;
            this->previewModel = this->storeReader.previewModel(geometryChanged, this->previewModel);
            previewChange.previewModel = this->previewModel;
            if (geometryChanged) {
                previewChange.animations = this->storeReader.animationNames();
            }
        } else if (header->state == "error" || header->state == "idle") {
            this->previewModel = PreviewModel{};
            previewChange.previewModel = this->previewModel;
            previewChange.animations = std::vector<std::string>{};
        }
        storeChanges.previewChange = std::move(previewChange);
    }

    void CoreQueue::readMap(StoreChanges& storeChanges) {
        auto mapHeader = this->storeReader.mapHeader();
        if (!mapHeader) {
            return;
        }
        storeChanges.mapPath = mapHeader->path;
        const bool ready = mapHeader->state == "ready";
        if (mapHeader->revision != this->mapRevision) {
            this->mapRevision = mapHeader->revision;
            this->mapModelRevision = -1;
            this->lastMapTexture = 0;
            this->lastMapModel = 0;
            this->mapEditState = mapHeader->mapEditState;
            this->mapProgress = mapHeader->progress;
            this->mapProgressMessage = mapHeader->message;
            OpenedMap openedMap;
            openedMap.state = mapHeader->state;
            openedMap.message = mapHeader->message;
            openedMap.progress = mapHeader->progress;
            openedMap.modelCount = mapHeader->modelCount;
            openedMap.mapEditState = mapHeader->mapEditState;
            if (ready) {
                openedMap.mapScene = this->storeReader.mapScene();
                openedMap.warnings = this->storeReader.mapWarnings();
                openedMap.players = this->storeReader.mapPlayers();
                openedMap.scripts = this->storeReader.mapScripts();
                storeChanges.mapProperties = this->storeReader.mapProperties();
                storeChanges.polygonTriggerTerms = this->storeReader.polygonTriggerTerms();
                storeChanges.editorTerms = this->storeReader.editorTerms();
            }
            storeChanges.openedMap = std::move(openedMap);
        } else if (mapHeader->state == "loading" &&
                   (mapHeader->progress != this->mapProgress || mapHeader->message != this->mapProgressMessage)) {
            this->mapProgress = mapHeader->progress;
            this->mapProgressMessage = mapHeader->message;
            storeChanges.mapProgress = MapProgress{mapHeader->progress, mapHeader->message};
        }
        const auto& fresh = mapHeader->mapEditState;
        if (fresh != this->mapEditState) {
            if (ready && fresh.polygonRevision != this->mapEditState.polygonRevision) {
                storeChanges.polygonTriggersChange = PolygonTriggersChange{this->storeReader.mapPolygonTriggers(),
                                                                           this->storeReader.mapWater(),
                                                                           fresh.polygonRevision};
            }
            if (ready && (fresh.terrainRevision != this->mapEditState.terrainRevision ||
                          fresh.atlasRevision != this->mapEditState.atlasRevision)) {
                auto terrainChange = this->storeReader.terrainChange(this->mapEditState.terrainRevision);
                terrainChange.revision = fresh.terrainRevision;
                terrainChange.atlasRevision = fresh.atlasRevision;
                if (fresh.atlasRevision != this->mapEditState.atlasRevision) {
                    terrainChange.atlas = this->storeReader.terrainAtlas();
                }
                storeChanges.terrainChange = std::move(terrainChange);
            }
            if (ready && fresh.objectRevision != this->mapEditState.objectRevision) {
                storeChanges.mapObjectsChange = MapObjectsChange{this->storeReader.mapObjects(),
                                                                 this->storeReader.mapLinks(),
                                                                 fresh.objectRevision};
            }
            if (ready && fresh.propertiesRevision != this->mapEditState.propertiesRevision) {
                storeChanges.mapProperties = this->storeReader.mapProperties();
            }
            this->mapEditState = fresh;
            storeChanges.mapEditState = fresh;
        }
        const auto applySerial = this->storeReader.triggerApplySerial();
        if (fresh.triggerRevision != this->triggerRevision || applySerial != this->triggerApplySerial ||
            ready != this->triggersOfReadyMap) {
            this->triggerRevision = fresh.triggerRevision;
            this->triggerApplySerial = applySerial;
            this->triggersOfReadyMap = ready;
            storeChanges.mapTriggers = ready ? this->storeReader.mapTriggers() : MapTriggers{};
        }
        if (auto textureUsage = this->storeReader.textureUsage()) {
            if (textureUsage->revision != this->textureUsageRevision) {
                this->textureUsageRevision = textureUsage->revision;
                storeChanges.textureUsage = std::move(textureUsage);
                storeChanges.textureRefusals = this->storeReader.textureRefusals();
            }
        }
        if (ready && mapHeader->modelRevision != this->mapModelRevision) {
            this->mapModelRevision = mapHeader->modelRevision;
            MapModelsChange mapModelsChange;
            mapModelsChange.modelCount = mapHeader->modelCount;
            mapModelsChange.modelsLoaded = mapHeader->modelsLoaded;
            mapModelsChange.textures = this->storeReader.mapModelTextures(this->lastMapTexture);
            if (!mapModelsChange.textures.empty()) {
                this->lastMapTexture = mapModelsChange.textures.back().id;
            }
            mapModelsChange.models = this->storeReader.mapModels(this->lastMapModel);
            if (!mapModelsChange.models.empty()) {
                this->lastMapModel = mapModelsChange.models.back().mapModelRow.id;
            }
            storeChanges.mapModelsChange = std::move(mapModelsChange);
        }
    }
}
