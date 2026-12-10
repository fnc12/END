#pragma once

#include "render/gpu_mesh.h"

#include <epoxy/gl.h>

namespace end_editor::client {

    // A part of the preview's model on the GPU: its mesh, texture (0 none), the bone a rigid part follows, whether it
    // is skinned or hidden by its Draw module, how it blends and how the player color shows on it.
    struct PreviewPart {
        GpuMesh gpuMesh;
        GLuint texture = 0;
        int bone = 0;
        bool skinned = false;
        bool hidden = false;
        int blend = 0;
        int houseColor = 0;
    };
}
