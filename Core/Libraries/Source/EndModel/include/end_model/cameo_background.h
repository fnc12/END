#pragma once

namespace end_model {

    // What a cameo's model stands on. Drawn by the renderer itself (a plane at the request's ground
    // height and a sky above the horizon), nothing taken from the game's pictures.
    enum class CameoBackground { water, ground, none };
}
