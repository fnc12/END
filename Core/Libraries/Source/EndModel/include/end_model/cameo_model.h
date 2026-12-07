#pragma once

#include <array>
#include <string>

namespace end_model {

    // One model of a cameo's picture: its name (the W3D file's model, "AVPTBoat"), where it stands in the
    // picture's model space and how much larger it is drawn (the way W3DModelDraw's END fields Offset and
    // ModelScale place a Draw module's model).
    struct CameoModel {
        std::string name;
        std::array<float, 3> offset{};
        float scale = 1.0f;

        bool operator==(const CameoModel&) const = default;
    };
}
