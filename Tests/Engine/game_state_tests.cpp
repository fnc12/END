// GameState with the folders it is given (FakeGameStateFolders): where it puts and finds save files, and how it turns
// a map's path into the portable path a save file and a network game hold, and back.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/GameState.h"

#include "FakeGameStateFolders.h"

#include <string>

namespace {
    std::string text(const AsciiString& asciiString) {
        return asciiString.str();
    }
}

TEST_CASE("GameState keeps its save files in the save folder it is given", "[engine][gamestate]") {
    const FakeGameStateFolders fakeGameStateFolders;
    const GameState gameState(fakeGameStateFolders);
    const AsciiString saveFilePath = FakeGameStateFolders::nativePath({"userdata", "save", "00000001.sav"});

    CHECK(text(gameState.getSaveDirectory()) == text(fakeGameStateFolders.getSaveDirectory()));
    CHECK(text(gameState.getFilePathInSaveDirectory("00000001.sav")) == text(saveFilePath));
    CHECK(text(gameState.getSaveGamePathForRead("00000001.sav")) == text(saveFilePath));

    // A path of its own (the replay's start save, -loadSaveGame with a path) is read where it is.
    const AsciiString elsewhere = FakeGameStateFolders::nativePath({"replays", "start.sav"});
    CHECK(text(gameState.getSaveGamePathForRead(elsewhere)) == text(elsewhere));
}

TEST_CASE("GameState tells a file in its save folder from one outside it", "[engine][gamestate]") {
    const FakeGameStateFolders fakeGameStateFolders;
    const GameState gameState(fakeGameStateFolders);

    CHECK(gameState.isInSaveDirectory(FakeGameStateFolders::nativePath({"userdata", "save", "00000001.sav"})));
    CHECK_FALSE(gameState.isInSaveDirectory(FakeGameStateFolders::nativePath({"maps", "alpine", "alpine.map"})));
    CHECK_FALSE(
        gameState.isInSaveDirectory(FakeGameStateFolders::nativePath({"userdata", "save", "..", "options.ini"})));
}

TEST_CASE("A map in the save folder has a portable path under save and back", "[engine][gamestate]") {
    const FakeGameStateFolders fakeGameStateFolders;
    const GameState gameState(fakeGameStateFolders);
    const AsciiString scratchPadMap = FakeGameStateFolders::nativePath({"userdata", "save", "Scratch.map"});

    const AsciiString portablePath = gameState.realMapPathToPortableMapPath(scratchPadMap);
    CHECK(text(portablePath) == "save\\scratch.map");
    CHECK(text(gameState.portableMapPathToRealMapPath(portablePath)) ==
          text(FakeGameStateFolders::nativePath({"userdata", "save", "scratch.map"})));
}

TEST_CASE("A map of the game and a map of the player have portable paths and back", "[engine][gamestate]") {
    const FakeGameStateFolders fakeGameStateFolders;
    const GameState gameState(fakeGameStateFolders);

    const AsciiString gameMap = FakeGameStateFolders::nativePath({"maps", "Alpine Assault", "Alpine Assault.map"});
    const AsciiString gameMapPortablePath = gameState.realMapPathToPortableMapPath(gameMap);
    CHECK(text(gameMapPortablePath) == "maps\\alpine assault\\alpine assault.map");
    CHECK(text(gameState.portableMapPathToRealMapPath(gameMapPortablePath)) ==
          text(FakeGameStateFolders::nativePath({"maps", "alpine assault", "alpine assault.map"})));

    const AsciiString playerMap = FakeGameStateFolders::nativePath({"userdata", "maps", "Hormuz", "Hormuz.map"});
    const AsciiString playerMapPortablePath = gameState.realMapPathToPortableMapPath(playerMap);
    CHECK(text(playerMapPortablePath) == "userdata\\maps\\hormuz\\hormuz.map");
    CHECK(text(gameState.portableMapPathToRealMapPath(playerMapPortablePath)) ==
          text(FakeGameStateFolders::nativePath({"userdata", "maps", "hormuz", "hormuz.map"})));
}

TEST_CASE("A portable path that leaves the save folder has no real path", "[engine][gamestate]") {
    const FakeGameStateFolders fakeGameStateFolders;
    const GameState gameState(fakeGameStateFolders);

    CHECK(gameState.portableMapPathToRealMapPath("save\\..").isEmpty());
}
