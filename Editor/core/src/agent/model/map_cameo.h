#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace end_editor::agent {

    // One ModelCameo block of the open map drawn (end_model::CameoRenderer, the game's renderer): its size, how many
    // of its pixels show a model, the models, what was missing, and the picture as a base64 PNG.
    struct MapCameo {
        std::string image;
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        std::uint64_t modelPixels = 0;
        std::vector<std::string> models;
        std::vector<std::string> warnings;
        std::string pngBase64;

        bool operator==(const MapCameo&) const = default;
    };
}
