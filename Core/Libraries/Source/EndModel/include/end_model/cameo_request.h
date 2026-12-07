#pragma once

#include "end_model/cameo_background.h"
#include "end_model/cameo_model.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace end_model {

    // How to draw a cameo (a button's or a portrait's picture) from models: the INI block ModelCameo
    // (GameClient/ModelCameo.h) and the editor's agent command read into one of these.
    struct CameoRequest {
        std::vector<CameoModel> cameoModels;
        // Sub-objects not drawn, space separated, as W3DModelDraw's HideSubObject names them.
        std::string hiddenSubObjects;
        std::uint32_t width = 60;  // the game's build buttons are 60 x 48, its portraits 120 x 96
        std::uint32_t height = 48;
        // Where the camera stands, in degrees: around the model from its front (+X, where a unit faces),
        // 90 on its left (+Y); and above the horizon.
        float yaw = 30.0f;
        float pitch = 25.0f;
        // 1: the whole model fits the picture; 2: twice as close (the picture shows its middle).
        float zoom = 1.0f;
        // The picture's middle moved, in fractions of its width (to the right) and height (up).
        std::array<float, 2> pan{};
        CameoBackground cameoBackground = CameoBackground::water;
        // The height of the water or ground plane in the models' space (a boat's waterline is at 0).
        float groundHeight = 0.0f;
        // The colour of the house colour parts (HOUSECOLOR meshes, ZHC textures).
        std::array<std::uint8_t, 3> houseColor{40, 90, 200};

        bool operator==(const CameoRequest&) const = default;
    };
}
