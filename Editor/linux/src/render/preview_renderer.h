#pragma once

#include "model/preview_model.h"
#include "render/gl_program.h"
#include "render/gl_texture.h"
#include "render/preview_camera.h"
#include "render/preview_part.h"
#include "render/preview_playback.h"

#include <epoxy/gl.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace end_editor::client {

    // Draws the preview's model with OpenGL 3.3: each vertex moved by its bone's matrix of the current frame. It reads
    // the editor model's preview when it draws and uploads only what changed (new geometry, a new pose).
    class PreviewRenderer {
      public:
        PreviewPlayback previewPlayback;

        explicit PreviewRenderer(const PreviewModel& previewModel);

        void realize();

        void unrealize();

        // Draws into the bound framebuffer.
        void render(int width, int height);

        // How many parts are on the GPU and the frame drawn last, for the checks.
        std::size_t partCount() const;

        int lastFrame = 0;

      private:
        void synchronize();

        const PreviewModel& previewModel;
        PreviewCamera previewCamera;
        bool realized = false;
        GlProgram program;
        GLuint vertexArray = 0;
        GLuint poseBuffer = 0;
        GLuint poseTexture = 0;
        std::vector<PreviewPart> parts;
        std::map<std::string, GlTexture> textures;
        std::string geometryKey;
        std::int64_t poseKey = -2;
        std::string shownAnimation;
        std::string shownName;
    };
}
