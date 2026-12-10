#include "model/preview_model.h"

#include <algorithm>
#include <cstring>

namespace end_editor::client {

    namespace {
        constexpr std::size_t matrixBytes = 16 * sizeof(float);
    }

    int PreviewModel::frameCount() const {
        return std::max(this->modelRow.frameCount, 1);
    }

    bool PreviewModel::hasPose(int frame) const {
        const auto bones = std::size_t(std::max(this->modelRow.boneCount, 0));
        return bones > 0 && frame >= 0 && (std::size_t(frame) + 1) * bones * matrixBytes <= this->modelRow.pose.size();
    }

    glm::mat4 PreviewModel::boneMatrix(int frame, int bone) const {
        const auto index = std::size_t(frame) * std::size_t(std::max(this->modelRow.boneCount, 0)) + std::size_t(bone);
        if (frame < 0 || bone < 0 || bone >= this->modelRow.boneCount ||
            (index + 1) * matrixBytes > this->modelRow.pose.size()) {
            return glm::mat4(1);
        }
        glm::mat4 matrix(1);
        std::memcpy(&matrix[0][0], this->modelRow.pose.data() + index * matrixBytes, matrixBytes);
        return matrix;
    }

    bool PreviewModel::visible(int frame, int bone) const {
        const auto index = std::size_t(frame) * std::size_t(std::max(this->modelRow.boneCount, 0)) + std::size_t(bone);
        if (frame < 0 || bone < 0 || index >= this->modelRow.visible.size()) {
            return true;
        }
        return this->modelRow.visible.at(index) != 0;
    }

    glm::vec3 PreviewModel::boundsLow() const {
        return {this->modelRow.minX, this->modelRow.minY, this->modelRow.minZ};
    }

    glm::vec3 PreviewModel::boundsHigh() const {
        return {this->modelRow.maxX, this->modelRow.maxY, this->modelRow.maxZ};
    }
}
