#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor::client {

    // Where the game data and the game's user folders are on Linux: GeneralsX's own folders (~/GeneralsX), Steam's
    // libraries (native, Flatpak and snap Steam), and the game's user data folder as the Linux build finds it
    // ($XDG_DATA_HOME/GeneralsX/GeneralsZH; inside the editor's Flatpak, the END Flatpak's own data folder).
    class GameFolders {
      public:
        // `home`: the user's home folder; `dataHome`: $XDG_DATA_HOME ("" unset); `flatpak`: the editor runs in its
        // Flatpak; `configHome`: $XDG_CONFIG_HOME ("" unset; inside the editor's Flatpak it is the editor's own).
        GameFolders(std::filesystem::path home,
                    std::filesystem::path dataHome,
                    bool flatpak,
                    std::filesystem::path configHome = {});

        // The folders of this process's environment.
        static GameFolders fromEnvironment();

        // The Steam library folders (each libraryfolders.vdf's "path"s, the Steam folders first).
        std::vector<std::filesystem::path> steamLibraries() const;

        // The install folder of a Steam app (its appmanifest's installdir), if installed.
        std::optional<std::filesystem::path> steamApp(std::string_view appId) const;

        // The base Generals folder: the one chosen, inside the Zero Hour folder (Steam's "ZH_Generals"), next to the
        // Zero Hour folder ("Generals" or "Command and Conquer Generals"), or Steam's Generals.
        std::optional<std::filesystem::path> baseGameDirectory(const std::filesystem::path& gameDirectory,
                                                               std::string_view chosen) const;

        // Whether a game folder is Zero Hour's (it has *ZH.big archives, or none at all).
        bool isZeroHour(const std::filesystem::path& gameDirectory) const;

        // END next to the editor, where its official maps are (EndMaps.big): in the editor's Flatpak the END
        // Flatpak installed for this user (its files/bin), else the Game folder beside the editor's own folder (the
        // release's END/Game and END/Editor). Empty when there is none.
        std::filesystem::path endNextToEditor(const std::filesystem::path& editorFolder) const;

        // The game's user Maps folder: where the game finds maps saved there.
        std::filesystem::path userMapsFolder(const std::filesystem::path& gameDirectory) const;

        // The first Zero Hour folder to open: the last one, else the one END remembers (rememberedGameDirectory),
        // else ~/GeneralsX/GeneralsZH, else Steam's Zero Hour.
        std::optional<std::filesystem::path> initialGameDirectory(std::string_view lastGameDirectory) const;

        // The Zero Hour folder the game itself found or was shown and remembers in END's Settings.ini ([GameData]
        // ZeroHourPath=, Core/GameEngine/Include/Common/GameDataSettings.h): the native game's
        // ($XDG_CONFIG_HOME or ~/.config)/END/Settings.ini, the END Flatpak's ~/.var/app/studio.fnc.END/config/END/.
        // Only a folder that still has archives counts.
        std::optional<std::filesystem::path> rememberedGameDirectory() const;

        // ZeroHourPath of the [GameData] section of a Settings.ini text (section and key in any case), if any.
        std::optional<std::string> zeroHourPathInSettings(std::string_view settingsText) const;

        // A text file's "key" "value" pairs of Valve's KeyValues format: every value of that key.
        std::vector<std::string> keyValues(std::string_view text, std::string_view key) const;

      private:
        bool hasArchives(const std::filesystem::path& folder) const;

        std::filesystem::path home;
        std::filesystem::path dataHome;
        bool flatpak = false;
        std::filesystem::path configHome;
    };
}
