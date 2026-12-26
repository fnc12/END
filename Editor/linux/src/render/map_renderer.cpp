#include "render/map_renderer.h"

#include "render/map_shaders.h"
#include "render/model_instance.h"

#include <memory>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace end_editor::client {

    namespace {
        constexpr GLsizei terrainStride = 56;
        constexpr GLsizei modelStride = 36;

        glm::vec4 playerColor(int color) {
            return {float((color >> 16) & 0xFF) / 255, float((color >> 8) & 0xFF) / 255, float(color & 0xFF) / 255, 1};
        }

        // Where the object stands: turned about z, then placed.
        glm::mat4 placement(const MapObjectRow& mapObjectRow) {
            const auto translation =
                glm::translate(glm::mat4(1), glm::vec3(mapObjectRow.x, mapObjectRow.y, mapObjectRow.z));
            return glm::rotate(translation, float(mapObjectRow.angle), glm::vec3(0, 0, 1));
        }

        // A model as drawn: its template's Scale about its origin, then turned and placed.
        glm::mat4 modelPlacement(const MapObjectRow& mapObjectRow) {
            const float scale = mapObjectRow.scale > 0 ? float(mapObjectRow.scale) : 1.0f;
            return glm::scale(placement(mapObjectRow), glm::vec3(scale));
        }

        void attribute(GLuint index, GLint size, GLsizei stride, std::size_t offset) {
            glEnableVertexAttribArray(index);
            glVertexAttribPointer(index, size, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(offset));
        }

        // The blend state of a part: 0 opaque and 1 alpha test write depth, the rest blend over it.
        void blend(int mode) {
            switch (mode) {
                case 2:
                    glEnable(GL_BLEND);
                    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                    break;
                case 3:
                    glEnable(GL_BLEND);
                    glBlendFunc(GL_ONE, GL_ONE);
                    break;
                case 4:
                    glEnable(GL_BLEND);
                    glBlendFunc(GL_ZERO, GL_SRC_COLOR);
                    break;
                default:
                    glDisable(GL_BLEND);
                    break;
            }
            glDepthMask(mode > 1 ? GL_FALSE : GL_TRUE);
        }
    }

    MapRenderer::MapRenderer(const MapScene& mapScene,
                             const std::vector<MapModel>& mapModels,
                             const std::map<std::string, MapModelTextureRow>& mapModelTextures) :
        mapScene(mapScene), mapModels(mapModels), mapModelTextures(mapModelTextures) {}

    void MapRenderer::realize() {
        this->terrainProgram = GlProgram(terrainVertexShader, terrainFragmentShader);
        this->impassableProgram = GlProgram(terrainVertexShader, impassableFragmentShader);
        this->modelProgram = GlProgram(modelVertexShader, modelFragmentShader);
        this->waterProgram = GlProgram(waterVertexShader, waterFragmentShader);
        this->lineProgram = GlProgram(lineVertexShader, lineFragmentShader);
        glGenVertexArrays(1, &this->terrainVertexArray);
        glGenVertexArrays(1, &this->modelVertexArray);
        glGenVertexArrays(1, &this->pointVertexArray);
        this->lineBuffer = GlBuffer(GL_ARRAY_BUFFER, nullptr, 4096 * sizeof(glm::vec3), GL_DYNAMIC_DRAW);
        // A small upright diamond, 12 units tall: the marker of an object without a (loaded) model.
        const std::array<glm::vec3, 6> points = {glm::vec3(0, 0, 12),
                                                 glm::vec3(4, 0, 6),
                                                 glm::vec3(0, 4, 6),
                                                 glm::vec3(-4, 0, 6),
                                                 glm::vec3(0, -4, 6),
                                                 glm::vec3(0, 0, 0)};
        const std::array<std::array<int, 3>, 8> faces = {std::array<int, 3>{0, 1, 2},
                                                         std::array<int, 3>{0, 2, 3},
                                                         std::array<int, 3>{0, 3, 4},
                                                         std::array<int, 3>{0, 4, 1},
                                                         std::array<int, 3>{5, 2, 1},
                                                         std::array<int, 3>{5, 3, 2},
                                                         std::array<int, 3>{5, 4, 3},
                                                         std::array<int, 3>{5, 1, 4}};
        std::vector<float> vertices;
        std::vector<std::uint32_t> indices;
        for (const auto& face: faces) {
            const auto normal = glm::normalize(glm::cross(points.at(face.at(1)) - points.at(face.at(0)),
                                                          points.at(face.at(2)) - points.at(face.at(0))));
            for (const int index: face) {
                const auto& point = points.at(index);
                vertices.insert(vertices.end(), {point.x, point.y, point.z, normal.x, normal.y, normal.z, 0, 0, 0});
                indices.push_back(std::uint32_t(indices.size()));
            }
        }
        this->markerMesh.emplace(vertices.data(),
                                 vertices.size() * sizeof(float),
                                 indices.data(),
                                 indices.size() * sizeof(std::uint32_t));
        this->realized = true;
        this->sceneKey.clear();
    }

    void MapRenderer::unrealize() {
        this->realized = false;
        this->uploadingKey.clear();
        this->modelJobRunning = false;
        this->terrainProgram = {};
        this->impassableProgram = {};
        this->modelProgram = {};
        this->waterProgram = {};
        this->lineProgram = {};
        this->lineBuffer = {};
        this->markerMesh.reset();
        this->atlas = {};
        this->waterTexture = {};
        this->terrain.clear();
        this->impassable.clear();
        this->water.clear();
        this->models.clear();
        this->modelTextures.clear();
        this->uploadedModels = 0;
        this->batches.clear();
        this->markerInstances = {};
        this->sceneKey.clear();
        glDeleteVertexArrays(1, &this->terrainVertexArray);
        glDeleteVertexArrays(1, &this->modelVertexArray);
        glDeleteVertexArrays(1, &this->pointVertexArray);
    }

    void MapRenderer::setOverlay(MapOverlay mapOverlay) {
        if (mapOverlay.selection != this->mapOverlay.selection || mapOverlay.gesture != this->mapOverlay.gesture ||
            mapOverlay.drag != this->mapOverlay.drag) {
            this->batchesDirty = true;
        }
        this->mapOverlay = std::move(mapOverlay);
        this->selectionSet =
            std::set<std::int64_t>(this->mapOverlay.selection.begin(), this->mapOverlay.selection.end());
    }

    const MapOverlay& MapRenderer::overlay() const {
        return this->mapOverlay;
    }

    const std::string& MapRenderer::shownSceneKey() const {
        return this->sceneKey;
    }

    long long MapRenderer::impassableIndices() const {
        long long count = 0;
        for (const auto& cells: this->impassable) {
            if (cells) {
                count += cells->indexCount;
            }
        }
        return count;
    }

    int MapRenderer::loadedModelCount() const {
        return int(this->modelBounds.size());
    }

    void MapRenderer::markDirty() {
        this->batchesDirty = true;
    }

    void MapRenderer::refreshBounds() {
        if (this->boundsKey != this->mapScene.key || this->boundedModels > this->mapModels.size()) {
            this->boundsKey = this->mapScene.key;
            this->modelBounds.clear();
            this->boundedModels = 0;
        }
        for (; this->boundedModels < this->mapModels.size(); ++this->boundedModels) {
            const auto& mapModel = this->mapModels.at(this->boundedModels);
            const auto& row = mapModel.mapModelRow;
            bool drawable = false;
            if (row.state == "ready") {
                for (const auto& part: mapModel.parts) {
                    if (isDrawableMesh(part.vertices, part.indices)) {
                        drawable = true;
                        break;
                    }
                }
            }
            this->modelBounds.insert_or_assign(row.id,
                                               ModelBounds{glm::vec3(row.minX, row.minY, row.minZ),
                                                           glm::vec3(row.maxX, row.maxY, row.maxZ),
                                                           drawable});
            this->batchesDirty = true;
        }
    }

    void MapRenderer::setUploader(GpuUploader* gpuUploader,
                                  std::function<void()> makeCurrent,
                                  std::function<void()> redraw) {
        this->uploader = gpuUploader;
        this->makeCurrent = std::move(makeCurrent);
        this->redraw = std::move(redraw);
    }

    void MapRenderer::install(UploadedScene uploadedScene) {
        if (this->makeCurrent) {
            this->makeCurrent();
        }
        this->uploadingKey.clear();
        if (uploadedScene.key != this->mapScene.key) {
            // Another map was opened meanwhile: this one's objects go (with the view's context current).
            if (this->redraw) {
                this->redraw();
            }
            return;
        }
        this->sceneKey = uploadedScene.key;
        this->atlas = std::move(uploadedScene.atlas);
        this->waterTexture = std::move(uploadedScene.waterTexture);
        this->shownAtlasRevision = uploadedScene.atlasRevision;
        this->terrain = std::move(uploadedScene.terrain);
        this->impassable = std::move(uploadedScene.impassable);
        this->shownTerrainRevisions = std::move(uploadedScene.terrainRevisions);
        this->water = std::move(uploadedScene.water);
        this->shownPolygonRevision = uploadedScene.polygonRevision;
        this->shownObjectsRevision = uploadedScene.objectsRevision;
        this->models.clear();
        this->modelTextures.clear();
        this->uploadedModels = 0;
        ++this->sceneUploads;
        this->markDirty();
        if (this->redraw) {
            this->redraw();
        }
    }

    void MapRenderer::installModels(const std::string& key, UploadedModels uploaded) {
        if (this->makeCurrent) {
            this->makeCurrent();
        }
        this->modelJobRunning = false;
        if (key == this->sceneKey) {
            for (auto& [name, texture]: uploaded.textures) {
                this->modelTextures.try_emplace(name, std::move(texture));
            }
            for (auto& [modelId, parts]: uploaded.models) {
                this->models.insert_or_assign(modelId, std::move(parts));
            }
            this->markDirty();
        }
        if (this->redraw) {
            this->redraw();
        }
    }

    void MapRenderer::synchronize() {
        this->refreshBounds();
        const auto& scene = this->mapScene;
        if (scene.key != this->sceneKey) {
            // Another map: everything of the last one goes; the new one's ground is made off the UI thread when the
            // view has an upload thread, and drawn once it is in.
            if (this->uploader == nullptr) {
                this->install(uploadScene(scene));
            } else {
                if (this->uploadingKey != scene.key) {
                    this->uploadingKey = scene.key;
                    this->sceneKey.clear();
                    this->atlas = {};
                    this->waterTexture = {};
                    this->terrain.clear();
                    this->impassable.clear();
                    this->water.clear();
                    this->models.clear();
                    this->modelTextures.clear();
                    auto copy = std::make_shared<MapScene>();
                    copy->key = scene.key;
                    copy->atlas = scene.atlas;
                    copy->waterTexture = scene.waterTexture;
                    copy->atlasRevision = scene.atlasRevision;
                    copy->terrain = scene.terrain;
                    copy->water = scene.water;
                    copy->polygonRevision = scene.polygonRevision;
                    copy->objectsRevision = scene.objectsRevision;
                    this->uploader->post([this, copy] {
                        auto uploaded = std::make_shared<UploadedScene>(uploadScene(*copy));
                        return std::function<void()>([this, uploaded] {
                            this->install(std::move(*uploaded));
                        });
                    });
                }
                return;
            }
        }
        if (scene.atlasRevision != this->shownAtlasRevision) {
            // The core made the terrain texture again (the map's texture classes changed).
            this->atlas = {};
            if (scene.atlas) {
                this->atlas =
                    GlTexture(scene.atlas->width, scene.atlas->height, scene.atlas->rgba, TextureSampling::atlas);
            }
            this->shownAtlasRevision = scene.atlasRevision;
            ++this->atlasUploads;
        }
        if (scene.terrain.size() == this->terrain.size()) {
            bool changed = false;
            for (std::size_t index = 0; index < scene.terrain.size(); ++index) {
                const auto& chunk = scene.terrain.at(index);
                if (chunk.revision == this->shownTerrainRevisions.at(index)) {
                    continue;
                }
                // The ground changed: only the chunks built again are uploaded again.
                changed = true;
                this->terrain.at(index).reset();
                if (isDrawableMesh(chunk.vertices, chunk.indices)) {
                    this->terrain.at(index).emplace(chunk.vertices, chunk.indices);
                }
                this->impassable.at(index).reset();
                if (isDrawableMesh(chunk.vertices, chunk.impassableIndices)) {
                    this->impassable.at(index).emplace(std::vector<char>{}, chunk.impassableIndices);
                }
                this->shownTerrainRevisions.at(index) = chunk.revision;
            }
            if (changed) {
                ++this->terrainUploads;
            }
        }
        if (scene.polygonRevision != this->shownPolygonRevision) {
            // A water area's points moved: its water follows.
            this->water.clear();
            for (const auto& area: scene.water) {
                if (isDrawableMesh(area.vertices, area.indices)) {
                    this->water.emplace_back(area.vertices, area.indices);
                }
            }
            this->shownPolygonRevision = scene.polygonRevision;
        }
        if (scene.objectsRevision != this->shownObjectsRevision) {
            this->shownObjectsRevision = scene.objectsRevision;
            this->markDirty();
        }
        this->uploadModels();
    }

    void MapRenderer::uploadModels() {
        if (this->uploadedModels >= this->mapModels.size() || this->modelJobRunning) {
            return;
        }
        auto batch =
            std::make_shared<std::vector<MapModel>>(this->mapModels.begin() + std::ptrdiff_t(this->uploadedModels),
                                                    this->mapModels.end());
        this->uploadedModels = this->mapModels.size();
        auto known = std::make_shared<std::map<std::string, GLuint>>();
        for (const auto& [name, texture]: this->modelTextures) {
            known->emplace(name, texture.name());
        }
        auto textures = std::make_shared<std::map<std::string, MapModelTextureRow>>();
        for (const auto& mapModel: *batch) {
            for (const auto& part: mapModel.parts) {
                if (part.texture.empty() || known->contains(part.texture) || textures->contains(part.texture)) {
                    continue;
                }
                if (const auto stored = this->mapModelTextures.find(part.texture);
                    stored != this->mapModelTextures.end()) {
                    textures->emplace(stored->first, stored->second);
                }
            }
        }
        if (this->uploader == nullptr) {
            this->installModels(this->sceneKey, client::uploadModels(*batch, *known, *textures));
            return;
        }
        // One batch at a time: the next one knows the textures this one makes.
        this->modelJobRunning = true;
        this->uploader->post([this, batch, known, textures, key = this->sceneKey] {
            auto uploaded = std::make_shared<UploadedModels>(client::uploadModels(*batch, *known, *textures));
            return std::function<void()>([this, uploaded, key] {
                this->installModels(key, std::move(*uploaded));
            });
        });
    }

    MapObjectRow MapRenderer::displayed(const MapObjectRow& mapObjectRow) const {
        if (this->mapOverlay.gesture != "move" || !this->selectionSet.contains(mapObjectRow.id)) {
            return mapObjectRow;
        }
        MapObjectRow moved = mapObjectRow;
        moved.x += this->mapOverlay.drag.x;
        moved.y += this->mapOverlay.drag.y;
        moved.z = this->mapScene.groundHeight(float(moved.x), float(moved.y)) + moved.height;
        return moved;
    }

    bool MapRenderer::drawsModel(const MapObjectRow& mapObjectRow) {
        if (mapObjectRow.kind != "model") {
            return false;
        }
        const auto found = this->modelBounds.find(mapObjectRow.modelId);
        return found != this->modelBounds.end() && found->second.drawable;
    }

    glm::vec4 MapRenderer::markerColor(const MapObjectRow& mapObjectRow) {
        if (mapObjectRow.kind == "waypoint") {
            return mapObjectRow.start > 0 ? playerColor(mapObjectRow.color) : glm::vec4(1, 0.85f, 0.2f, 1);
        }
        if (mapObjectRow.kind == "road") {
            return {0.55f, 0.55f, 0.55f, 1};
        }
        if (mapObjectRow.kind == "bridge") {
            return {0.65f, 0.45f, 0.3f, 1};
        }
        if (mapObjectRow.kind == "model") {
            // A model that loaded but cannot be drawn (the core could not read it): red.
            const auto found = this->modelBounds.find(mapObjectRow.modelId);
            const bool failed = found != this->modelBounds.end() && !found->second.drawable;
            return failed ? glm::vec4(0.95f, 0.3f, 0.3f, 1) : glm::vec4(0.85f, 0.85f, 0.85f, 1);
        }
        return {0.3f, 0.8f, 0.95f, 1};
    }

    void MapRenderer::rebuildBatches() {
        if (!this->batchesDirty && this->batchedModels == this->showModels &&
            this->batchedMarkers == this->showMarkers) {
            return;
        }
        this->batchesDirty = false;
        this->batchedModels = this->showModels;
        this->batchedMarkers = this->showMarkers;
        std::map<std::int64_t, std::vector<ModelInstance>> byModel;
        std::vector<ModelInstance> markers;
        for (const auto& stored: this->mapScene.objects) {
            if (stored.hidden) {
                continue;  // the side filter's (view.side)
            }
            const auto item = this->displayed(stored);
            if (this->drawsModel(item) && this->models.contains(item.modelId)) {
                if (!this->showModels) {
                    continue;
                }
                byModel[item.modelId].push_back(ModelInstance{modelPlacement(item),
                                                              playerColor(item.color),
                                                              glm::vec4(item.tintR, item.tintG, item.tintB, 1)});
            } else if (this->showMarkers || (item.kind == "model" && this->showModels)) {
                markers.push_back(ModelInstance{placement(item), this->markerColor(item), glm::vec4(1)});
            }
        }
        this->batches.clear();
        for (const auto& [modelId, instances]: byModel) {
            this->batches.push_back(
                ModelBatch{modelId,
                           GlBuffer(GL_ARRAY_BUFFER, instances.data(), instances.size() * sizeof(ModelInstance)),
                           GLsizei(instances.size())});
        }
        this->markerCount = GLsizei(markers.size());
        this->markerInstances = {};
        if (!markers.empty()) {
            this->markerInstances = GlBuffer(GL_ARRAY_BUFFER, markers.data(), markers.size() * sizeof(ModelInstance));
        }
    }

    std::pair<glm::vec3, glm::vec3> MapRenderer::localBounds(const MapObjectRow& mapObjectRow) {
        if (this->drawsModel(mapObjectRow)) {
            const auto& bounds = this->modelBounds.at(mapObjectRow.modelId);
            // Thin models (signs, fences) stay clickable.
            const float scale = mapObjectRow.scale > 0 ? float(mapObjectRow.scale) : 1.0f;
            const auto low = bounds.low * scale;
            const auto high = bounds.high * scale;
            const auto pad = glm::max(glm::vec3(2) - (high - low) / 2.0f, glm::vec3(0));
            return {low - pad, high + pad};
        }
        return {glm::vec3(-5, -5, 0), glm::vec3(5, 5, 13)};
    }

    bool MapRenderer::isShown(const MapObjectRow& mapObjectRow) {
        if (mapObjectRow.hidden) {
            return false;
        }
        if (this->drawsModel(mapObjectRow)) {
            return this->showModels;
        }
        return this->showMarkers || (mapObjectRow.kind == "model" && this->showModels);
    }

    std::optional<float> MapRenderer::hitDistance(const MapObjectRow& mapObjectRow,
                                                  const std::pair<glm::vec3, glm::vec3>& ray) {
        const auto [low, high] = this->localBounds(mapObjectRow);
        const float cosine = std::cos(-float(mapObjectRow.angle));
        const float sine = std::sin(-float(mapObjectRow.angle));
        const auto local = [&](glm::vec3 vector) {
            return glm::vec3(cosine * vector.x - sine * vector.y, sine * vector.x + cosine * vector.y, vector.z);
        };
        const auto origin = local(ray.first - glm::vec3(mapObjectRow.x, mapObjectRow.y, mapObjectRow.z));
        const auto direction = local(ray.second);
        float nearest = 0;
        float farthest = std::numeric_limits<float>::max();
        for (int axis = 0; axis < 3; ++axis) {
            const float start = origin[axis];
            const float step = direction[axis];
            if (std::abs(step) < 1e-6f) {
                if (start < low[axis] || start > high[axis]) {
                    return std::nullopt;
                }
                continue;
            }
            float entry = (low[axis] - start) / step;
            float exit = (high[axis] - start) / step;
            if (entry > exit) {
                std::swap(entry, exit);
            }
            nearest = std::max(nearest, entry);
            farthest = std::min(farthest, exit);
            if (nearest > farthest) {
                return std::nullopt;
            }
        }
        return nearest;
    }

    std::vector<std::int64_t> MapRenderer::hits(glm::vec2 point, glm::vec2 size) {
        this->refreshBounds();
        const auto ray = this->mapCamera.ray(point, size);
        std::vector<std::pair<float, std::int64_t>> found;
        for (const auto& stored: this->mapScene.objects) {
            if (!this->isShown(stored)) {
                continue;
            }
            if (const auto distance = this->hitDistance(this->displayed(stored), ray)) {
                found.emplace_back(*distance, stored.id);
            }
        }
        std::stable_sort(found.begin(), found.end(), [](const auto& left, const auto& right) {
            return left.first < right.first;
        });
        std::vector<std::int64_t> ids;
        ids.reserve(found.size());
        for (const auto& [distance, id]: found) {
            ids.push_back(id);
        }
        return ids;
    }

    std::vector<std::int64_t> MapRenderer::objectsIn(glm::vec2 corner, glm::vec2 otherCorner, glm::vec2 size) {
        this->refreshBounds();
        const auto low = glm::min(corner, otherCorner);
        const auto high = glm::max(corner, otherCorner);
        std::vector<std::int64_t> ids;
        for (const auto& stored: this->mapScene.objects) {
            if (!this->isShown(stored)) {
                continue;
            }
            const auto item = this->displayed(stored);
            const auto [boundsLow, boundsHigh] = this->localBounds(item);
            const auto middle = glm::vec3(item.x, item.y, item.z + (boundsLow.z + boundsHigh.z) / 2);
            const auto point = this->mapCamera.viewPoint(middle, size);
            if (point && point->x >= low.x && point->x <= high.x && point->y >= low.y && point->y <= high.y) {
                ids.push_back(stored.id);
            }
        }
        return ids;
    }

    std::vector<StartLabel> MapRenderer::placeStartLabels(glm::vec2 size) {
        std::vector<std::pair<float, StartLabel>> placed;
        const auto eye = this->mapCamera.eye();
        for (const auto& stored: this->mapScene.objects) {
            if (stored.start <= 0 || stored.hidden) {
                continue;
            }
            const auto item = this->displayed(stored);
            const glm::vec3 top{item.x, item.y, item.z + 13};
            const auto point = this->mapCamera.viewPoint(top, size);
            if (!point) {
                continue;
            }
            placed.emplace_back(glm::distance(eye, top),
                                StartLabel{item.start, item.id, item.color, glm::round(*point)});
        }
        std::stable_sort(placed.begin(), placed.end(), [](const auto& left, const auto& right) {
            return left.first > right.first;
        });
        std::vector<StartLabel> labels;
        for (auto& [depth, label]: placed) {
            labels.push_back(label);
        }
        return labels;
    }

    std::vector<glm::vec3> MapRenderer::displayedPoints(const MapPolygonTrigger& mapPolygonTrigger) const {
        std::vector<glm::vec3> points;
        points.reserve(mapPolygonTrigger.points.size());
        for (const auto& point: mapPolygonTrigger.points) {
            points.emplace_back(point.x, point.y, point.z);
        }
        const auto& overlay = this->mapOverlay;
        if (overlay.selectedPolygon != mapPolygonTrigger.mapPolygonRow.triggerId ||
            !overlay.gesture.starts_with("polygon_")) {
            return points;
        }
        const bool waterArea = mapPolygonTrigger.mapPolygonRow.water;
        const auto onGround = [&](glm::vec2 position, float old) {
            return glm::vec3(position, waterArea ? old : this->mapScene.groundHeight(position.x, position.y));
        };
        const int point = overlay.selectedPoint;
        if (overlay.gesture == "polygon_point" && point >= 0 && point < int(points.size())) {
            auto& moved = points.at(std::size_t(point));
            moved = onGround(glm::vec2(moved) + overlay.drag, moved.z);
        } else if (overlay.gesture == "polygon_insert" && point >= 0 && point <= int(points.size())) {
            points.insert(points.begin() + point,
                          onGround(overlay.polygonPress + overlay.drag, points.empty() ? 0 : points.front().z));
        } else if (overlay.gesture == "polygon_move") {
            for (auto& moved: points) {
                moved.x += overlay.drag.x;
                moved.y += overlay.drag.y;
            }
        }
        return points;
    }

    std::vector<PolygonLabel> MapRenderer::placePolygonLabels(glm::vec2 size) {
        std::vector<std::pair<float, PolygonLabel>> placed;
        const auto eye = this->mapCamera.eye();
        const auto& overlay = this->mapOverlay;
        for (const auto& polygonTrigger: this->mapScene.polygonTriggers) {
            const auto& row = polygonTrigger.mapPolygonRow;
            const bool selected = overlay.selectedPolygon == row.triggerId;
            if (!(overlay.polygonsVisible || selected || (overlay.waterVisible && row.water)) ||
                polygonTrigger.points.size() < 2) {
                continue;
            }
            const auto center = polygonTrigger.center();
            const glm::vec3 anchor{center.at(0),
                                   center.at(1),
                                   this->mapScene.groundHeight(center.at(0), center.at(1)) + 4};
            const auto point = this->mapCamera.viewPoint(anchor, size);
            if (!point) {
                continue;
            }
            std::string text = row.name;
            if (row.kind == "water") {
                text += " (water)";
            } else if (row.kind == "river") {
                text += " (river)";
            }
            int color = 0xFFC740;
            if (row.changed) {
                color = 0x9E52F2;
            } else if (row.kind != "area") {
                color = 0x59B3FF;
            }
            placed.emplace_back(glm::distance(eye, anchor),
                                PolygonLabel{row.triggerId, std::move(text), color, glm::round(*point)});
        }
        std::stable_sort(placed.begin(), placed.end(), [](const auto& left, const auto& right) {
            return left.first > right.first;
        });
        std::vector<PolygonLabel> labels;
        for (auto& [depth, label]: placed) {
            labels.push_back(std::move(label));
        }
        return labels;
    }

    void MapRenderer::lines(const std::vector<glm::vec3>& points, glm::vec4 color, GLenum mode) {
        if (points.empty()) {
            return;
        }
        this->lineBuffer.write(points.data(), points.size() * sizeof(glm::vec3));
        glBindVertexArray(this->pointVertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, this->lineBuffer.name());
        attribute(0, 3, sizeof(glm::vec3), 0);
        this->lineProgram.set("baseColor", color);
        glDrawArrays(mode, 0, GLsizei(points.size()));
    }

    void MapRenderer::render(int width, int height) {
        glViewport(0, 0, width, height);
        glClearColor(0.12f, 0.13f, 0.15f, 1);
        glClearDepth(1);
        glDepthMask(GL_TRUE);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        // The view is opaque: GTK composites the GL area with its alpha, so a see-through part (alpha test, water)
        // must not leave its own alpha in the framebuffer, or the window's background would show through it.
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
        if (!this->realized) {
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            return;
        }
        this->synchronize();
        this->impassableIndicesDrawn = 0;
        if (this->terrain.empty() || !this->atlas.valid()) {
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            return;
        }
        this->rebuildBatches();
        this->viewProjection = this->mapCamera.viewProjection(float(width) / float(std::max(height, 1)));
        glDisable(GL_CULL_FACE);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        this->drawTerrain(this->viewProjection);
        // Models: solid parts, then markers; see-through parts after the water.
        this->drawModelParts(true);
        if (this->markerCount > 0 && this->markerMesh) {
            blend(0);
            this->modelProgram.use();
            this->modelProgram.set("flags", glm::ivec4(0, 0, 1, 2));
            this->modelProgram.set("baseColor", glm::vec4(1));
            glBindVertexArray(this->modelVertexArray);
            glBindBuffer(GL_ARRAY_BUFFER, this->markerMesh->vertices.name());
            attribute(0, 3, modelStride, 0);
            attribute(1, 3, modelStride, 12);
            attribute(2, 2, modelStride, 24);
            glBindBuffer(GL_ARRAY_BUFFER, this->markerInstances.name());
            for (GLuint column = 0; column < 6; ++column) {
                attribute(3 + column, 4, sizeof(ModelInstance), column * sizeof(glm::vec4));
                glVertexAttribDivisor(3 + column, 1);
            }
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, this->markerMesh->indices.name());
            glDrawElementsInstanced(GL_TRIANGLES,
                                    this->markerMesh->indexCount,
                                    GL_UNSIGNED_INT,
                                    nullptr,
                                    this->markerCount);
        }
        // Water: flat see-through surfaces.
        if (this->showWater && !this->water.empty()) {
            const auto& lighting = this->mapScene.lighting;
            const auto color = [&lighting](std::size_t at) {
                if (lighting.size() < 18) {
                    return glm::vec4(0.5f, 0.5f, 0.5f, 1);
                }
                return glm::vec4(lighting.at(at), lighting.at(at + 1), lighting.at(at + 2), 1);
            };
            this->waterProgram.use();
            this->waterProgram.set("viewProjection", this->viewProjection);
            this->waterProgram.set("repeatSize", std::max(this->mapScene.waterRepeat, 1.0f) * 10);
            this->waterProgram.set("flags", glm::ivec4(this->waterTexture.valid() ? 1 : 0, 0, 0, 0));
            const auto& waterColor = this->mapScene.waterColor;
            this->waterProgram.set("water",
                                   glm::vec4(waterColor.at(0), waterColor.at(1), waterColor.at(2), waterColor.at(3)));
            this->waterProgram.set("terrainAmbient", color(0));
            this->waterProgram.set("terrainDiffuse", color(3));
            this->waterProgram.set("colorTexture", 0);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, this->waterTexture.name());
            blend(2);
            glBindVertexArray(this->pointVertexArray);
            for (const auto& area: this->water) {
                glBindBuffer(GL_ARRAY_BUFFER, area.vertices.name());
                attribute(0, 3, 12, 0);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, area.indices.name());
                glDrawElements(GL_TRIANGLES, area.indexCount, GL_UNSIGNED_INT, nullptr);
            }
        }
        this->drawModelParts(false);
        // Links, the selection's boxes, the points waiting for input, the tools: over everything.
        blend(0);
        glDisable(GL_DEPTH_TEST);
        this->lineProgram.use();
        this->lineProgram.set("viewProjection", this->viewProjection);
        this->drawLinks();
        this->drawSelectionAndPoints();
        this->drawToolFeedback();
        this->drawPolygonTriggers();
        glEnable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glBindVertexArray(0);
    }

    void MapRenderer::drawTerrain(const glm::mat4& viewProjection) {
        const auto& lighting = this->mapScene.lighting;
        const auto color = [&lighting](std::size_t at) {
            if (lighting.size() < 18) {
                return glm::vec4(0.5f, 0.5f, 0.5f, 1);
            }
            return glm::vec4(lighting.at(at), lighting.at(at + 1), lighting.at(at + 2), 1);
        };
        // The map stores where the light shines to; shading needs the way to the light.
        const auto toLight = [&lighting](std::size_t at) {
            if (lighting.size() < 18) {
                return glm::vec4(0, 0, 1, 0);
            }
            const glm::vec3 direction{lighting.at(at), lighting.at(at + 1), lighting.at(at + 2)};
            const float length = glm::length(direction);
            return length > 0 ? glm::vec4(-direction / length, 0) : glm::vec4(0, 0, 1, 0);
        };
        const auto& playable = this->mapScene.playable;
        blend(0);
        this->terrainProgram.use();
        this->terrainProgram.set("viewProjection", viewProjection);
        this->terrainProgram.set("terrainToLight", toLight(6));
        this->terrainProgram.set("terrainAmbient", color(0));
        this->terrainProgram.set("terrainDiffuse", color(3));
        this->terrainProgram.set("playable", glm::vec4(playable.at(0), playable.at(1), playable.at(2), playable.at(3)));
        this->terrainProgram.set("colorTexture", 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, this->atlas.name());
        glBindVertexArray(this->terrainVertexArray);
        const auto bindChunk = [](const GpuMesh& chunk) {
            glBindBuffer(GL_ARRAY_BUFFER, chunk.vertices.name());
            attribute(0, 3, terrainStride, 0);
            attribute(1, 3, terrainStride, 12);
            attribute(2, 2, terrainStride, 24);
            attribute(3, 2, terrainStride, 32);
            attribute(4, 2, terrainStride, 40);
            attribute(5, 2, terrainStride, 48);
        };
        for (const auto& chunk: this->terrain) {
            if (!chunk) {
                continue;
            }
            bindChunk(*chunk);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, chunk->indices.name());
            glDrawElements(GL_TRIANGLES, chunk->indexCount, GL_UNSIGNED_INT, nullptr);
        }
        // The passability overlay (the stored bits, what the game's pathfinder reads): the impassable cells in
        // translucent red over the ground, while the Passability brush is the tool or the overlay is switched on.
        if (this->mapOverlay.passability) {
            this->impassableProgram.use();
            this->impassableProgram.set("viewProjection", viewProjection);
            blend(2);
            glDepthFunc(GL_LEQUAL);
            for (std::size_t index = 0; index < std::min(this->terrain.size(), this->impassable.size()); ++index) {
                const auto& chunk = this->terrain.at(index);
                const auto& cells = this->impassable.at(index);
                if (!chunk || !cells) {
                    continue;
                }
                bindChunk(*chunk);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, cells->indices.name());
                glDrawElements(GL_TRIANGLES, cells->indexCount, GL_UNSIGNED_INT, nullptr);
                this->impassableIndicesDrawn += cells->indexCount;
            }
            glDepthFunc(GL_LESS);
            blend(0);
        }
    }

    void MapRenderer::drawModelParts(bool solid) {
        const auto& lighting = this->mapScene.lighting;
        const auto color = [&lighting](std::size_t at) {
            if (lighting.size() < 18) {
                return glm::vec4(0.5f, 0.5f, 0.5f, 1);
            }
            return glm::vec4(lighting.at(at), lighting.at(at + 1), lighting.at(at + 2), 1);
        };
        const auto toLight = [&lighting](std::size_t at) {
            if (lighting.size() < 18) {
                return glm::vec4(0, 0, 1, 0);
            }
            const glm::vec3 direction{lighting.at(at), lighting.at(at + 1), lighting.at(at + 2)};
            const float length = glm::length(direction);
            return length > 0 ? glm::vec4(-direction / length, 0) : glm::vec4(0, 0, 1, 0);
        };
        this->modelProgram.use();
        this->modelProgram.set("viewProjection", this->viewProjection);
        this->modelProgram.set("objectToLight", toLight(15));
        this->modelProgram.set("objectAmbient", color(9));
        this->modelProgram.set("objectDiffuse", color(12));
        this->modelProgram.set("colorTexture", 0);
        glActiveTexture(GL_TEXTURE0);
        glBindVertexArray(this->modelVertexArray);
        for (const auto& batch: this->batches) {
            const auto found = this->models.find(batch.modelId);
            if (found == this->models.end()) {
                continue;
            }
            for (const auto& part: found->second) {
                if ((part.blend <= 1) != solid) {
                    continue;
                }
                blend(part.blend);
                this->modelProgram.set("flags",
                                       glm::ivec4(part.texture == 0 ? 0 : 1,
                                                  part.blend == 1 || part.blend == 2 ? 1 : 0,
                                                  part.blend <= 2 ? 1 : 0,
                                                  part.houseColor));
                this->modelProgram.set("baseColor", glm::vec4(0.62f, 0.64f, 0.66f, 1));
                glBindTexture(GL_TEXTURE_2D, part.texture);
                glBindBuffer(GL_ARRAY_BUFFER, part.gpuMesh.vertices.name());
                attribute(0, 3, modelStride, 0);
                attribute(1, 3, modelStride, 12);
                attribute(2, 2, modelStride, 24);
                glBindBuffer(GL_ARRAY_BUFFER, batch.instances.name());
                for (GLuint column = 0; column < 6; ++column) {
                    attribute(3 + column, 4, sizeof(ModelInstance), column * sizeof(glm::vec4));
                    glVertexAttribDivisor(3 + column, 1);
                }
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, part.gpuMesh.indices.name());
                glDrawElementsInstanced(GL_TRIANGLES, part.gpuMesh.indexCount, GL_UNSIGNED_INT, nullptr, batch.count);
            }
        }
        blend(0);
    }

    void MapRenderer::drawLinks() {
        if (!this->showMarkers || this->mapScene.links.empty()) {
            return;
        }
        std::map<std::int64_t, const MapObjectRow*> byId;
        for (const auto& object: this->mapScene.objects) {
            if (!object.hidden) {
                byId.emplace(object.id, &object);
            }
        }
        std::map<std::string, std::vector<glm::vec3>> byKind;
        for (const auto& link: this->mapScene.links) {
            const auto from = byId.find(link.fromId);
            const auto to = byId.find(link.toId);
            if (from == byId.end() || to == byId.end()) {
                continue;
            }
            const auto first = this->displayed(*from->second);
            const auto second = this->displayed(*to->second);
            auto& points = byKind[link.kind];
            points.emplace_back(first.x, first.y, first.z + 3);
            points.emplace_back(second.x, second.y, second.z + 3);
        }
        this->lines(byKind["waypoint"], glm::vec4(1, 0.85f, 0.2f, 1));
        this->lines(byKind["road"], glm::vec4(0.8f, 0.8f, 0.8f, 1));
        this->lines(byKind["bridge"], glm::vec4(0.75f, 0.5f, 0.3f, 1));
    }

    void MapRenderer::drawSelectionAndPoints() {
        std::vector<glm::vec3> boxes;
        constexpr std::array<int, 24> edges = {0, 1, 1, 3, 3, 2, 2, 0, 4, 5, 5, 7, 7, 6, 6, 4, 0, 4, 1, 5, 2, 6, 3, 7};
        for (const auto id: this->mapOverlay.selection) {
            const auto stored =
                std::find_if(this->mapScene.objects.begin(), this->mapScene.objects.end(), [id](const auto& object) {
                    return object.id == id;
                });
            if (stored == this->mapScene.objects.end()) {
                continue;
            }
            const auto item = this->displayed(*stored);
            const auto [low, high] = this->localBounds(item);
            const auto transform = placement(item);
            std::array<glm::vec3, 8> corners{};
            for (int corner = 0; corner < 8; ++corner) {
                const glm::vec3 local{(corner & 1) == 0 ? low.x : high.x,
                                      (corner & 2) == 0 ? low.y : high.y,
                                      (corner & 4) == 0 ? low.z : high.z};
                corners.at(std::size_t(corner)) = glm::vec3(transform * glm::vec4(local, 1));
            }
            for (const int edge: edges) {
                boxes.push_back(corners.at(std::size_t(edge)));
            }
        }
        this->lines(boxes, glm::vec4(1, 0.9f, 0.2f, 1));
        // A road's first point and a right click waiting for an object: a post with a cross.
        std::vector<glm::vec3> posts;
        for (const auto& point: {this->mapOverlay.roadStart, this->mapOverlay.pending}) {
            if (!point) {
                continue;
            }
            const glm::vec3 ground{point->x, point->y, this->mapScene.groundHeight(point->x, point->y)};
            posts.insert(posts.end(),
                         {ground,
                          ground + glm::vec3(0, 0, 20),
                          ground + glm::vec3(-6, 0, 1),
                          ground + glm::vec3(6, 0, 1),
                          ground + glm::vec3(0, -6, 1),
                          ground + glm::vec3(0, 6, 1)});
        }
        this->lines(posts, glm::vec4(0.3f, 1, 0.5f, 1));
    }

    void MapRenderer::drawToolFeedback() {
        const auto onGround = [this](glm::vec2 position) {
            return glm::vec3(position, this->mapScene.groundHeight(position.x, position.y) + 1);
        };
        const auto outline = [&onGround](const std::vector<glm::vec2>& corners) {
            std::vector<glm::vec3> points;
            for (std::size_t index = 0; index < corners.size(); ++index) {
                points.push_back(onGround(corners.at(index)));
                points.push_back(onGround(corners.at((index + 1) % corners.size())));
            }
            return points;
        };
        if (const auto& brush = this->mapOverlay.brush) {
            const std::array<std::pair<float, glm::vec4>, 2> rings = {
                std::pair<float, glm::vec4>{brush->radius, glm::vec4(1, 0.85f, 0.2f, 1)},
                std::pair<float, glm::vec4>{brush->radius + brush->feather, glm::vec4(1, 0.85f, 0.2f, 0.45f)}};
            for (const auto& [radius, color]: rings) {
                if (radius <= 0 || (color.a < 1 && brush->feather <= 0)) {
                    continue;
                }
                std::vector<glm::vec2> corners;
                if (brush->square) {
                    for (const auto corner: {glm::vec2(-1, -1), glm::vec2(1, -1), glm::vec2(1, 1), glm::vec2(-1, 1)}) {
                        corners.push_back(brush->center + corner * radius);
                    }
                } else {
                    for (int index = 0; index < 48; ++index) {
                        const float angle = float(index) / 48 * 2 * glm::pi<float>();
                        corners.push_back(brush->center + glm::vec2(std::cos(angle), std::sin(angle)) * radius);
                    }
                }
                if (color.a < 1) {
                    glEnable(GL_BLEND);
                    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                }
                this->lines(outline(corners), color);
                glDisable(GL_BLEND);
            }
        }
        if (const auto& ramp = this->mapOverlay.ramp; ramp && glm::distance(ramp->from, ramp->to) > 0.5f) {
            const auto along = glm::normalize(ramp->to - ramp->from);
            const auto across = glm::vec2(-along.y, along.x) * ramp->width / 2.0f;
            const glm::vec4 color{0.3f, 0.9f, 1, 1};
            this->lines(outline({ramp->from - across, ramp->to - across, ramp->to + across, ramp->from + across}),
                        color);
            this->lines({onGround(ramp->from), onGround(ramp->to)}, color);
        }
    }

    void MapRenderer::drawPolygonTriggers() {
        const auto& overlay = this->mapOverlay;
        const glm::vec3 lift{0, 0, 1.5f};
        const bool dragging = overlay.gesture.starts_with("polygon_");
        for (const auto& polygonTrigger: this->mapScene.polygonTriggers) {
            const auto& row = polygonTrigger.mapPolygonRow;
            const bool selected = overlay.selectedPolygon == row.triggerId;
            if (!(overlay.polygonsVisible || selected || (overlay.waterVisible && row.water)) ||
                polygonTrigger.points.size() < 2) {
                continue;
            }
            const auto points = this->displayedPoints(polygonTrigger);
            const bool waterArea = row.kind != "area";
            glm::vec4 baseColor{1, 0.78f, 0.25f, 1};
            if (row.changed) {
                baseColor = {0.62f, 0.32f, 0.95f, 1};
            } else if (waterArea) {
                baseColor = {0.35f, 0.7f, 1, 1};
            }
            if (!waterArea && points.size() >= 3) {
                // The core's triangles while the points are as stored; a dragged one as a fan.
                std::vector<glm::vec3> triangles;
                if (!(selected && dragging)) {
                    const auto count = row.indices.size() / sizeof(std::uint32_t);
                    for (std::size_t at = 0; at < count; ++at) {
                        std::uint32_t index = 0;
                        std::memcpy(&index, row.indices.data() + at * sizeof(std::uint32_t), sizeof(index));
                        if (index < points.size()) {
                            triangles.push_back(points.at(index) + lift);
                        }
                    }
                } else {
                    for (std::size_t index = 1; index + 1 < points.size(); ++index) {
                        triangles.insert(triangles.end(),
                                         {points.front() + lift, points.at(index) + lift, points.at(index + 1) + lift});
                    }
                }
                glEnable(GL_BLEND);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                this->lines(triangles, glm::vec4(glm::vec3(baseColor), selected ? 0.32f : 0.18f), GL_TRIANGLES);
                glDisable(GL_BLEND);
            }
            std::vector<glm::vec3> outline;
            for (std::size_t index = 0; index < points.size(); ++index) {
                outline.push_back(points.at(index) + lift);
                outline.push_back(points.at((index + 1) % points.size()) + lift);
            }
            this->lines(outline, selected ? glm::vec4(1) : baseColor);
            if (selected) {
                // Handles: a small cross on each point, the selected point's taller.
                std::vector<glm::vec3> handles;
                for (std::size_t index = 0; index < points.size(); ++index) {
                    const bool chosen = int(index) == overlay.selectedPoint;
                    const float handle = chosen ? 7.0f : 4.0f;
                    const auto point = points.at(index) + lift;
                    handles.insert(handles.end(),
                                   {point + glm::vec3(-handle, 0, 0),
                                    point + glm::vec3(handle, 0, 0),
                                    point + glm::vec3(0, -handle, 0),
                                    point + glm::vec3(0, handle, 0),
                                    point,
                                    point + glm::vec3(0, 0, chosen ? 16 : 8)});
                }
                this->lines(handles, glm::vec4(1, 0.9f, 0.2f, 1));
            }
        }
        // The polygon tool's points so far, joined, the first one marked.
        if (!overlay.draft.empty()) {
            std::vector<glm::vec3> draft;
            for (const auto& point: overlay.draft) {
                draft.push_back(glm::vec3(point, this->mapScene.groundHeight(point.x, point.y)) + lift);
            }
            std::vector<glm::vec3> path;
            for (std::size_t index = 0; index + 1 < draft.size(); ++index) {
                path.push_back(draft.at(index));
                path.push_back(draft.at(index + 1));
            }
            path.insert(path.end(),
                        {draft.front(),
                         draft.front() + glm::vec3(0, 0, 14),
                         draft.front() + glm::vec3(-5, 0, 0),
                         draft.front() + glm::vec3(5, 0, 0)});
            this->lines(path, glm::vec4(0.3f, 1, 0.5f, 1));
        }
    }
}
