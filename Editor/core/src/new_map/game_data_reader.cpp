#include "new_map/game_data_reader.h"

#include "ini_text.h"

#include <array>
#include <charconv>
#include <cstdlib>
#include <optional>
#include <string>

namespace end_editor {

    namespace {
        // TimeOfDayNames and WeatherNames (GlobalData.cpp): the index is the value.
        constexpr std::array<std::string_view, 5> timeOfDayNames{"NONE", "MORNING", "AFTERNOON", "EVENING", "NIGHT"};
        constexpr std::array<std::string_view, 2> weatherNames{"NORMAL", "SNOWY"};
        constexpr std::array<std::string_view, 4> timeNames{"Morning", "Afternoon", "Evening", "Night"};

        // The number after "<name>:" in a value such as "R:128 G:100 B:77"; nullopt when it has none.
        std::optional<float> component(std::string_view value, char name) {
            for (std::size_t at = 0; at + 1 < value.size(); ++at) {
                const bool wordStart = at == 0 || value.at(at - 1) == ' ' || value.at(at - 1) == '\t';
                if (wordStart && (value.at(at) == name || value.at(at) == char(name - 'A' + 'a')) &&
                    value.at(at + 1) == ':') {
                    const std::string number(ini::firstWord(value.substr(at + 2)));
                    char* end = nullptr;
                    const auto parsed = std::strtof(number.c_str(), &end);
                    if (end == number.c_str()) {
                        return std::nullopt;
                    }
                    return parsed;
                }
            }
            return std::nullopt;
        }

        int indexOf(std::string_view value, const auto& names) {
            const auto word = ini::firstWord(value);
            for (std::size_t index = 0; index < names.size(); ++index) {
                if (ini::equalsNoCase(word, names.at(index))) {
                    return int(index);
                }
            }
            return -1;
        }
    }

    GameDataDefaults GameDataReader::read(const GameFiles& gameFiles) const {
        GameDataDefaults gameDataDefaults;
        for (const auto* path: {"data/ini/default/gamedata.ini", "data/ini/gamedata.ini"}) {
            std::string text;
            if (gameFiles.read(path, text)) {
                this->readText(text, gameDataDefaults);
            }
        }
        return gameDataDefaults;
    }

    void GameDataReader::readText(std::string_view text, GameDataDefaults& gameDataDefaults) const {
        ini::forEachLine(text, [&](const ini::LineView& line) {
            if (line.kind != ini::LineKind::field || line.depth != 1) {
                return;
            }
            const auto key = line.key;
            const auto value = ini::trim(line.value);
            if (ini::equalsNoCase(key, "TimeOfDay")) {
                if (const auto index = indexOf(value, timeOfDayNames); index > 0) {
                    gameDataDefaults.timeOfDay = index;
                }
                return;
            }
            if (ini::equalsNoCase(key, "Weather")) {
                if (const auto index = indexOf(value, weatherNames); index >= 0) {
                    gameDataDefaults.weather = index;
                }
                return;
            }
            if (ini::equalsNoCase(key, "Use3WayTerrainBlends")) {
                const std::string number(ini::firstWord(value));
                gameDataDefaults.use3WayTerrainBlends = std::strtol(number.c_str(), nullptr, 10) != 0;
                return;
            }
            if (ini::equalsNoCase(key, "WaterPositionZ")) {
                const std::string number(ini::firstWord(value));
                gameDataDefaults.waterPositionZ = std::strtof(number.c_str(), nullptr);
                return;
            }
            // TerrainLighting<Time><Ambient|Diffuse|LightPos>[2|3], TerrainObjectsLighting...
            for (const bool objects: {true, false}) {
                const std::string_view prefix = objects ? "TerrainObjectsLighting" : "TerrainLighting";
                if (key.size() <= prefix.size() || !ini::equalsNoCase(key.substr(0, prefix.size()), prefix)) {
                    continue;
                }
                auto rest = key.substr(prefix.size());
                for (std::size_t time = 0; time < timeNames.size(); ++time) {
                    const auto timeName = timeNames.at(time);
                    if (rest.size() <= timeName.size() ||
                        !ini::equalsNoCase(rest.substr(0, timeName.size()), timeName)) {
                        continue;
                    }
                    auto field = rest.substr(timeName.size());
                    std::size_t light = 0;
                    if (field.back() == '2' || field.back() == '3') {
                        light = std::size_t(field.back() - '1');
                        field.remove_suffix(1);
                    }
                    auto& lights = objects ? gameDataDefaults.objectLights : gameDataDefaults.terrainLights;
                    auto& mapLight = lights.at(time).at(light);
                    if (ini::equalsNoCase(field, "Ambient") || ini::equalsNoCase(field, "Diffuse")) {
                        auto& color = ini::equalsNoCase(field, "Ambient") ? mapLight.ambient : mapLight.diffuse;
                        const std::array<char, 3> names{'R', 'G', 'B'};
                        for (std::size_t channel = 0; channel < 3; ++channel) {
                            color.at(channel) = component(value, names.at(channel)).value_or(0) / 255.0f;
                        }
                    } else if (ini::equalsNoCase(field, "LightPos")) {
                        const std::array<char, 3> names{'X', 'Y', 'Z'};
                        for (std::size_t axis = 0; axis < 3; ++axis) {
                            mapLight.direction.at(axis) = component(value, names.at(axis)).value_or(0);
                        }
                    }
                    return;
                }
            }
        });
    }
}
