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

// GeneralsX @feature fnc12 08/12/2026 Finds the player's own Zero Hour data (Common/GameDataLocator.h).

#include "Common/GameDataLocator.h"

#include <algorithm>
#include <cctype>

#include "Common/ValveDataReader.h"

namespace {
    // Zero Hour's Steam app and the folder Steam installs it into when its manifest cannot be read.
    constexpr std::string_view steamAppManifest = "appmanifest_2732960.acf";
    constexpr std::string_view steamDefaultInstallFolder = "Command & Conquer Generals - Zero Hour";

    // The key EA's installers (and Steam's install script for app 2732960) write the game's folder under.
    constexpr std::string_view zeroHourRegistryKey =
        "SOFTWARE\\Electronic Arts\\EA Games\\Command and Conquer Generals Zero Hour";

    std::string joinPath(std::string_view folder, std::string_view name) {
        std::string path(folder);
        if (!path.empty() && path.back() != '/' && path.back() != '\\') {
            path.push_back('/');
        }
        path.append(name);
        return path;
    }

    // Without the separators at the end, so the same folder written two ways compares equal.
    std::string withoutTrailingSeparator(std::string_view path) {
        while (path.size() > 1 && (path.back() == '/' || path.back() == '\\')) {
            path.remove_suffix(1);
        }
        return std::string(path);
    }

    bool sameFolder(std::string_view left, std::string_view right) {
        const std::string leftFolder = withoutTrailingSeparator(left);
        const std::string rightFolder = withoutTrailingSeparator(right);
        return leftFolder.size() == rightFolder.size() &&
               std::equal(leftFolder.begin(),
                          leftFolder.end(),
                          rightFolder.begin(),
                          [](char leftCharacter, char rightCharacter) {
                              const bool bothSeparators = (leftCharacter == '/' || leftCharacter == '\\') &&
                                                          (rightCharacter == '/' || rightCharacter == '\\');
                              return bothSeparators || std::tolower(static_cast<unsigned char>(leftCharacter)) ==
                                                           std::tolower(static_cast<unsigned char>(rightCharacter));
                          });
    }

    void
    addCandidate(std::vector<GameDataLocation>& gameDataLocations, std::string_view path, std::string_view source) {
        if (path.empty()) {
            return;
        }
        for (const GameDataLocation& gameDataLocation: gameDataLocations) {
            if (sameFolder(gameDataLocation.zeroHourPath, path)) {
                return;
            }
        }
        gameDataLocations.push_back(GameDataLocation{withoutTrailingSeparator(path), std::string(source)});
    }

    // Whether the text of an Options.ini names an AssetPath in its [Paths] section (BIGFileSystem reads it).
    bool namesAssetPath(std::string_view optionsText) {
        bool inPaths = false;
        while (!optionsText.empty()) {
            const size_t lineEnd = optionsText.find('\n');
            std::string_view line = optionsText.substr(0, lineEnd);
            optionsText.remove_prefix(lineEnd == std::string_view::npos ? optionsText.size() : lineEnd + 1);
            while (!line.empty() && std::isspace(static_cast<unsigned char>(line.front()))) {
                line.remove_prefix(1);
            }
            while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back()))) {
                line.remove_suffix(1);
            }
            if (!line.empty() && line.front() == '[') {
                std::string section(line);
                std::transform(section.begin(), section.end(), section.begin(), [](unsigned char character) {
                    return static_cast<char>(std::tolower(character));
                });
                inPaths = section == "[paths]";
                continue;
            }
            const size_t equals = line.find('=');
            if (!inPaths || equals == std::string_view::npos) {
                continue;
            }
            std::string key(line.substr(0, equals));
            key.erase(std::find_if(key.rbegin(),
                                   key.rend(),
                                   [](unsigned char character) {
                                       return !std::isspace(character);
                                   })
                          .base(),
                      key.end());
            std::transform(key.begin(), key.end(), key.begin(), [](unsigned char character) {
                return static_cast<char>(std::tolower(character));
            });
            std::string_view value = line.substr(equals + 1);
            while (!value.empty() && (std::isspace(static_cast<unsigned char>(value.front())) || value.front() == '"' ||
                                      value.front() == '\'')) {
                value.remove_prefix(1);
            }
            if (key == "assetpath" && !value.empty()) {
                return true;
            }
        }
        return false;
    }
}

GameDataLocator::GameDataLocator(const GameDataSystem& gameDataSystem, GameDataPlatform gameDataPlatform) :
    gameDataSystem(gameDataSystem), gameDataPlatform(gameDataPlatform) {}

bool GameDataLocator::isChosenByPlayer(std::string_view assetPathArgument) const {
    if (!assetPathArgument.empty()) {
        return true;
    }
    for (const std::string_view variable: {"CNC_GENERALS_ZH_PATH", "GENERALSX_ASSET_PATH", "CNC_ZH_INSTALLPATH"}) {
        if (this->gameDataSystem.environmentVariable(variable)) {
            return true;
        }
    }
    const std::string executableDirectory = this->gameDataSystem.executableDirectory();
    if (!executableDirectory.empty()) {
        const std::optional<std::string> optionsText =
            this->gameDataSystem.readTextFile(joinPath(executableDirectory, "Options.ini"));
        if (optionsText && namesAssetPath(*optionsText)) {
            return true;
        }
    }
    return false;
}

bool GameDataLocator::holdsZeroHourData(std::string_view path) const {
    return !path.empty() && (this->gameDataSystem.fileExists(joinPath(path, "INIZH.big")) ||
                             this->gameDataSystem.fileExists(joinPath(path, "inizh.big")));
}

std::string GameDataLocator::homeDirectory() const {
    if (std::optional<std::string> home = this->gameDataSystem.environmentVariable("HOME")) {
        return *home;
    }
    if (std::optional<std::string> userProfile = this->gameDataSystem.environmentVariable("USERPROFILE")) {
        return *userProfile;
    }
    return std::string();
}

std::string GameDataLocator::bottlePath(std::string_view bottleRoot, std::string_view windowsPath) const {
    std::string rest;
    std::string drive = "drive_c";
    if (windowsPath.size() >= 2 && windowsPath.at(1) == ':' &&
        std::isalpha(static_cast<unsigned char>(windowsPath.at(0)))) {
        const char letter = static_cast<char>(std::tolower(static_cast<unsigned char>(windowsPath.at(0))));
        if (letter != 'c') {
            drive = std::string("dosdevices/") + letter + ":";
        }
        windowsPath.remove_prefix(2);
    }
    for (const char character: windowsPath) {
        rest.push_back(character == '\\' ? '/' : character);
    }
    while (!rest.empty() && rest.front() == '/') {
        rest.erase(rest.begin());
    }
    return joinPath(joinPath(bottleRoot, drive), rest);
}

std::vector<std::string> GameDataLocator::steamZeroHourFolders(std::string_view steamRoot,
                                                               std::string_view bottleRoot) const {
    const ValveDataReader valveDataReader;
    std::vector<std::string> libraries;
    libraries.emplace_back(steamRoot);
    for (const std::string_view libraryFile: {"steamapps/libraryfolders.vdf", "config/libraryfolders.vdf"}) {
        const std::optional<std::string> text = this->gameDataSystem.readTextFile(joinPath(steamRoot, libraryFile));
        const std::optional<ValveDataNode> root = text ? valveDataReader.read(*text) : std::nullopt;
        if (!root) {
            continue;
        }
        for (const ValveDataNode& fileEntry: root->children()) {
            for (const ValveDataNode& libraryEntry: fileEntry.children()) {
                // Steam today: "0" { "path" "D:\\SteamLibrary" "apps" { ... } }; before 2021: "1" "D:\\SteamLibrary".
                std::optional<std::string_view> libraryPath = libraryEntry.text();
                if (const ValveDataNode* pathEntry = libraryEntry.child("path")) {
                    libraryPath = pathEntry->text();
                }
                const bool numbered =
                    !libraryEntry.key.empty() &&
                    std::all_of(libraryEntry.key.begin(), libraryEntry.key.end(), [](unsigned char character) {
                        return std::isdigit(character) != 0;
                    });
                if (!numbered || !libraryPath || libraryPath->empty()) {
                    continue;
                }
                std::string library =
                    bottleRoot.empty() ? std::string(*libraryPath) : this->bottlePath(bottleRoot, *libraryPath);
                const bool known =
                    std::any_of(libraries.begin(), libraries.end(), [&library](const std::string& existing) {
                        return sameFolder(existing, library);
                    });
                if (!known) {
                    libraries.push_back(std::move(library));
                }
            }
        }
    }

    std::vector<std::string> folders;
    for (const std::string& library: libraries) {
        const std::string steamApps = joinPath(library, "steamapps");
        std::string installFolder(steamDefaultInstallFolder);
        const std::optional<std::string> manifestText =
            this->gameDataSystem.readTextFile(joinPath(steamApps, steamAppManifest));
        const std::optional<ValveDataNode> manifest = manifestText ? valveDataReader.read(*manifestText) : std::nullopt;
        if (manifest) {
            const ValveDataNode* appState = manifest->child("AppState");
            const ValveDataNode* installDirectory = appState ? appState->child("installdir") : nullptr;
            const std::optional<std::string_view> installDirectoryText =
                installDirectory ? installDirectory->text() : std::nullopt;
            if (installDirectoryText && !installDirectoryText->empty()) {
                installFolder = std::string(*installDirectoryText);
            }
        }
        folders.push_back(joinPath(joinPath(steamApps, "common"), installFolder));
    }
    return folders;
}

void GameDataLocator::addSteamCandidates(std::vector<GameDataLocation>& gameDataLocations,
                                         std::string_view steamRoot,
                                         std::string_view bottleRoot,
                                         std::string_view source) const {
    if (steamRoot.empty()) {
        return;
    }
    for (const std::string& folder: this->steamZeroHourFolders(steamRoot, bottleRoot)) {
        addCandidate(gameDataLocations, folder, source);
    }
}

void GameDataLocator::addBottleCandidates(std::vector<GameDataLocation>& gameDataLocations,
                                          std::string_view bottlesFolder,
                                          std::string_view source) const {
    for (const std::string& bottle: this->gameDataSystem.subdirectories(bottlesFolder)) {
        for (const std::string_view steamFolder: {"C:\\Program Files (x86)\\Steam", "C:\\Program Files\\Steam"}) {
            this->addSteamCandidates(gameDataLocations, this->bottlePath(bottle, steamFolder), bottle, source);
        }
    }
}

std::vector<GameDataLocation> GameDataLocator::candidates() const {
    std::vector<GameDataLocation> gameDataLocations;
    addCandidate(gameDataLocations, this->gameDataSystem.executableDirectory(), "the folder of END");
    const std::string home = this->homeDirectory();

    if (this->gameDataPlatform == GameDataPlatform::windowsSystem) {
        if (std::optional<std::string> path =
                this->gameDataSystem.currentUserRegistryText(zeroHourRegistryKey, "InstallPath")) {
            addCandidate(gameDataLocations, *path, "registry");
        }
        if (std::optional<std::string> path =
                this->gameDataSystem.localMachineRegistryText(zeroHourRegistryKey, "InstallPath")) {
            addCandidate(gameDataLocations, *path, "registry");
        }
        if (std::optional<std::string> steamRoot =
                this->gameDataSystem.currentUserRegistryText("Software\\Valve\\Steam", "SteamPath")) {
            this->addSteamCandidates(gameDataLocations, *steamRoot, std::string_view(), "Steam library");
        }
        if (std::optional<std::string> steamRoot =
                this->gameDataSystem.localMachineRegistryText("SOFTWARE\\Valve\\Steam", "InstallPath")) {
            this->addSteamCandidates(gameDataLocations, *steamRoot, std::string_view(), "Steam library");
        }
        return gameDataLocations;
    }

    if (home.empty()) {
        return gameDataLocations;
    }
    if (this->gameDataPlatform == GameDataPlatform::macOSSystem) {
        this->addSteamCandidates(gameDataLocations,
                                 joinPath(home, "Library/Application Support/Steam"),
                                 std::string_view(),
                                 "Steam library");
        addCandidate(gameDataLocations, joinPath(home, "GeneralsX/GeneralsZH"), "get-assets.sh folder");
        this->addBottleCandidates(gameDataLocations,
                                  joinPath(home, "Library/Application Support/CrossOver/Bottles"),
                                  "CrossOver bottle");
        this->addBottleCandidates(gameDataLocations,
                                  joinPath(home, "Library/Containers/com.isaacmarovitz.Whisky/Bottles"),
                                  "Whisky bottle");
        return gameDataLocations;
    }

    for (const std::string_view steamRoot: {".steam/steam",
                                            ".steam/root",
                                            ".local/share/Steam",
                                            ".var/app/com.valvesoftware.Steam/.local/share/Steam",
                                            "snap/steam/common/.local/share/Steam"}) {
        this->addSteamCandidates(gameDataLocations, joinPath(home, steamRoot), std::string_view(), "Steam library");
    }
    addCandidate(gameDataLocations, joinPath(home, "GeneralsX/GeneralsZH"), "get-assets.sh folder");
    addCandidate(gameDataLocations, joinPath(home, ".local/share/GeneralsX/GeneralsZH"), "get-assets.sh folder");
    for (const std::string_view steamFolder: {"C:\\Program Files (x86)\\Steam", "C:\\Program Files\\Steam"}) {
        const std::string wineRoot = joinPath(home, ".wine");
        this->addSteamCandidates(gameDataLocations, this->bottlePath(wineRoot, steamFolder), wineRoot, "Wine");
    }
    return gameDataLocations;
}

std::optional<GameDataLocation> GameDataLocator::locate() const {
    for (const GameDataLocation& gameDataLocation: this->candidates()) {
        if (this->holdsZeroHourData(gameDataLocation.zeroHourPath)) {
            return gameDataLocation;
        }
    }
    return std::nullopt;
}
