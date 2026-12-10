#pragma once

#include "model/map_model.h"
#include "render/gl_texture.h"
#include "render/gpu_part.h"
#include "storage.h"

#include <epoxy/gl.h>

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace end_editor::client {

    // A batch of a map's models on the GPU and the textures new to the view they use.
    struct UploadedModels {
        std::map<std::string, GlTexture> textures;
        std::vector<std::pair<std::int64_t, std::vector<GpuPart>>> models;
    };

    // Uploads models (with a GL context current): `known` the textures the view has (name, GL name), `textures` the
    // store's textures to make for those it lacks.
    UploadedModels uploadModels(const std::vector<MapModel>& mapModels,
                                const std::map<std::string, GLuint>& known,
                                const std::map<std::string, MapModelTextureRow>& textures);
}
