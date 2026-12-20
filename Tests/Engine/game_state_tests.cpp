// GameState with the folders it is given (GameStateFoldersMock): one test case per GameState function that uses the
// folders, a section per branch: the calls it makes to them (exactly these, no others) and what it answers. Where save
// files are put and read, and how a map's path becomes the portable path a save file and a network game hold, and back.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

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

TEST_CASE("GameState", "[constructor]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();

    const GameState gameState(gameStateFoldersMock);

    CHECK(gameStateFoldersMock.calls.empty());
}

TEST_CASE("GameState", "[getSaveDirectory]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);

    const AsciiString saveDirectory = gameState.getSaveDirectory();

    const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}};
    CHECK(gameStateFoldersMock.calls == expectedCalls);
    CHECK(text(saveDirectory) == gameStateFoldersMock.saveDirectory);
}

TEST_CASE("GameState", "[getFilePathInSaveDirectory]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);

    const AsciiString filePath = gameState.getFilePathInSaveDirectory("00000001.sav");

    const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}};
    CHECK(gameStateFoldersMock.calls == expectedCalls);
    CHECK(text(filePath) == nativePath({"userdata", "save", "00000001.sav"}));
}

TEST_CASE("GameState", "[getSaveGamePathForRead]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);

    SECTION("a file name is in the save directory") {
        const AsciiString path = gameState.getSaveGamePathForRead("00000001.sav");

        const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}};
        CHECK(gameStateFoldersMock.calls == expectedCalls);
        CHECK(text(path) == nativePath({"userdata", "save", "00000001.sav"}));
    }

    SECTION("an absolute path is read where it is") {
        // The replay's start save, -loadSaveGame with a path.
        const std::string elsewhere = nativePath({"replays", "start.sav"});

        const AsciiString path = gameState.getSaveGamePathForRead(ascii(elsewhere));

        CHECK(gameStateFoldersMock.calls.empty());
        CHECK(text(path) == elsewhere);
    }
}

TEST_CASE("GameState", "[isInSaveDirectory]") {
    GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    // The folders decide; GameState answers what they say.
    gameStateFoldersMock.isPathInDirectoryResult = GENERATE(true, false);
    const GameState gameState(gameStateFoldersMock);
    const std::string saveFile = nativePath({"userdata", "save", "00000001.sav"});

    const Bool inSaveDirectory = gameState.isInSaveDirectory(ascii(saveFile));

    const std::vector<Call> expectedCalls{GetSaveDirectoryCall{},
                                          IsPathInDirectoryCall{saveFile, gameStateFoldersMock.saveDirectory}};
    CHECK(gameStateFoldersMock.calls == expectedCalls);
    CHECK(static_cast<bool>(inSaveDirectory) == gameStateFoldersMock.isPathInDirectoryResult);
}

TEST_CASE("GameState", "[realMapPathToPortableMapPath]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);

    SECTION("a map in the save directory is under save") {
        const AsciiString portablePath =
            gameState.realMapPathToPortableMapPath(ascii(nativePath({"userdata", "save", "Scratch.map"})));

        const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}};
        CHECK(gameStateFoldersMock.calls == expectedCalls);
        CHECK(text(portablePath) == "save\\scratch.map");
    }

    SECTION("a map of the game is under maps") {
        const AsciiString portablePath =
            gameState.realMapPathToPortableMapPath(ascii(nativePath({"maps", "Alpine Assault", "Alpine Assault.map"})));

        const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}, GetMapDirectoryCall{}};
        CHECK(gameStateFoldersMock.calls == expectedCalls);
        CHECK(text(portablePath) == "maps\\alpine assault\\alpine assault.map");
    }

    SECTION("a map of the player is under userdata\\maps") {
        const AsciiString portablePath =
            gameState.realMapPathToPortableMapPath(ascii(nativePath({"userdata", "maps", "Hormuz", "Hormuz.map"})));

        const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}, GetMapDirectoryCall{}, GetUserMapDirectoryCall{}};
        CHECK(gameStateFoldersMock.calls == expectedCalls);
        CHECK(text(portablePath) == "userdata\\maps\\hormuz\\hormuz.map");
    }

    // This branch ends in DEBUG_CRASH ("this is impossible"), which stops a build with debug crashes (RTS_DEBUG); the
    // game's and CI's builds have none, and there the branch goes on as tested here.
#ifndef DEBUG_CRASHING
    SECTION("a map in none of the folders keeps its path, lower case with portable separators") {
        const std::string strayMap = nativePath({"downloads", "Stray.map"});
        std::string expectedPath = strayMap;
        normalizePathSeparatorsToPortable(expectedPath);
        for (char& character: expectedPath) {
            character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
        }

        const AsciiString portablePath = gameState.realMapPathToPortableMapPath(ascii(strayMap));

        const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}, GetMapDirectoryCall{}, GetUserMapDirectoryCall{}};
        CHECK(gameStateFoldersMock.calls == expectedCalls);
        CHECK(text(portablePath) == expectedPath);
    }
#endif
}

TEST_CASE("GameState", "[portableMapPathToRealMapPath]") {
    GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const std::string saveDirectory = gameStateFoldersMock.saveDirectory;
    const std::string mapDirectory = gameStateFoldersMock.mapDirectory + getNativePathSeparator();
    const std::string userMapDirectory = gameStateFoldersMock.userMapDirectory + getNativePathSeparator();

    SECTION("save is the save directory, checked to hold the map") {
        const GameState gameState(gameStateFoldersMock);

        const AsciiString realPath = gameState.portableMapPathToRealMapPath("save\\scratch.map");

        const std::vector<Call> expectedCalls{GetSaveDirectoryCall{},
                                              IsPathInDirectoryCall{saveDirectory + "scratch.map", saveDirectory}};
        CHECK(gameStateFoldersMock.calls == expectedCalls);
        CHECK(text(realPath) == nativePath({"userdata", "save", "scratch.map"}));
    }

    SECTION("maps is the game's map directory, checked to hold the map") {
        const GameState gameState(gameStateFoldersMock);

        const AsciiString realPath = gameState.portableMapPathToRealMapPath("maps\\alpine assault\\alpine assault.map");

        // The path is checked before its separators are made the platform's.
        const std::vector<Call> expectedCalls{
            GetMapDirectoryCall{},
            IsPathInDirectoryCall{mapDirectory + "alpine assault\\alpine assault.map", mapDirectory}};
        CHECK(gameStateFoldersMock.calls == expectedCalls);
        CHECK(text(realPath) == nativePath({"maps", "alpine assault", "alpine assault.map"}));
    }

    SECTION("userdata\\maps is the player's map directory, checked to hold the map") {
        const GameState gameState(gameStateFoldersMock);

        const AsciiString realPath = gameState.portableMapPathToRealMapPath("userdata\\maps\\hormuz\\hormuz.map");

        const std::vector<Call> expectedCalls{
            GetUserMapDirectoryCall{},
            IsPathInDirectoryCall{userMapDirectory + "hormuz\\hormuz.map", userMapDirectory}};
        CHECK(gameStateFoldersMock.calls == expectedCalls);
        CHECK(text(realPath) == nativePath({"userdata", "maps", "hormuz", "hormuz.map"}));
    }

    SECTION("a path the folders say leaves its directory has no real path") {
        gameStateFoldersMock.isPathInDirectoryResult = false;
        const GameState gameState(gameStateFoldersMock);
        // Under each portable root: the portable path, the folder GameState asks for, that folder, what follows it.
        const auto [portablePath, directoryCall, directory, rest] =
            GENERATE_COPY(table<std::string, Call, std::string, std::string>({
                {"save\\..", GetSaveDirectoryCall{}, saveDirectory, ".."},
                {"maps\\alpine assault\\..", GetMapDirectoryCall{}, mapDirectory, "alpine assault\\.."},
                {"userdata\\maps\\hormuz\\..", GetUserMapDirectoryCall{}, userMapDirectory, "hormuz\\.."},
            }));

        const AsciiString realPath = gameState.portableMapPathToRealMapPath(ascii(portablePath));

        const std::vector<Call> expectedCalls{directoryCall, IsPathInDirectoryCall{directory + rest, directory}};
        CHECK(gameStateFoldersMock.calls == expectedCalls);
        CHECK(realPath.isEmpty());
    }

    // This branch ends in DEBUG_CRASH ("this is impossible"), see realMapPathToPortableMapPath.
#ifndef DEBUG_CRASHING
    SECTION("a path under none of the portable roots has no real path") {
        const GameState gameState(gameStateFoldersMock);

        const AsciiString realPath = gameState.portableMapPathToRealMapPath("downloads\\stray.map");

        CHECK(gameStateFoldersMock.calls.empty());
        CHECK(realPath.isEmpty());
    }
#endif
}

TEST_CASE("GameState", "[doesSaveGameExist]") {
    const TemporaryFile saveFile("game_state_exists.sav");
    const std::filesystem::path saveFilePath(saveFile.path());
    GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    gameStateFoldersMock.saveDirectory = saveFilePath.parent_path().string() + getNativePathSeparator();

    SECTION("a save file in the save directory exists by its name") {
        std::ofstream(saveFile.path()) << "save";
        GameState gameState(gameStateFoldersMock);

        const Bool exists = gameState.doesSaveGameExist(ascii(saveFilePath.filename().string()));

        const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}};
        CHECK(gameStateFoldersMock.calls == expectedCalls);
        CHECK(exists);
    }

    SECTION("a save file given by its absolute path exists") {
        std::ofstream(saveFile.path()) << "save";
        GameState gameState(gameStateFoldersMock);

        const Bool exists = gameState.doesSaveGameExist(ascii(saveFile.path()));

        CHECK(gameStateFoldersMock.calls.empty());
        CHECK(exists);
    }

    // Opening a missing file ends in DEBUG_CRASH ("File not found") before the throw GameState catches; the game's and
    // CI's builds have no debug crashes.
#ifndef DEBUG_CRASHING
    SECTION("a missing save file does not exist") {
        GameState gameState(gameStateFoldersMock);

        const Bool exists = gameState.doesSaveGameExist(ascii(saveFilePath.filename().string()));

        const std::vector<Call> expectedCalls{GetSaveDirectoryCall{}};
        CHECK(gameStateFoldersMock.calls == expectedCalls);
        CHECK_FALSE(exists);
    }
#endif
}

// A scenario across two functions (not covered by the per-function cases): a map path made portable and back is the
// map's path, under each of the three roots.
TEST_CASE("GameState", "[realMapPathToPortableMapPath][portableMapPathToRealMapPath]") {
    const GameStateFoldersMock gameStateFoldersMock = makeGameStateFoldersMock();
    const GameState gameState(gameStateFoldersMock);
    const std::string realPath = GENERATE(nativePath({"userdata", "save", "scratch.map"}),
                                          nativePath({"maps", "alpine assault", "alpine assault.map"}),
                                          nativePath({"userdata", "maps", "hormuz", "hormuz.map"}));

    const AsciiString roundTripPath =
        gameState.portableMapPathToRealMapPath(gameState.realMapPathToPortableMapPath(ascii(realPath)));

    CHECK(text(roundTripPath) == realPath);
}
