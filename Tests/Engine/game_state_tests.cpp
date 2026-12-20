// GameState with the folders it is given (GameStateFoldersMock): every GameState function that uses the folders, the
// calls it makes to them (exactly these, no others) and what it answers. Where save files are put and read, and how a
// map's path becomes the portable path a save file and a network game hold, and back.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/GameState.h"
#include "Lib/PathUtil.h"

#include "GameStateFoldersMock.h"
#include "TemporaryFile.h"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace {
    using Call = GameStateFoldersMock::Call;
    using GetSaveDirectoryCall = GameStateFoldersMock::GetSaveDirectoryCall;
    using GetMapDirectoryCall = GameStateFoldersMock::GetMapDirectoryCall;
    using GetUserMapDirectoryCall = GameStateFoldersMock::GetUserMapDirectoryCall;
    using IsPathInDirectoryCall = GameStateFoldersMock::IsPathInDirectoryCall;

    // A root that never exists on disk with the parts joined by the platform's separator: "c:\endtest\..." on
    // Windows, "/endtest/..." elsewhere. All lower case: on Windows GameState lowers the real map paths it makes.
    std::string nativePath(std::initializer_list<std::string_view> parts) {
#ifdef _WIN32
        std::string path = "c:\\endtest";
#else
        std::string path = "/endtest";
#endif
        for (const std::string_view part: parts) {
            path.push_back(getNativePathSeparator());
            path.append(part);
        }
        return path;
    }

    // The folders of a player: save files in <root>/userdata/save/, the game's maps in <root>/maps, the player's in
    // <root>/userdata/maps (the map folders without a trailing separator, as MapCache gives them).
    GameStateFoldersMock makeGameStateFoldersMock() {
        GameStateFoldersMock gameStateFoldersMock;
        gameStateFoldersMock.saveDirectory = nativePath({"userdata", "save", ""});
        gameStateFoldersMock.mapDirectory = nativePath({"maps"});
        gameStateFoldersMock.userMapDirectory = nativePath({"userdata", "maps"});
        return gameStateFoldersMock;
    }

    std::string text(const AsciiString& asciiString) {
        return asciiString.str();
    }

    AsciiString ascii(const std::string& text) {
        return AsciiString(text.c_str());
    }
}

TEST_CASE("Making a GameState asks its folders nothing", "[engine][gamestate]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);

    CHECK(gameStateFoldersMock.calls.empty());
}

TEST_CASE("getSaveDirectory is the folders' save directory", "[engine][gamestate]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);

    CHECK(text(gameState.getSaveDirectory()) == gameStateFoldersMock.saveDirectory);
    const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}};
    CHECK(gameStateFoldersMock.calls == expectedCalls);
}

TEST_CASE("getFilePathInSaveDirectory puts the file in the save directory", "[engine][gamestate]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);

    CHECK(text(gameState.getFilePathInSaveDirectory("00000001.sav")) ==
          nativePath({"userdata", "save", "00000001.sav"}));
    const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}};
    CHECK(gameStateFoldersMock.calls == expectedCalls);
}

TEST_CASE("getSaveGamePathForRead finds a file name in the save directory", "[engine][gamestate]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);

    CHECK(text(gameState.getSaveGamePathForRead("00000001.sav")) == nativePath({"userdata", "save", "00000001.sav"}));
    const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}};
    CHECK(gameStateFoldersMock.calls == expectedCalls);
}

TEST_CASE("getSaveGamePathForRead reads an absolute path where it is", "[engine][gamestate]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);
    // The replay's start save, -loadSaveGame with a path.
    const std::string elsewhere = nativePath({"replays", "start.sav"});

    CHECK(text(gameState.getSaveGamePathForRead(ascii(elsewhere))) == elsewhere);
    CHECK(gameStateFoldersMock.calls.empty());
}

TEST_CASE("isInSaveDirectory asks the folders whether the path is in the save directory", "[engine][gamestate]") {
    GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const std::string saveFile = nativePath({"userdata", "save", "00000001.sav"});
    const std::vector<Call> expectedCalls{GetSaveDirectoryCall{},
                                          IsPathInDirectoryCall{saveFile, gameStateFoldersMock.saveDirectory}};

    SECTION("in it") {
        gameStateFoldersMock.isPathInDirectoryResult = true;
        const GameState gameState(gameStateFoldersMock);

        CHECK(gameState.isInSaveDirectory(ascii(saveFile)));
        CHECK(gameStateFoldersMock.calls == expectedCalls);
    }

    SECTION("not in it") {
        gameStateFoldersMock.isPathInDirectoryResult = false;
        const GameState gameState(gameStateFoldersMock);

        CHECK_FALSE(gameState.isInSaveDirectory(ascii(saveFile)));
        CHECK(gameStateFoldersMock.calls == expectedCalls);
    }
}

TEST_CASE("realMapPathToPortableMapPath: a map in the save directory is under save", "[engine][gamestate]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);

    CHECK(text(gameState.realMapPathToPortableMapPath(ascii(nativePath({"userdata", "save", "Scratch.map"})))) ==
          "save\\scratch.map");
    const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}};
    CHECK(gameStateFoldersMock.calls == expectedCalls);
}

TEST_CASE("realMapPathToPortableMapPath: a map of the game is under maps", "[engine][gamestate]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);
    const std::string gameMap = nativePath({"maps", "Alpine Assault", "Alpine Assault.map"});

    CHECK(text(gameState.realMapPathToPortableMapPath(ascii(gameMap))) == "maps\\alpine assault\\alpine assault.map");
    const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}, GetMapDirectoryCall{}};
    CHECK(gameStateFoldersMock.calls == expectedCalls);
}

TEST_CASE("realMapPathToPortableMapPath: a map of the player is under userdata\\maps", "[engine][gamestate]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);
    const std::string playerMap = nativePath({"userdata", "maps", "Hormuz", "Hormuz.map"});

    CHECK(text(gameState.realMapPathToPortableMapPath(ascii(playerMap))) == "userdata\\maps\\hormuz\\hormuz.map");
    const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}, GetMapDirectoryCall{}, GetUserMapDirectoryCall{}};
    CHECK(gameStateFoldersMock.calls == expectedCalls);
}

// The branches below end in DEBUG_CRASH ("this is impossible", "File not found"), which stops a build with debug
// crashes (RTS_DEBUG); the game's and CI's builds have none, and there the branch goes on as tested here.
#ifndef DEBUG_CRASHING
TEST_CASE("realMapPathToPortableMapPath: a map in none of the folders keeps its path", "[engine][gamestate]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);
    const std::string strayMap = nativePath({"downloads", "Stray.map"});
    std::string expectedPath = strayMap;
    normalizePathSeparatorsToPortable(expectedPath);
    for (char& character: expectedPath) {
        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    }

    CHECK(text(gameState.realMapPathToPortableMapPath(ascii(strayMap))) == expectedPath);
    const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}, GetMapDirectoryCall{}, GetUserMapDirectoryCall{}};
    CHECK(gameStateFoldersMock.calls == expectedCalls);
}

TEST_CASE("portableMapPathToRealMapPath: a path under none of the portable roots has no real path",
          "[engine][gamestate]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);

    CHECK(gameState.portableMapPathToRealMapPath("downloads\\stray.map").isEmpty());
    CHECK(gameStateFoldersMock.calls.empty());
}

TEST_CASE("doesSaveGameExist: a missing save file does not exist", "[engine][gamestate]") {
    const TemporaryFile missingSaveFile("game_state_missing.sav");
    GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    GameState gameState(gameStateFoldersMock);

    CHECK_FALSE(gameState.doesSaveGameExist(ascii(missingSaveFile.path())));
    CHECK(gameStateFoldersMock.calls.empty());
}
#endif

TEST_CASE("portableMapPathToRealMapPath: save is the save directory, checked to hold the map", "[engine][gamestate]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);
    const std::string realPath = nativePath({"userdata", "save", "scratch.map"});

    CHECK(text(gameState.portableMapPathToRealMapPath("save\\scratch.map")) == realPath);
    const std::vector<Call> expectedCalls{GetSaveDirectoryCall{},
                                          IsPathInDirectoryCall{realPath, gameStateFoldersMock.saveDirectory}};
    CHECK(gameStateFoldersMock.calls == expectedCalls);
}

TEST_CASE("portableMapPathToRealMapPath: maps is the game's map directory, checked to hold the map",
          "[engine][gamestate]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);
    const std::string mapDirectory = gameStateFoldersMock.mapDirectory + getNativePathSeparator();

    CHECK(text(gameState.portableMapPathToRealMapPath("maps\\alpine assault\\alpine assault.map")) ==
          nativePath({"maps", "alpine assault", "alpine assault.map"}));
    // The path is checked before its separators are made the platform's.
    const std::vector<Call> expectedCalls{
        GetMapDirectoryCall{},
        IsPathInDirectoryCall{mapDirectory + "alpine assault\\alpine assault.map", mapDirectory}};
    CHECK(gameStateFoldersMock.calls == expectedCalls);
}

TEST_CASE("portableMapPathToRealMapPath: userdata\\maps is the player's map directory, checked to hold the map",
          "[engine][gamestate]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);
    const std::string userMapDirectory = gameStateFoldersMock.userMapDirectory + getNativePathSeparator();

    CHECK(text(gameState.portableMapPathToRealMapPath("userdata\\maps\\hormuz\\hormuz.map")) ==
          nativePath({"userdata", "maps", "hormuz", "hormuz.map"}));
    const std::vector<Call> expectedCalls{
        GetUserMapDirectoryCall{},
        IsPathInDirectoryCall{userMapDirectory + "hormuz\\hormuz.map", userMapDirectory}};
    CHECK(gameStateFoldersMock.calls == expectedCalls);
}

TEST_CASE("portableMapPathToRealMapPath: a path the folders say leaves its directory has no real path",
          "[engine][gamestate]") {
    GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    gameStateFoldersMock.isPathInDirectoryResult = false;
    const GameState gameState(gameStateFoldersMock);

    CHECK(gameState.portableMapPathToRealMapPath("save\\..").isEmpty());
    const std::vector<Call> expectedCalls{
        GetSaveDirectoryCall{},
        IsPathInDirectoryCall{gameStateFoldersMock.saveDirectory + "..", gameStateFoldersMock.saveDirectory}};
    CHECK(gameStateFoldersMock.calls == expectedCalls);
}

TEST_CASE("A map path made portable and back is the map's path", "[engine][gamestate]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);

    for (const std::string& realPath: {nativePath({"userdata", "save", "scratch.map"}),
                                       nativePath({"maps", "alpine assault", "alpine assault.map"}),
                                       nativePath({"userdata", "maps", "hormuz", "hormuz.map"})}) {
        CHECK(text(gameState.portableMapPathToRealMapPath(gameState.realMapPathToPortableMapPath(ascii(realPath)))) ==
              realPath);
    }
}

TEST_CASE("doesSaveGameExist: a save file in the save directory exists by its name", "[engine][gamestate]") {
    const TemporaryFile saveFile("game_state_exists.sav");
    std::ofstream(saveFile.path()) << "save";
    GameStateFoldersMock gameStateFoldersMock;
    const std::filesystem::path saveFilePath(saveFile.path());
    gameStateFoldersMock.saveDirectory = saveFilePath.parent_path().string() + getNativePathSeparator();
    GameState gameState(gameStateFoldersMock);

    CHECK(gameState.doesSaveGameExist(ascii(saveFilePath.filename().string())));
    const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}};
    CHECK(gameStateFoldersMock.calls == expectedCalls);
}

TEST_CASE("doesSaveGameExist: a save file given by its absolute path exists", "[engine][gamestate]") {
    const TemporaryFile saveFile("game_state_absolute.sav");
    std::ofstream(saveFile.path()) << "save";
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    GameState gameState(gameStateFoldersMock);

    CHECK(gameState.doesSaveGameExist(ascii(saveFile.path())));
    CHECK(gameStateFoldersMock.calls.empty());
}
