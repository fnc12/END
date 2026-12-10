#include "render/preview_renderer.h"

#include "render/preview_shaders.h"

#include <algorithm>

namespace end_editor::client {

    namespace {
        constexpr GLsizei vertexStride = 36;
    }

    PreviewRenderer::PreviewRenderer(const PreviewModel& previewModel) : previewModel(previewModel) {}

    void PreviewRenderer::realize() {
        this->program = GlProgram(previewVertexShader, previewFragmentShader);
        glGenVertexArrays(1, &this->vertexArray);
        glGenBuffers(1, &this->poseBuffer);
        glGenTextures(1, &this->poseTexture);
        this->realized = true;
        this->geometryKey.clear();
        this->poseKey = -2;
    }

    void PreviewRenderer::unrealize() {
        this->realized = false;
        this->parts.clear();
        this->textures.clear();
        this->program = {};
        glDeleteTextures(1, &this->poseTexture);
        glDeleteBuffers(1, &this->poseBuffer);
        glDeleteVertexArrays(1, &this->vertexArray);
        this->geometryKey.clear();
    }

    std::size_t PreviewRenderer::partCount() const {
        return this->parts.size();
    }

    void PreviewRenderer::synchronize() {
        const auto& model = this->previewModel;
        if (model.geometryKey != this->geometryKey) {
            this->geometryKey = model.geometryKey;
            this->parts.clear();
            this->textures.clear();
            for (const auto& [name, texture]: model.textures) {
                this->textures.emplace(name,
                                       GlTexture(texture.width, texture.height, texture.rgba, TextureSampling::repeat));
            }
            for (const auto& part: model.parts) {
                if (!isDrawableMesh(part.vertices, part.indices)) {
                    continue;
                }
                const auto texture = this->textures.find(part.texture);
                this->parts.push_back(PreviewPart{GpuMesh(part.vertices, part.indices),
                                                  texture == this->textures.end() ? 0 : texture->second.name(),
                                                  part.bone,
                                                  part.skinned,
                                                  part.hidden,
                                                  part.blend,
                                                  part.houseColor});
            }
        }
        if (model.modelRow.revision != this->poseKey) {
            this->poseKey = model.modelRow.revision;
            glBindBuffer(GL_TEXTURE_BUFFER, this->poseBuffer);
            glBufferData(GL_TEXTURE_BUFFER,
                         GLsizeiptr(model.modelRow.pose.size()),
                         model.modelRow.pose.data(),
                         GL_STATIC_DRAW);
            glBindTexture(GL_TEXTURE_BUFFER, this->poseTexture);
            glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, this->poseBuffer);
            if (model.modelRow.animation != this->shownAnimation || model.modelRow.name != this->shownName) {
                this->shownAnimation = model.modelRow.animation;
                this->shownName = model.modelRow.name;
                this->previewPlayback.restart();
            }
        }
    }

    void PreviewRenderer::render(int width, int height) {
        glViewport(0, 0, width, height);
        glClearColor(0.16f, 0.17f, 0.19f, 1);
        glClearDepth(1);
        glDepthMask(GL_TRUE);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (!this->realized) {
            return;
        }
        this->synchronize();
        const auto& model = this->previewModel;
        const int boneCount = model.modelRow.boneCount;
        const int frame = std::clamp(this->previewPlayback.frame(model.frameCount(), model.modelRow.frameRate),
                                     0,
                                     model.frameCount() - 1);
        this->lastFrame = frame;
        if (this->parts.empty() || boneCount <= 0 || !model.hasPose(frame)) {
            return;
        }
        // The view is opaque to GTK's compositor: see-through parts leave no alpha in the framebuffer.
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        glDisable(GL_CULL_FACE);
        this->program.use();
        this->program.set("viewProjection",
                          this->previewCamera.viewProjection(model,
                                                             this->previewPlayback,
                                                             float(width) / float(std::max(height, 1))));
        this->program.set("lightDirection", glm::vec4(0.4f, -0.5f, 0.75f, 0));
        this->program.set("baseColor", glm::vec4(0.62f, 0.64f, 0.66f, 1));
        this->program.set("houseColor", this->previewPlayback.houseColor);
        this->program.set("tint", glm::vec4(this->previewPlayback.tint, 1));
        this->program.set("firstBone", frame * boneCount);
        this->program.set("colorTexture", 0);
        this->program.set("pose", 1);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_BUFFER, this->poseTexture);
        glActiveTexture(GL_TEXTURE0);
        glBindVertexArray(this->vertexArray);
        // Solid parts first, then the see-through ones (glows, smoke) over them.
        for (const bool solid: {true, false}) {
            for (const auto& part: this->parts) {
                if ((part.blend <= 1) != solid) {
                    continue;
                }
                if (part.hidden && !this->previewPlayback.showHidden) {
                    continue;
                }
                if (!part.skinned && !model.visible(frame, part.bone)) {
                    continue;
                }
                switch (part.blend) {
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
                glDepthMask(part.blend > 1 ? GL_FALSE : GL_TRUE);
                this->program.set("flags",
                                  glm::ivec4(part.texture == 0 ? 0 : 1,
                                             part.blend == 1 || part.blend == 2 ? 1 : 0,
                                             part.blend <= 2 ? 1 : 0,
                                             part.houseColor));
                glBindTexture(GL_TEXTURE_2D, part.texture);
                glBindBuffer(GL_ARRAY_BUFFER, part.gpuMesh.vertices.name());
                glEnableVertexAttribArray(0);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, vertexStride, reinterpret_cast<const void*>(0));
                glEnableVertexAttribArray(1);
                glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, vertexStride, reinterpret_cast<const void*>(12));
                glEnableVertexAttribArray(2);
                glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, vertexStride, reinterpret_cast<const void*>(24));
                glEnableVertexAttribArray(3);
                glVertexAttribIPointer(3, 1, GL_UNSIGNED_INT, vertexStride, reinterpret_cast<const void*>(32));
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, part.gpuMesh.indices.name());
                glDrawElements(GL_TRIANGLES, part.gpuMesh.indexCount, GL_UNSIGNED_INT, nullptr);
            }
        }
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glBindVertexArray(0);
    }
}
