#pragma once

#include "render/gl_buffer.h"

#include <epoxy/gl.h>

#include <vector>

namespace end_editor::client {

    // Whether store bytes make a mesh worth uploading (vertices and at least one triangle).
    bool isDrawableMesh(const std::vector<char>& vertexBytes, const std::vector<char>& indexBytes);

    // A mesh on the GPU: its vertex bytes and uint32 triangle indices.
    struct GpuMesh {
        GlBuffer vertices;
        GlBuffer indices;
        GLsizei indexCount = 0;

        GpuMesh(const std::vector<char>& vertexBytes, const std::vector<char>& indexBytes);

        GpuMesh(const void* vertexBytes, std::size_t vertexSize, const void* indexBytes, std::size_t indexSize);
    };
}
