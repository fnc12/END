#pragma once

#include "end_model/cameo_request.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor {

    // Reads the ModelCameo blocks of an INI text (a map's map.ini) the way the game does
    // (GameClient/ModelCameoCollection.cpp: the same fields, defaults and limits), into the request the
    // cameo renderer draws (end_model::CameoRequest).
    class ModelCameoReader {
      public:
        // The block of that image; none with `error` set when there is none or a field is wrong.
        std::optional<end_model::CameoRequest>
        read(std::string_view iniText, std::string_view imageName, std::string& error) const;

        // The images the text's ModelCameo blocks define, in file order.
        std::vector<std::string> imageNames(std::string_view iniText) const;

        // One field of a block ("Yaw", "30") into the request; false with `error` set when it is wrong.
        bool readField(std::string_view key,
                       std::string_view value,
                       end_model::CameoRequest& cameoRequest,
                       std::string& error) const;
    };
}
