#pragma once

#include "model/map_model.h"
#include "model/map_scene.h"
#include "render/gl_buffer.h"
#include "render/gl_program.h"
#include "render/gl_texture.h"
#include "render/gpu_mesh.h"
#include "render/gpu_part.h"
#include "render/gpu_uploader.h"
#include "render/uploaded_models.h"
#include "render/uploaded_scene.h"
#include "render/map_camera.h"
#include "render/map_overlay.h"
#include "render/model_batch.h"
#include "render/model_bounds.h"
#include "render/polygon_label.h"
#include "render/start_label.h"
#include "storage.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace end_editor::client {

    // Draws the open map from the core's map_* tables with OpenGL 3.3: terrain, its passability overlay, water,
    // models (instanced), markers, links, selection boxes, the points waiting for input, the tools' brush and the
    // polygon triggers. It reads the editor model's scene and models when it draws, uploading only what changed
    // (another map, chunks built again, a new terrain texture, more models). The labels and the rubber band are the
    // view's (drawn with Cairo over it). Its GL work runs with the view's context current.
    class MapRenderer {
      public:
        MapCamera mapCamera;
        bool showModels = true;
        bool showMarkers = true;
        bool showWater = true;

        MapRenderer(const MapScene& mapScene,
                    const std::vector<MapModel>& mapModels,
                    const std::map<std::string, MapModelTextureRow>& mapModelTextures);

        // Makes the programs (the context is current).
        void realize();

        // The view's upload thread (nothing: uploads on the view's thread), how to make the view's context current and
        // how to have it drawn again when an upload is in.
        void setUploader(GpuUploader* gpuUploader, std::function<void()> makeCurrent, std::function<void()> redraw);

        // Drops every GL object (the context is current).
        void unrealize();

        void setOverlay(MapOverlay mapOverlay);

        const MapOverlay& overlay() const;

        // Draws the current view into the bound framebuffer, `width` x `height` pixels.
        void render(int width, int height);

        // The objects under a point of the view, nearest to the camera first.
        std::vector<std::int64_t> hits(glm::vec2 point, glm::vec2 size);

        // Shown objects whose middle is inside a rectangle of the view.
        std::vector<std::int64_t> objectsIn(glm::vec2 corner, glm::vec2 otherCorner, glm::vec2 size);

        // Where each start waypoint's label goes, farther ones first.
        std::vector<StartLabel> placeStartLabels(glm::vec2 size);

        // Where each shown polygon trigger's name goes, farther ones first.
        std::vector<PolygonLabel> placePolygonLabels(glm::vec2 size);

        // The object as drawn: a selected object being dragged shows where it goes.
        MapObjectRow displayed(const MapObjectRow& mapObjectRow) const;

        // Whether the object is drawn with its model (else as a marker).
        bool drawsModel(const MapObjectRow& mapObjectRow);

        // The scene the GPU has (another key: a new map was uploaded).
        const std::string& shownSceneKey() const;

        // For the checks: how many times the view took a changed ground or terrain texture, the passability overlay's
        // indices drawn in the last frame and uploaded for the shown map.
        int terrainUploads = 0;
        // How many maps were uploaded whole (on the upload thread when there is one).
        int sceneUploads = 0;
        int atlasUploads = 0;
        long long impassableIndicesDrawn = 0;

        long long impassableIndices() const;

        int loadedModelCount() const;

      private:
        void synchronize();

        void refreshBounds();

        void uploadModels();

        void install(UploadedScene uploadedScene);

        void installModels(const std::string& key, UploadedModels uploaded);

        void rebuildBatches();

        void markDirty();

        glm::vec4 markerColor(const MapObjectRow& mapObjectRow);

        std::pair<glm::vec3, glm::vec3> localBounds(const MapObjectRow& mapObjectRow);

        bool isShown(const MapObjectRow& mapObjectRow);

        std::optional<float> hitDistance(const MapObjectRow& mapObjectRow, const std::pair<glm::vec3, glm::vec3>& ray);

        std::vector<glm::vec3> displayedPoints(const MapPolygonTrigger& mapPolygonTrigger) const;

        void lines(const std::vector<glm::vec3>& points, glm::vec4 color, GLenum mode = GL_LINES);

        void drawTerrain(const glm::mat4& viewProjection);

        void drawModelParts(bool solid);

        void drawLinks();

        void drawSelectionAndPoints();

        void drawToolFeedback();

        void drawPolygonTriggers();

        const MapScene& mapScene;
        const std::vector<MapModel>& mapModels;
        const std::map<std::string, MapModelTextureRow>& mapModelTextures;
        bool realized = false;
        MapOverlay mapOverlay;
        std::set<std::int64_t> selectionSet;
        GLuint terrainVertexArray = 0;
        GLuint modelVertexArray = 0;
        GLuint pointVertexArray = 0;
        GlProgram terrainProgram;
        GlProgram impassableProgram;
        GlProgram modelProgram;
        GlProgram waterProgram;
        GlProgram lineProgram;
        GlBuffer lineBuffer;
        std::optional<GpuMesh> markerMesh;
        glm::mat4 viewProjection{1};

        // What the GPU has of the scene.
        std::string sceneKey;
        GlTexture atlas;
        GlTexture waterTexture;
        std::int64_t shownAtlasRevision = -1;
        std::vector<std::optional<GpuMesh>> terrain;
        std::vector<std::optional<GpuMesh>> impassable;
        std::vector<std::int64_t> shownTerrainRevisions;
        std::vector<GpuMesh> water;
        std::int64_t shownPolygonRevision = -1;
        std::int64_t shownObjectsRevision = -1;
        std::map<std::int64_t, std::vector<GpuPart>> models;
        std::map<std::string, GlTexture> modelTextures;
        std::size_t uploadedModels = 0;
        std::map<std::int64_t, ModelBounds> modelBounds;
        std::size_t boundedModels = 0;
        std::string boundsKey;
        std::vector<ModelBatch> batches;
        GlBuffer markerInstances;
        GLsizei markerCount = 0;
        bool batchesDirty = true;
        bool batchedModels = true;
        bool batchedMarkers = true;
        GpuUploader* uploader = nullptr;
        std::function<void()> makeCurrent;
        std::function<void()> redraw;
        // The map whose ground the upload thread is making, and whether a batch of models is on its way.
        std::string uploadingKey;
        bool modelJobRunning = false;
    };
}
