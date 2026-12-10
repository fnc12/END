#pragma once

#include "render/gl_buffer.h"

#include <epoxy/gl.h>

#include <cstdint>

namespace end_editor::client {

    // Every shown object of one model: its instances on the GPU.
    struct ModelBatch {
        std::int64_t modelId = 0;
        GlBuffer instances;
        GLsizei count = 0;
    };
}
