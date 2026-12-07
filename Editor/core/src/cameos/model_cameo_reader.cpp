#include "cameos/model_cameo_reader.h"

#include "ini_text.h"

#include <charconv>
#include <cstdlib>

namespace end_editor {

    namespace {
        // The value's words as the game's tokenizer splits them with colons (INI::getSepsColon).
        std::vector<std::string_view> words(std::string_view text) {
            std::vector<std::string_view> result;
            std::size_t position = 0;
            const auto separator = [](char c) {
                return c == ' ' || c == '\t' || c == '=' || c == ':' || c == '\r' || c == '\n';
            };
            while (position < text.size()) {
                while (position < text.size() && separator(text[position])) {
                    ++position;
                }
                const std::size_t start = position;
                while (position < text.size() && !separator(text[position])) {
                    ++position;
                }
                if (position > start) {
                    result.push_back(text.substr(start, position - start));
                }
            }
            return result;
        }

        // atof's reading, as INI::scanReal (a word that is no number reads as 0 there too).
        std::optional<float> number(std::string_view word) {
            const std::string text(word);
            char* end = nullptr;
            const float value = std::strtof(text.c_str(), &end);
            if (end == text.c_str()) {
                return std::nullopt;
            }
            return value;
        }

        // "X 1 Y 2": the numbers after the expected names, in order.
        bool namedNumbers(const std::vector<std::string_view>& parts,
                          std::size_t first,
                          std::initializer_list<std::string_view> names,
                          std::vector<float>& out) {
            std::size_t index = first;
            for (const auto name: names) {
                if (index + 1 >= parts.size() || !ini::equalsNoCase(parts.at(index), name)) {
                    return false;
                }
                const auto value = number(parts.at(index + 1));
                if (!value) {
                    return false;
                }
                out.push_back(*value);
                index += 2;
            }
            return true;
        }
    }

    bool ModelCameoReader::readField(std::string_view key,
                                     std::string_view value,
                                     end_model::CameoRequest& cameoRequest,
                                     std::string& error) const {
        const auto parts = words(value);
        const auto wrong = [&](std::string_view what) {
            error = std::string(key) + ": " + std::string(what);
            return false;
        };
        std::vector<float> numbers;
        if (ini::equalsNoCase(key, "Model")) {
            if (parts.empty()) {
                return wrong("a model's name");
            }
            end_model::CameoModel cameoModel;
            cameoModel.name = std::string(parts.at(0));
            std::size_t next = 1;
            if (parts.size() > next && ini::equalsNoCase(parts.at(next), "X")) {
                if (!namedNumbers(parts, next, {"X", "Y", "Z"}, numbers)) {
                    return wrong("the offset is written X:<x> Y:<y> Z:<z>");
                }
                cameoModel.offset = {numbers.at(0), numbers.at(1), numbers.at(2)};
                next += 6;
            }
            if (parts.size() > next) {
                numbers.clear();
                if (parts.size() != next + 2 || !namedNumbers(parts, next, {"Scale"}, numbers) || numbers.at(0) <= 0) {
                    return wrong("<name> [X:<x> Y:<y> Z:<z>] [Scale:<factor above 0>]");
                }
                cameoModel.scale = numbers.at(0);
            }
            cameoRequest.cameoModels.push_back(std::move(cameoModel));
        } else if (ini::equalsNoCase(key, "HideSubObject")) {
            for (const auto part: parts) {
                if (!cameoRequest.hiddenSubObjects.empty()) {
                    cameoRequest.hiddenSubObjects += ' ';
                }
                cameoRequest.hiddenSubObjects += std::string(part);
            }
        } else if (ini::equalsNoCase(key, "Size")) {
            if (!namedNumbers(parts, 0, {"X", "Y"}, numbers) || numbers.at(0) < 1 || numbers.at(0) > 512 ||
                numbers.at(1) < 1 || numbers.at(1) > 512) {
                return wrong("X:<width> Y:<height>, each 1 to 512 pixels");
            }
            cameoRequest.width = std::uint32_t(numbers.at(0));
            cameoRequest.height = std::uint32_t(numbers.at(1));
        } else if (ini::equalsNoCase(key, "Yaw") || ini::equalsNoCase(key, "Pitch") || ini::equalsNoCase(key, "Zoom") ||
                   ini::equalsNoCase(key, "GroundHeight")) {
            const auto read = parts.empty() ? std::nullopt : number(parts.at(0));
            if (!read) {
                return wrong("a number");
            }
            if (ini::equalsNoCase(key, "Yaw")) {
                cameoRequest.yaw = *read;
            } else if (ini::equalsNoCase(key, "Pitch")) {
                cameoRequest.pitch = *read;
            } else if (ini::equalsNoCase(key, "Zoom")) {
                if (*read <= 0) {
                    return wrong("above 0");
                }
                cameoRequest.zoom = *read;
            } else {
                cameoRequest.groundHeight = *read;
            }
        } else if (ini::equalsNoCase(key, "Pan")) {
            if (!namedNumbers(parts, 0, {"X", "Y"}, numbers)) {
                return wrong("X:<fraction> Y:<fraction>");
            }
            cameoRequest.pan = {numbers.at(0), numbers.at(1)};
        } else if (ini::equalsNoCase(key, "Background")) {
            if (parts.size() == 1 && ini::equalsNoCase(parts.at(0), "Water")) {
                cameoRequest.cameoBackground = end_model::CameoBackground::water;
            } else if (parts.size() == 1 && ini::equalsNoCase(parts.at(0), "Ground")) {
                cameoRequest.cameoBackground = end_model::CameoBackground::ground;
            } else if (parts.size() == 1 && ini::equalsNoCase(parts.at(0), "None")) {
                cameoRequest.cameoBackground = end_model::CameoBackground::none;
            } else {
                return wrong("Water, Ground or None");
            }
        } else if (ini::equalsNoCase(key, "HouseColor")) {
            if (!namedNumbers(parts, 0, {"R", "G", "B"}, numbers)) {
                return wrong("R:<0-255> G:<0-255> B:<0-255>");
            }
            for (std::size_t component = 0; component < 3; ++component) {
                if (numbers.at(component) < 0 || numbers.at(component) > 255) {
                    return wrong("each component 0 to 255");
                }
                cameoRequest.houseColor.at(component) = std::uint8_t(numbers.at(component));
            }
        } else {
            return wrong("not a field of ModelCameo");
        }
        return true;
    }

    std::optional<end_model::CameoRequest>
    ModelCameoReader::read(std::string_view iniText, std::string_view imageName, std::string& error) const {
        std::optional<end_model::CameoRequest> found;
        bool inside = false;
        bool failed = false;
        ini::forEachLine(iniText, [&](const ini::LineView& line) {
            if (failed) {
                return;
            }
            if (line.kind == ini::LineKind::open && line.depth == 0) {
                inside = ini::equalsNoCase(line.key, "ModelCameo") && ini::firstWord(line.value) == imageName;
                if (inside) {
                    found = end_model::CameoRequest{};  // the last block of the name wins, as in the game
                }
                return;
            }
            if (line.kind == ini::LineKind::close && line.depth == 0) {
                inside = false;
                return;
            }
            if (inside && line.kind == ini::LineKind::field && line.depth == 1 &&
                !this->readField(line.key, line.value, *found, error)) {
                error = "line " + std::to_string(line.number) + ": " + error;
                failed = true;
            }
        });
        if (failed) {
            return std::nullopt;
        }
        if (!found) {
            error = "no ModelCameo " + std::string(imageName);
            return std::nullopt;
        }
        if (found->cameoModels.empty()) {
            error = "ModelCameo " + std::string(imageName) + " names no Model";
            return std::nullopt;
        }
        return found;
    }

    std::vector<std::string> ModelCameoReader::imageNames(std::string_view iniText) const {
        std::vector<std::string> names;
        ini::forEachLine(iniText, [&](const ini::LineView& line) {
            if (line.kind == ini::LineKind::open && line.depth == 0 && ini::equalsNoCase(line.key, "ModelCameo")) {
                names.emplace_back(ini::firstWord(line.value));
            }
        });
        return names;
    }
}
