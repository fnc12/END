#include "agent/json/cameo_json.h"

#include <nlohmann/json.hpp>

namespace end_editor::agent {

    void to_json(Json& json, const MapCameo& mapCameo) {
        json = Json{{"image", mapCameo.image},
                    {"width", mapCameo.width},
                    {"height", mapCameo.height},
                    {"model_pixels", mapCameo.modelPixels},
                    {"models", mapCameo.models},
                    {"warnings", mapCameo.warnings},
                    {"png_base64", mapCameo.pngBase64}};
    }

    void from_json(const Json& json, MapCameo& mapCameo) {
        json.at("image").get_to(mapCameo.image);
        json.at("width").get_to(mapCameo.width);
        json.at("height").get_to(mapCameo.height);
        json.at("model_pixels").get_to(mapCameo.modelPixels);
        json.at("models").get_to(mapCameo.models);
        json.at("warnings").get_to(mapCameo.warnings);
        json.at("png_base64").get_to(mapCameo.pngBase64);
    }
}
