#pragma once

#include "render/gpu_mesh.h"

#include <epoxy/gl.h>

namespace end_editor::client {

    // A part of a map model on the GPU: its mesh, its texture (0 none), how it blends (0 opaque, 1 alpha test,
    // 2 alpha blend, 3 additive, 4 multiply) and how the owner's color shows on it.
    struct GpuPart {
        GpuMesh gpuMesh;
        GLuint texture = 0;
        int blend = 0;
        int houseColor = 0;
    };
}
