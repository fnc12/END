// GeneralsX @bugfix fnc12 10/12/2026 Map links from the web: the command that opens endrts:// links starts the game the
// way the player starts it (Core/Libraries/Source/EndLinks/include/end_links/map_link_start_command.h). The owner's
// game opened by a link ran without his launcher's user data folder and read another Options.ini (4:3, black bars).

#include "end_links/map_link_start_command.h"

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <string>
#include <vector>

using end_links::GameStart;
using end_links::MapLinkStartCommand;
using Arguments = std::vector<std::string>;

TEST_CASE("A bare start gives a bare link command", "[end_links]") {
    const MapLinkStartCommand mapLinkStartCommand;
    CHECK(mapLinkStartCommand.arguments(GameStart{}) == Arguments{});
    CHECK(mapLinkStartCommand.windowsCommand("D:\\END\\Game\\END.exe", Arguments{}) ==
          "\"D:\\END\\Game\\END.exe\" \"%1\"");
}

TEST_CASE("The launcher's folders reach a start by a link as arguments", "[end_links]") {
    // The owner's D:\END\Zero Hour.cmd: GENERALSX_USER_DATA_DIR and CNC_GENERALS_ZH_PATH, then the exe.
    GameStart gameStart;
    gameStart.environment = {{"GENERALSX_USER_DATA_DIR", "D:\\END\\UserData"},
                             {"CNC_GENERALS_ZH_PATH", "D:\\Games\\Command and Conquer Generals Zero Hour"}};
    const MapLinkStartCommand mapLinkStartCommand;
    const std::optional<Arguments> arguments = mapLinkStartCommand.arguments(gameStart);
    REQUIRE(arguments.has_value());
    CHECK(*arguments == Arguments{"-userDataDir",
                                  "D:\\END\\UserData",
                                  "-assetPath",
                                  "D:\\Games\\Command and Conquer Generals Zero Hour"});
    CHECK(mapLinkStartCommand.windowsCommand("D:\\END\\Game\\END.exe", *arguments) ==
          "\"D:\\END\\Game\\END.exe\" -userDataDir D:\\END\\UserData -assetPath "
          "\"D:\\Games\\Command and Conquer Generals Zero Hour\" \"%1\"");
}

TEST_CASE("The Generals folder and the older variables count too", "[end_links]") {
    GameStart gameStart;
    gameStart.environment = {{"GENERALSX_ASSET_PATH", "C:\\ZH"}, {"CNC_GENERALS_INSTALLPATH", "C:\\Generals"}};
    CHECK(MapLinkStartCommand().arguments(gameStart) ==
          Arguments{"-assetPath", "C:\\ZH", "-generalsAssetPath", "C:\\Generals"});
    // The game reads CNC_GENERALS_ZH_PATH before GENERALSX_ASSET_PATH, so does the command.
    gameStart.environment["CNC_GENERALS_ZH_PATH"] = "C:\\Steam\\ZH";
    CHECK(MapLinkStartCommand().arguments(gameStart) ==
          Arguments{"-assetPath", "C:\\Steam\\ZH", "-generalsAssetPath", "C:\\Generals"});
    // An empty variable chooses nothing.
    CHECK(MapLinkStartCommand().arguments(GameStart{{}, {{"GENERALSX_USER_DATA_DIR", ""}}}) == Arguments{});
}

TEST_CASE("The start's own folder and settings are kept, the link is not", "[end_links]") {
    GameStart gameStart;
    gameStart.arguments = {"-win",
                           "--XRES",
                           "1920",
                           "-yres",
                           "1080",
                           "-onlineServer",
                           "ws://127.0.0.1:8080/relay",
                           "-userDataDir",
                           "E:\\Profile",
                           "-mod",
                           "Shockwave",
                           "-QuickStart",
                           "endrts://map/fnc12/hormuz"};
    gameStart.environment = {{"GENERALSX_USER_DATA_DIR", "D:\\END\\UserData"}, {"CNC_GENERALS_ZH_PATH", "D:\\ZH"}};
    // -userDataDir of the start wins over the variable (the game applies arguments over variables).
    CHECK(MapLinkStartCommand().arguments(gameStart) == Arguments{"-assetPath",
                                                                  "D:\\ZH",
                                                                  "-win",
                                                                  "-xres",
                                                                  "1920",
                                                                  "-yres",
                                                                  "1080",
                                                                  "-onlineServer",
                                                                  "ws://127.0.0.1:8080/relay",
                                                                  "-userDataDir",
                                                                  "E:\\Profile",
                                                                  "-mod",
                                                                  "Shockwave",
                                                                  "-quickstart"});
    // A start by such a link writes the same command again.
    const Arguments linkArguments = *MapLinkStartCommand().arguments(gameStart);
    GameStart linkStart;
    linkStart.arguments = linkArguments;
    linkStart.arguments.push_back("endrts://map/fnc12/hormuz");
    CHECK(MapLinkStartCommand().arguments(linkStart) == linkArguments);
}

TEST_CASE("A tool's or a test's start leaves the link command alone", "[end_links]") {
    const MapLinkStartCommand mapLinkStartCommand;
    GameStart gameStart;
    // The END Editor's Play: a throwaway user data folder and -testMap.
    gameStart.environment = {{"GENERALSX_USER_DATA_DIR", "C:\\Users\\a\\AppData\\Local\\Temp\\play"}};
    gameStart.arguments = {"-testMap", "C:\\maps\\hormuz.endmap", "-testMapFaction", "USA"};
    CHECK_FALSE(mapLinkStartCommand.arguments(gameStart).has_value());
    for (const Arguments& arguments: {Arguments{"-headless", "-replay", "a.rep"},
                                      Arguments{"-noaudio"},
                                      Arguments{"-win", "-campaignTest"},
                                      Arguments{"-xres"},
                                      Arguments{"something"}}) {
        CHECK_FALSE(mapLinkStartCommand.arguments(GameStart{arguments, {}}).has_value());
    }
}

TEST_CASE("Arguments are quoted as the C runtime reads them back", "[end_links]") {
    const MapLinkStartCommand mapLinkStartCommand;
    CHECK(mapLinkStartCommand.windowsQuoted("-win") == "-win");
    CHECK(mapLinkStartCommand.windowsQuoted("D:\\END\\UserData\\") == "D:\\END\\UserData\\");
    CHECK(mapLinkStartCommand.windowsQuoted("") == "\"\"");
    CHECK(mapLinkStartCommand.windowsQuoted("C:\\Program Files\\END") == "\"C:\\Program Files\\END\"");
    // A backslash before the closing quote would escape it: doubled.
    CHECK(mapLinkStartCommand.windowsQuoted("C:\\My Games\\") == "\"C:\\My Games\\\\\"");
    CHECK(mapLinkStartCommand.windowsQuoted("say \"hi\"") == "\"say \\\"hi\\\"\"");
    CHECK(mapLinkStartCommand.windowsQuoted("a\\\"b c") == "\"a\\\\\\\"b c\"");
    // UTF-8 (a Cyrillic Documents folder) passes as it is: the game runs with the UTF-8 code page.
    CHECK(mapLinkStartCommand.windowsQuoted("C:\\Users\\fnc12\\OneDrive\\\xD0\x94\xD0\xBE\xD0\xBA") ==
          "C:\\Users\\fnc12\\OneDrive\\\xD0\x94\xD0\xBE\xD0\xBA");
}

TEST_CASE("The variables the command reads", "[end_links]") {
    const std::vector<std::string_view> variables = MapLinkStartCommand().environmentVariables();
    CHECK(variables == std::vector<std::string_view>{"GENERALSX_USER_DATA_DIR",
                                                     "CNC_GENERALS_ZH_PATH",
                                                     "GENERALSX_ASSET_PATH",
                                                     "CNC_ZH_INSTALLPATH",
                                                     "CNC_GENERALS_PATH",
                                                     "GENERALSX_GENERALS_ASSET_PATH",
                                                     "CNC_GENERALS_INSTALLPATH"});
}
