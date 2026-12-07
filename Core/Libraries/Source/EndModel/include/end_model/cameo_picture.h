#pragma once

#include "end_model/texture.h"

#include <cstddef>
#include <string>
#include <vector>

namespace end_model {

    // A drawn cameo: the picture (8-bit RGBA, rows from the top), how many of its pixels show a model
    // (0: nothing of a model was drawn, only the background), the game files the drawing read (what a
    // cached picture depends on) and what was missing or odd.
    struct CameoPicture {
        Image image;
        std::size_t modelPixels = 0;
        std::vector<std::string> sourcePaths;
        std::vector<std::string> warnings;
    };
}
