#pragma once

#include <array>
#include <string>

namespace end_editor {

    // A further Draw module of an object that the game draws moved by its Offset (END's W3DModelDraw field
    // "Offset = X:<x> Y:<y> Z:<z>", in the object's space: x forward, y left, z up). Several of them make one
    // building out of existing models, e.g. the tech shipyard (END-SHIPYARD-DESIGN.md), or put an accessory on a
    // unit, e.g. the house colour flag of the ships (sized by ModelScale).
    struct ModelPiece {
        std::string model;  // the module's model (its default condition state first)
        std::string hiddenSubObjects;  // the default state's HideSubObject names, space separated
        std::array<float, 3> offset{};
        float modelScale = 1.0f;  // END's W3DModelDraw field "ModelScale": the model drawn this much larger

        bool operator==(const ModelPiece&) const = default;
    };
}
