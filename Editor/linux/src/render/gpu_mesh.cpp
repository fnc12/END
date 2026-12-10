#include "render/gpu_mesh.h"

#include <cstdint>

namespace end_editor::client {

    bool isDrawableMesh(const std::vector<char>& vertexBytes, const std::vector<char>& indexBytes) {
        return !vertexBytes.empty() && indexBytes.size() >= 3 * sizeof(std::uint32_t);
    }

    GpuMesh::GpuMesh(const std::vector<char>& vertexBytes, const std::vector<char>& indexBytes) :
        GpuMesh(vertexBytes.data(), vertexBytes.size(), indexBytes.data(), indexBytes.size()) {}

    GpuMesh::GpuMesh(const void* vertexBytes, std::size_t vertexSize, const void* indexBytes, std::size_t indexSize) :
        vertices(GL_ARRAY_BUFFER, vertexBytes, vertexSize), indices(GL_ELEMENT_ARRAY_BUFFER, indexBytes, indexSize),
        indexCount(GLsizei(indexSize / sizeof(std::uint32_t))) {}
}
