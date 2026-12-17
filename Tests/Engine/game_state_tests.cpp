// END @build fnc12 17/12/2026 GameState with a fake map chunk (FakeGameStateMap) given through its constructor: which
// blocks a save holds, how a load finds them. The other blocks' owners are the engine's globals, null here, so GameState
// registers no block for them (addSnapshotBlock skips a null snapshot). The loads run without the post processing
// (XO_NO_POST_PROCESSING): XferLoad still hands each loaded snapshot to the global TheGameState, the next dependency to
// give through a constructor.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/GameState.h"
#include "Common/XferLoad.h"
#include "Common/XferSave.h"

#include "FakeGameStateMap.h"
#include "TemporaryFile.h"

TEST_CASE("A save holds the map chunk of the injected map, and a load gives it back to the injected map",
          "[engine][save]") {
    const TemporaryFile saveFile("map_chunk_round_trip.sav");

    FakeGameStateMap savedGameStateMap;
    savedGameStateMap.chunkValue = 1234;
    GameState savingGameState(savedGameStateMap);
    savingGameState.init();
    XferSave xferSave;
    xferSave.open(saveFile.path().c_str());
    savingGameState.friend_xferSaveDataForCRC(&xferSave, SnapshotType::saveLoad);
    xferSave.close();
    CHECK(savedGameStateMap.xferCount == 1);

    FakeGameStateMap loadedGameStateMap;
    GameState loadingGameState(loadedGameStateMap);
    loadingGameState.init();
    XferLoad xferLoad;
    xferLoad.setOptions(XO_NO_POST_PROCESSING);
    xferLoad.open(saveFile.path().c_str());
    loadingGameState.friend_xferSaveDataForCRC(&xferLoad, SnapshotType::saveLoad);
    xferLoad.close();
    CHECK(loadedGameStateMap.xferCount == 1);
    CHECK(loadedGameStateMap.chunkValue == 1234);
    CHECK(loadedGameStateMap.clearScratchPadMapsCount == 0);
}

TEST_CASE("A load skips a block it does not know (a newer END's) and still reads the map chunk after it",
          "[engine][save]") {
    const TemporaryFile saveFile("unknown_block.sav");

    XferSave xferSave;
    xferSave.open(saveFile.path().c_str());
    AsciiString unknownBlockName = "CHUNK_FromANewerEnd";
    xferSave.xferAsciiString(&unknownBlockName);
    xferSave.beginBlock();
    Int unknownValue = 99;
    xferSave.xferInt(&unknownValue);
    xferSave.xferInt(&unknownValue);
    xferSave.endBlock();
    AsciiString mapBlockName = "CHUNK_GameStateMap";
    xferSave.xferAsciiString(&mapBlockName);
    xferSave.beginBlock();
    Int mapValue = 4321;
    xferSave.xferInt(&mapValue);
    xferSave.endBlock();
    AsciiString endOfFileToken = "SG_EOF";
    xferSave.xferAsciiString(&endOfFileToken);
    xferSave.close();

    FakeGameStateMap gameStateMap;
    GameState gameState(gameStateMap);
    gameState.init();
    XferLoad xferLoad;
    xferLoad.setOptions(XO_NO_POST_PROCESSING);
    xferLoad.open(saveFile.path().c_str());
    gameState.friend_xferSaveDataForCRC(&xferLoad, SnapshotType::saveLoad);
    xferLoad.close();
    CHECK(gameStateMap.xferCount == 1);
    CHECK(gameStateMap.chunkValue == 4321);
}

TEST_CASE("The logic's deep CRC leaves the map chunk out", "[engine][save]") {
    const TemporaryFile saveFile("deep_crc_logic_only.sav");

    FakeGameStateMap gameStateMap;
    GameState gameState(gameStateMap);
    gameState.init();
    XferSave xferSave;
    xferSave.open(saveFile.path().c_str());
    gameState.friend_xferSaveDataForCRC(&xferSave, SnapshotType::deepCrcLogicOnly);
    xferSave.close();
    CHECK(gameStateMap.xferCount == 0);
}
