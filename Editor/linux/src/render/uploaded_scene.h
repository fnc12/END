#pragma once

#include "model/map_scene.h"
#include "render/gl_texture.h"
#include "render/gpu_mesh.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace end_editor::client {

    // A map's ground, terrain texture and water on the GPU, made in one go (on the upload thread or the view's).
    struct UploadedScene {
        std::string key;
        GlTexture atlas;
        GlTexture waterTexture;
        std::int64_t atlasRevision = -1;
        std::vector<std::optional<GpuMesh>> terrain;
        std::vector<std::optional<GpuMesh>> impassable;
        std::vector<std::int64_t> terrainRevisions;
        std::vector<GpuMesh> water;
        std::int64_t polygonRevision = -1;
        std::int64_t objectsRevision = -1;
    };

    // Uploads a scene's ground, textures and water (with a GL context current).
    UploadedScene uploadScene(const MapScene& mapScene);
}
