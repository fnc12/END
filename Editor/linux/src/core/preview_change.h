#pragma once

#include "model/preview_model.h"

#include <optional>
#include <string>
#include <vector>

namespace end_editor::client {

    // The preview's model row changed: its name, state and message; the model when it is ready (or emptied after an
    // error), the animation names when the geometry is new.
    struct PreviewChange {
        std::string name;
        std::string state;
        std::string message;
        std::optional<PreviewModel> previewModel;
        std::optional<std::vector<std::string>> animations;
    };
}
