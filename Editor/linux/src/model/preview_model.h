#pragma once

#include "storage.h"

#include <glm/glm.hpp>

#include <map>
#include <string>
#include <vector>

namespace end_editor::client {

    // The preview's model (the model tables): its row with the pose of every frame of the current animation, its parts
    // and textures. The geometry (parts, textures) comes with a model.open; a model.animation brings only a new pose.
    class PreviewModel {
      public:
        // The model row: name, revision, bone count, animation, frame count and rate, pose, visible, bounds.
        ModelRow modelRow;
        std::vector<ModelPartRow> parts;
        std::map<std::string, ModelTextureRow> textures;
        // "<name>#<revision>" of the geometry; another one is uploaded again.
        std::string geometryKey;

        // At least 1.
        int frameCount() const;

        // Whether the pose holds every bone of the frame.
        bool hasPose(int frame) const;

        // A bone's matrix in a frame (the pose's column-major 4x4 floats); identity outside the pose.
        glm::mat4 boneMatrix(int frame, int bone) const;

        // Whether a bone is shown in a frame (the visible bytes; shown when they do not say).
        bool visible(int frame, int bone) const;

        glm::vec3 boundsLow() const;

        glm::vec3 boundsHigh() const;
    };
}
