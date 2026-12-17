/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// GeneralsX @feature fnc12 10/12/2026 Where the player's Zero Hour is, remembered between starts
// (Common/GameDataSettings.h).

#include "Common/GameDataSettings.h"

#include <algorithm>
#include <cctype>
#include <vector>

#include "Common/GameDataPathText.h"

namespace {
    constexpr std::string_view settingsSection = "gamedata";
    constexpr std::string_view zeroHourPathKey = "zerohourpath";

    std::string_view trimmed(std::string_view text) {
        while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) {
            text.remove_prefix(1);
        }
        while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
            text.remove_suffix(1);
        }
        return text;
    }

    std::string lowerCase(std::string_view text) {
        std::string result(text);
        std::transform(result.begin(), result.end(), result.begin(), [](unsigned char character) {
            return static_cast<char>(std::tolower(character));
        });
        return result;
    }

    std::vector<std::string_view> lines(std::string_view text) {
        std::vector<std::string_view> result;
        while (!text.empty()) {
            const size_t lineEnd = text.find('\n');
            std::string_view line = text.substr(0, lineEnd);
            if (!line.empty() && line.back() == '\r') {
                line.remove_suffix(1);
            }
            result.push_back(line);
            text.remove_prefix(lineEnd == std::string_view::npos ? text.size() : lineEnd + 1);
        }
        return result;
    }

    // The section's name in lower case when the line opens one.
    std::optional<std::string> sectionName(std::string_view line) {
        line = trimmed(line);
        if (line.size() < 2 || line.front() != '[' || line.back() != ']') {
            return std::nullopt;
        }
        return lowerCase(trimmed(line.substr(1, line.size() - 2)));
    }

    bool isZeroHourPathLine(std::string_view line) {
        const size_t equals = line.find('=');
        return equals != std::string_view::npos && lowerCase(trimmed(line.substr(0, equals))) == zeroHourPathKey;
    }
}

GameDataSettings::GameDataSettings(const GameDataSystem& gameDataSystem, GameDataPlatform gameDataPlatform) :
    gameDataSystem(gameDataSystem), gameDataPlatform(gameDataPlatform) {}

std::string GameDataSettings::filePath() const {
    const GameDataPathText pathText;
    std::string folder;
    if (this->gameDataPlatform == GameDataPlatform::windowsSystem) {
        if (std::optional<std::string> applicationData = this->gameDataSystem.environmentVariable("APPDATA")) {
            folder = *applicationData;
        } else if (std::optional<std::string> userProfile = this->gameDataSystem.environmentVariable("USERPROFILE")) {
            folder = pathText.join(*userProfile, "AppData\\Roaming");
        }
        return folder.empty() ? folder : pathText.join(pathText.join(folder, "END"), "Settings.ini");
    }
    const std::optional<std::string> home = this->gameDataSystem.environmentVariable("HOME");
    if (this->gameDataPlatform == GameDataPlatform::macOSSystem) {
        folder = home ? pathText.join(*home, "Library/Application Support") : std::string();
    } else if (std::optional<std::string> configHome = this->gameDataSystem.environmentVariable("XDG_CONFIG_HOME")) {
        folder = *configHome;
    } else if (home) {
        folder = pathText.join(*home, ".config");
    }
    return folder.empty() ? folder : pathText.join(pathText.join(folder, "END"), "Settings.ini");
}

std::optional<std::string> GameDataSettings::rememberedZeroHourPath() const {
    const std::string path = this->filePath();
    if (path.empty()) {
        return std::nullopt;
    }
    const std::optional<std::string> text = this->gameDataSystem.readTextFile(path);
    return text ? this->zeroHourPathInText(*text) : std::nullopt;
}

bool GameDataSettings::rememberZeroHourPath(std::string_view zeroHourPath) const {
    const std::string path = this->filePath();
    // A line break would end the value in the file early.
    if (path.empty() || zeroHourPath.empty() || zeroHourPath.find_first_of("\r\n") != std::string_view::npos) {
        return false;
    }
    const std::optional<std::string> text = this->gameDataSystem.readTextFile(path);
    return this->gameDataSystem.writeTextFile(path,
                                              this->textWithZeroHourPath(text ? *text : std::string(), zeroHourPath));
}

std::optional<std::string> GameDataSettings::zeroHourPathInText(std::string_view settingsText) const {
    bool inSection = false;
    for (const std::string_view line: lines(settingsText)) {
        if (const std::optional<std::string> section = sectionName(line)) {
            inSection = *section == settingsSection;
            continue;
        }
        if (inSection && isZeroHourPathLine(line)) {
            const std::string_view value = trimmed(line.substr(line.find('=') + 1));
            if (value.empty()) {
                return std::nullopt;
            }
            return std::string(value);
        }
    }
    return std::nullopt;
}

std::string GameDataSettings::textWithZeroHourPath(std::string_view settingsText, std::string_view zeroHourPath) const {
    const std::string newLine = "ZeroHourPath=" + std::string(zeroHourPath);
    std::string result;
    bool inSection = false;
    bool sectionFound = false;
    bool written = false;
    for (const std::string_view line: lines(settingsText)) {
        const std::optional<std::string> section = sectionName(line);
        if (section) {
            // The section ends: the path goes at its end when it had none.
            if (inSection && !written) {
                result += newLine + "\n";
                written = true;
            }
            inSection = *section == settingsSection;
            sectionFound = sectionFound || inSection;
        } else if (inSection && isZeroHourPathLine(line)) {
            if (!written) {
                result += newLine + "\n";
                written = true;
            }
            continue;
        }
        result.append(line);
        result.push_back('\n');
    }
    if (!written) {
        if (!sectionFound) {
            if (!result.empty()) {
                result.push_back('\n');
            }
            result += "[GameData]\n";
        }
        result += newLine + "\n";
    }
    return result;
}
