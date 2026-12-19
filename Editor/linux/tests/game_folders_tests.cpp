#include "model/game_folders.h"

#include <catch2/catch_test_macros.hpp>

#include <fstream>
#include <random>

using namespace end_editor::client;

namespace {
    // A folder of the test's own, removed with it.
    class Scratch {
      public:
        Scratch() {
            std::random_device device;
            this->folder =
                std::filesystem::temp_directory_path() / ("end-editor-linux-tests-" + std::to_string(device()));
            std::filesystem::create_directories(this->folder);
        }

        ~Scratch() {
            std::error_code error;
            std::filesystem::remove_all(this->folder, error);
        }

        void file(const std::filesystem::path& relative, std::string_view text = "") const {
            std::filesystem::create_directories((this->folder / relative).parent_path());
            std::ofstream(this->folder / relative) << text;
        }

        std::filesystem::path folder;
    };
}

TEST_CASE("Valve's KeyValues values are read by key", "[folders]") {
    const GameFolders gameFolders("/home/me", "", false);
    const auto values =
        gameFolders.keyValues("\"libraryfolders\"\n{\n \"0\"\n {\n  \"path\"\t\t\"/home/me/.local/share/Steam\"\n }\n"
                              " \"1\"\n {\n  \"path\"\t\t\"/mnt/games/Steam \\\"Library\\\"\"\n }\n}\n",
                              "path");
    REQUIRE(values.size() == 2);
    CHECK(values.at(0) == "/home/me/.local/share/Steam");
    CHECK(values.at(1) == "/mnt/games/Steam \"Library\"");
    CHECK(gameFolders.keyValues("\"installdir\" \"Command & Conquer Generals - Zero Hour\"", "installdir").at(0) ==
          "Command & Conquer Generals - Zero Hour");
}

TEST_CASE("the game's user Maps folder is where the Linux build looks", "[folders]") {
    const Scratch scratch;
    scratch.file("ZeroHour/INIZH.big");
    scratch.file("Base/INI.big");
    CHECK(GameFolders("/home/me", "", false).userMapsFolder(scratch.folder / "ZeroHour") ==
          "/home/me/.local/share/GeneralsX/GeneralsZH/Maps");
    CHECK(GameFolders("/home/me", "/data", false).userMapsFolder(scratch.folder / "ZeroHour") ==
          "/data/GeneralsX/GeneralsZH/Maps");
    CHECK(GameFolders("/home/me", "/data", false).userMapsFolder(scratch.folder / "Base") ==
          "/data/GeneralsX/Generals/Maps");
    // In the editor's Flatpak: the END Flatpak's data folder.
    CHECK(GameFolders("/home/me", "/home/me/.var/app/studio.fnc.END.Editor/data", true)
              .userMapsFolder(scratch.folder / "ZeroHour") ==
          "/home/me/.var/app/studio.fnc.END/data/GeneralsX/GeneralsZH/Maps");
}

TEST_CASE("END next to the editor is the release's Game folder or the END Flatpak", "[folders]") {
    const Scratch scratch;
    const auto& root = scratch.folder;
    scratch.file("END/Game/EndMaps.big");
    scratch.file("END/Editor/end-editor");
    const GameFolders native(root / "home", "", false);
    CHECK(native.endNextToEditor(root / "END" / "Editor") == root / "END" / "Game");
    CHECK(native.endNextToEditor(root / "elsewhere" / "Editor").empty());
    scratch.file("home/.local/share/flatpak/app/studio.fnc.END/current/active/files/bin/EndMaps.big");
    const GameFolders flatpak(root / "home", "", true);
    CHECK(flatpak.endNextToEditor("/app/bin") == root / "home" / ".local" / "share" / "flatpak" / "app" /
                                                     "studio.fnc.END" / "current" / "active" / "files" / "bin");
}

TEST_CASE("the base Generals folder and the first game folder are found", "[folders]") {
    const Scratch scratch;
    scratch.file("GeneralsX/GeneralsZH/INIZH.big");
    scratch.file("GeneralsX/Generals/INI.big");
    const GameFolders gameFolders(scratch.folder, "", false);
    const auto zeroHour = scratch.folder / "GeneralsX" / "GeneralsZH";
    CHECK(gameFolders.baseGameDirectory(zeroHour, "") == scratch.folder / "GeneralsX" / "Generals");
    CHECK(gameFolders.baseGameDirectory(zeroHour, scratch.folder.string()) == scratch.folder);
    CHECK(gameFolders.isZeroHour(zeroHour));
    CHECK_FALSE(gameFolders.isZeroHour(scratch.folder / "GeneralsX" / "Generals"));
    CHECK(gameFolders.initialGameDirectory("") == zeroHour);
    CHECK(gameFolders.initialGameDirectory(scratch.folder.string()) == scratch.folder);
}

TEST_CASE("Steam's Zero Hour is found through its library folders", "[folders]") {
    const Scratch scratch;
    const auto library = scratch.folder / "games" / "SteamLibrary";
    scratch.file(".steam/steam/steamapps/libraryfolders.vdf",
                 "\"libraryfolders\" { \"0\" { \"path\" \"" + library.string() + "\" } }");
    scratch.file("games/SteamLibrary/steamapps/appmanifest_2732960.acf",
                 "\"AppState\" { \"installdir\" \"Zero Hour\" }");
    scratch.file("games/SteamLibrary/steamapps/common/Zero Hour/INIZH.big");
    const GameFolders gameFolders(scratch.folder, "", false);
    const auto found = gameFolders.steamApp("2732960");
    REQUIRE(found);
    CHECK(std::filesystem::equivalent(*found, library / "steamapps" / "common" / "Zero Hour"));
    CHECK_FALSE(gameFolders.steamApp("1"));
}

TEST_CASE("END's Settings.ini says where Zero Hour is", "[folders]") {
    const GameFolders gameFolders("/home/me", "", false);
    CHECK(gameFolders.zeroHourPathInSettings("[GameData]\nZeroHourPath=/games/Zero Hour\n") == "/games/Zero Hour");
    CHECK(gameFolders.zeroHourPathInSettings(
              "[Other]\nZeroHourPath=/x\r\n[ gamedata ]\r\n zerohourpath = /games/ZH \r\n") == "/games/ZH");
    CHECK_FALSE(gameFolders.zeroHourPathInSettings("[Other]\nZeroHourPath=/x\n"));
    CHECK_FALSE(gameFolders.zeroHourPathInSettings("[GameData]\nZeroHourPath=\n"));
}

TEST_CASE("the folder END remembers is opened first, the native game's or the END Flatpak's", "[folders]") {
    const Scratch scratch;
    scratch.file("Games/Zero Hour/INIZH.big");
    scratch.file("GeneralsX/GeneralsZH/INIZH.big");
    const auto games = scratch.folder / "Games" / "Zero Hour";
    // The END Flatpak's settings, seen from the editor's Flatpak and from a native editor.
    scratch.file(".var/app/studio.fnc.END/config/END/Settings.ini",
                 "[GameData]\nZeroHourPath=" + games.string() + "\n");
    CHECK(GameFolders(scratch.folder, "", true, scratch.folder / ".var/app/studio.fnc.END.Editor/config")
              .initialGameDirectory("") == games);
    CHECK(GameFolders(scratch.folder, "", false).initialGameDirectory("") == games);
    // The last folder of the editor still comes first.
    CHECK(GameFolders(scratch.folder, "", false).initialGameDirectory(scratch.folder.string()) == scratch.folder);
    // A remembered folder without archives does not count.
    scratch.file(".var/app/studio.fnc.END/config/END/Settings.ini", "[GameData]\nZeroHourPath=/nowhere\n");
    CHECK(GameFolders(scratch.folder, "", false).initialGameDirectory("") ==
          scratch.folder / "GeneralsX" / "GeneralsZH");
    // The native game's settings in $XDG_CONFIG_HOME.
    scratch.file("config/END/Settings.ini", "[GameData]\nZeroHourPath=" + games.string() + "\n");
    CHECK(GameFolders(scratch.folder, "", false, scratch.folder / "config").rememberedGameDirectory() == games);
}

TEST_CASE("Steam's Zero Hour brings the base game inside it", "[folders]") {
    const Scratch scratch;
    scratch.file("Zero Hour/INIZH.big");
    scratch.file("Zero Hour/ZH_Generals/INI.big");
    scratch.file("Generals/INI.big");
    const GameFolders gameFolders(scratch.folder, "", false);
    CHECK(gameFolders.baseGameDirectory(scratch.folder / "Zero Hour", "") ==
          scratch.folder / "Zero Hour" / "ZH_Generals");
}
