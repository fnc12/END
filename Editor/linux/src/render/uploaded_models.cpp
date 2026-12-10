#include "render/uploaded_models.h"

namespace end_editor::client {

    UploadedModels uploadModels(const std::vector<MapModel>& mapModels,
                                const std::map<std::string, GLuint>& known,
                                const std::map<std::string, MapModelTextureRow>& textures) {
        UploadedModels uploadedModels;
        for (const auto& mapModel: mapModels) {
            std::vector<GpuPart> parts;
            for (const auto& part: mapModel.parts) {
                if (!isDrawableMesh(part.vertices, part.indices)) {
                    continue;
                }
                GLuint texture = 0;
                if (!part.texture.empty()) {
                    if (const auto found = known.find(part.texture); found != known.end()) {
                        texture = found->second;
                    } else if (auto made = uploadedModels.textures.find(part.texture);
                               made != uploadedModels.textures.end()) {
                        texture = made->second.name();
                    } else if (const auto stored = textures.find(part.texture); stored != textures.end()) {
                        const auto& row = stored->second;
                        texture = uploadedModels.textures
                                      .emplace(part.texture,
                                               GlTexture(row.width, row.height, row.rgba, TextureSampling::repeat))
                                      .first->second.name();
                    }
                }
                parts.push_back(GpuPart{GpuMesh(part.vertices, part.indices), texture, part.blend, part.houseColor});
            }
            if (mapModel.mapModelRow.state == "ready" && !parts.empty()) {
                uploadedModels.models.emplace_back(mapModel.mapModelRow.id, std::move(parts));
            }
        }
        return uploadedModels;
    }
}
