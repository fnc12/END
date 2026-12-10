#include "render/uploaded_scene.h"

namespace end_editor::client {

    UploadedScene uploadScene(const MapScene& mapScene) {
        UploadedScene uploadedScene;
        uploadedScene.key = mapScene.key;
        if (mapScene.atlas) {
            uploadedScene.atlas =
                GlTexture(mapScene.atlas->width, mapScene.atlas->height, mapScene.atlas->rgba, TextureSampling::atlas);
        }
        if (mapScene.waterTexture) {
            uploadedScene.waterTexture = GlTexture(mapScene.waterTexture->width,
                                                   mapScene.waterTexture->height,
                                                   mapScene.waterTexture->rgba,
                                                   TextureSampling::repeat);
        }
        uploadedScene.atlasRevision = mapScene.atlasRevision;
        for (const auto& chunk: mapScene.terrain) {
            if (isDrawableMesh(chunk.vertices, chunk.indices)) {
                uploadedScene.terrain.emplace_back(std::in_place, chunk.vertices, chunk.indices);
            } else {
                uploadedScene.terrain.emplace_back();
            }
            if (isDrawableMesh(chunk.vertices, chunk.impassableIndices)) {
                uploadedScene.impassable.emplace_back(std::in_place, std::vector<char>{}, chunk.impassableIndices);
            } else {
                uploadedScene.impassable.emplace_back();
            }
            uploadedScene.terrainRevisions.push_back(chunk.revision);
        }
        for (const auto& area: mapScene.water) {
            if (isDrawableMesh(area.vertices, area.indices)) {
                uploadedScene.water.emplace_back(area.vertices, area.indices);
            }
        }
        uploadedScene.polygonRevision = mapScene.polygonRevision;
        uploadedScene.objectsRevision = mapScene.objectsRevision;
        return uploadedScene;
    }
}
