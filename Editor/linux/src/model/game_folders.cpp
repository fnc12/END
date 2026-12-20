#include "model/game_folders.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace end_editor::client {

    namespace {
        constexpr std::string_view zeroHourSteamApp = "2732960";
        constexpr std::string_view generalsSteamApp = "2229870";

        std::string fileText(const std::filesystem::path& file) {
            std::ifstream stream(file, std::ios::binary);
            std::ostringstream text;
            text << stream.rdbuf();
            return text.str();
        }

        std::string lower(std::string_view text) {
            std::string result(text);
            std::transform(result.begin(), result.end(), result.begin(), [](unsigned char character) {
                return char(std::tolower(character));
            });
            return result;
        }
    }

    GameFolders::GameFolders(std::filesystem::path home,
                             std::filesystem::path dataHome,
                             bool flatpak,
                             std::filesystem::path configHome) :
        home(std::move(home)), dataHome(std::move(dataHome)), flatpak(flatpak), configHome(std::move(configHome)) {}

    GameFolders GameFolders::fromEnvironment() {
        const char* home = std::getenv("HOME");
        const char* dataHome = std::getenv("XDG_DATA_HOME");
        const char* flatpakId = std::getenv("FLATPAK_ID");
        const char* configHome = std::getenv("XDG_CONFIG_HOME");
        return GameFolders(home ? home : "",
                           dataHome ? dataHome : "",
                           flatpakId != nullptr,
                           configHome ? configHome : "");
    }

    std::vector<std::string> GameFolders::keyValues(std::string_view text, std::string_view key) const {
        std::vector<std::string> values;
        const std::string quotedKey = "\"" + std::string(key) + "\"";
        std::size_t at = 0;
        while ((at = text.find(quotedKey, at)) != std::string_view::npos) {
            at += quotedKey.size();
            const auto open = text.find('"', at);
            if (open == std::string_view::npos) {
                break;
            }
            const auto between = text.substr(at, open - at);
            if (between.find_first_not_of(" \t") != std::string_view::npos) {
                continue;
            }
            std::string value;
            std::size_t position = open + 1;
            for (; position < text.size() && text.at(position) != '"'; ++position) {
                if (text.at(position) == '\\' && position + 1 < text.size()) {
                    ++position;
                }
                value.push_back(text.at(position));
            }
            values.push_back(std::move(value));
            at = position + 1;
        }
        return values;
    }

    std::vector<std::filesystem::path> GameFolders::steamLibraries() const {
        std::vector<std::filesystem::path> libraries;
        const std::filesystem::path steamFolders[] = {
            this->home / ".steam" / "steam",
            this->home / ".local" / "share" / "Steam",
            this->home / ".var" / "app" / "com.valvesoftware.Steam" / ".local" / "share" / "Steam",
            this->home / "snap" / "steam" / "common" / ".local" / "share" / "Steam"};
        const auto add = [&libraries](const std::filesystem::path& library) {
            std::error_code error;
            if (!std::filesystem::is_directory(library, error)) {
                return;
            }
            const auto canonical = std::filesystem::weakly_canonical(library, error);
            if (std::find(libraries.begin(), libraries.end(), canonical) == libraries.end()) {
                libraries.push_back(canonical);
            }
        };
        for (const auto& steam: steamFolders) {
            add(steam);
            const auto vdf = steam / "steamapps" / "libraryfolders.vdf";
            std::error_code error;
            if (!std::filesystem::is_regular_file(vdf, error)) {
                continue;
            }
            for (const auto& path: this->keyValues(fileText(vdf), "path")) {
                add(path);
            }
        }
        return libraries;
    }

    std::optional<std::filesystem::path> GameFolders::steamApp(std::string_view appId) const {
        for (const auto& library: this->steamLibraries()) {
            const auto manifest = library / "steamapps" / ("appmanifest_" + std::string(appId) + ".acf");
            std::error_code error;
            if (!std::filesystem::is_regular_file(manifest, error)) {
                continue;
            }
            const auto installs = this->keyValues(fileText(manifest), "installdir");
            if (installs.empty()) {
                continue;
            }
            const auto folder = library / "steamapps" / "common" / installs.front();
            if (std::filesystem::is_directory(folder, error)) {
                return folder;
            }
        }
        return std::nullopt;
    }

    bool GameFolders::hasArchives(const std::filesystem::path& folder) const {
        std::error_code error;
        if (!std::filesystem::is_directory(folder, error)) {
            return false;
        }
        for (const auto& entry: std::filesystem::directory_iterator(folder, error)) {
            if (lower(entry.path().extension().string()) == ".big") {
                return true;
            }
        }
        return false;
    }

    std::optional<std::filesystem::path> GameFolders::baseGameDirectory(const std::filesystem::path& gameDirectory,
                                                                        std::string_view chosen) const {
        std::error_code error;
        if (!chosen.empty() && std::filesystem::is_directory(std::filesystem::path(chosen), error)) {
            return std::filesystem::path(chosen);
        }
        // Steam's Zero Hour brings the base game inside it (the game takes it from there too).
        if (this->hasArchives(gameDirectory / "ZH_Generals")) {
            return gameDirectory / "ZH_Generals";
        }
        auto trimmed = gameDirectory;
        if (!trimmed.has_filename()) {
            trimmed = trimmed.parent_path();
        }
        const auto parent = trimmed.parent_path();
        for (const auto name: {"Generals", "Command and Conquer Generals"}) {
            if (this->hasArchives(parent / name)) {
                return parent / name;
            }
        }
        if (auto steam = this->steamApp(generalsSteamApp); steam && this->hasArchives(*steam)) {
            return steam;
        }
        return std::nullopt;
    }

    bool GameFolders::isZeroHour(const std::filesystem::path& gameDirectory) const {
        std::error_code error;
        if (!std::filesystem::is_directory(gameDirectory, error)) {
            return true;
        }
        bool anyArchive = false;
        for (const auto& entry: std::filesystem::directory_iterator(gameDirectory, error)) {
            const auto name = lower(entry.path().filename().string());
            if (name.ends_with(".big")) {
                anyArchive = true;
                if (name.ends_with("zh.big")) {
                    return true;
                }
            }
        }
        return !anyArchive;
    }

    std::filesystem::path GameFolders::endNextToEditor(const std::filesystem::path& editorFolder) const {
        std::error_code error;
        const auto game = this->flatpak ? this->home / ".local" / "share" / "flatpak" / "app" / "studio.fnc.END" /
                                              "current" / "active" / "files" / "bin"
                                        : editorFolder.parent_path() / "Game";
        return std::filesystem::is_directory(game, error) ? game : std::filesystem::path();
    }

    std::filesystem::path GameFolders::userMapsFolder(const std::filesystem::path& gameDirectory) const {
        // GlobalData's user data folder on Linux: $XDG_DATA_HOME (or ~/.local/share)/GeneralsX/GeneralsZH. In the
        // editor's Flatpak $XDG_DATA_HOME is its own: the game's is the END Flatpak's data folder.
        std::filesystem::path data = this->dataHome;
        if (this->flatpak) {
            data = this->home / ".var" / "app" / "studio.fnc.END" / "data";
        } else if (data.empty()) {
            data = this->home / ".local" / "share";
        }
        return data / "GeneralsX" / (this->isZeroHour(gameDirectory) ? "GeneralsZH" : "Generals") / "Maps";
    }

    std::optional<std::filesystem::path> GameFolders::initialGameDirectory(std::string_view lastGameDirectory) const {
        std::error_code error;
        if (!lastGameDirectory.empty() &&
            std::filesystem::is_directory(std::filesystem::path(lastGameDirectory), error)) {
            return std::filesystem::path(lastGameDirectory);
        }
        if (auto remembered = this->rememberedGameDirectory()) {
            return remembered;
        }
        const auto generalsX = this->home / "GeneralsX" / "GeneralsZH";
        if (this->hasArchives(generalsX)) {
            return generalsX;
        }
        return this->steamApp(zeroHourSteamApp);
    }

    std::optional<std::filesystem::path> GameFolders::rememberedGameDirectory() const {
        // Inside the editor's Flatpak $XDG_CONFIG_HOME is the editor's own: the native game's is ~/.config.
        const auto nativeConfig = this->flatpak || this->configHome.empty() ? this->home / ".config" : this->configHome;
        const std::filesystem::path settingsFiles[] = {nativeConfig / "END" / "Settings.ini",
                                                       this->home / ".var" / "app" / "studio.fnc.END" / "config" /
                                                           "END" / "Settings.ini"};
        for (const auto& settingsFile: settingsFiles) {
            std::error_code error;
            if (!std::filesystem::is_regular_file(settingsFile, error)) {
                continue;
            }
            const auto path = this->zeroHourPathInSettings(fileText(settingsFile));
            if (path && this->hasArchives(*path)) {
                return std::filesystem::path(*path);
            }
        }
        return std::nullopt;
    }

    std::optional<std::string> GameFolders::zeroHourPathInSettings(std::string_view settingsText) const {
        const auto trimmed = [](std::string_view text) {
            const auto first = text.find_first_not_of(" \t\r");
            if (first == std::string_view::npos) {
                return std::string_view();
            }
            return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
        };
        bool inGameData = false;
        while (!settingsText.empty()) {
            const auto lineEnd = settingsText.find('\n');
            const auto line = trimmed(settingsText.substr(0, lineEnd));
            settingsText.remove_prefix(lineEnd == std::string_view::npos ? settingsText.size() : lineEnd + 1);
            if (line.size() >= 2 && line.front() == '[' && line.back() == ']') {
                inGameData = lower(trimmed(line.substr(1, line.size() - 2))) == "gamedata";
                continue;
            }
            const auto equals = line.find('=');
            if (inGameData && equals != std::string_view::npos &&
                lower(trimmed(line.substr(0, equals))) == "zerohourpath") {
                const auto value = trimmed(line.substr(equals + 1));
                if (!value.empty()) {
                    return std::string(value);
                }
            }
        }
        return std::nullopt;
    }
}
