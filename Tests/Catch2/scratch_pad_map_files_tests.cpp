// END @bugfix fnc12 18/12/2026 The save directory's scratch pad maps (Core/GameEngine/Include/Common/ScratchPadMapFiles.h):
// the .endmap a loaded save game writes out is deleted on leaving the game, as the .map always was.
#include <catch2/catch_all.hpp>

#include "Common/ScratchPadMapFiles.h"

TEST_CASE("Scratch pad maps: EA's .map files, in any case") {
    const ScratchPadMapFiles scratchPadMapFiles;
    CHECK(scratchPadMapFiles.isScratchPadMap("usa01.map"));
    CHECK(scratchPadMapFiles.isScratchPadMap("Tournament Desert.MAP"));
}

TEST_CASE("Scratch pad maps: END map files (.endmap) too") {
    const ScratchPadMapFiles scratchPadMapFiles;
    CHECK(scratchPadMapFiles.isScratchPadMap("hormuz.endmap"));
    CHECK(scratchPadMapFiles.isScratchPadMap("Straight to Hormuz.EndMap"));
    CHECK(scratchPadMapFiles.isScratchPadMap("bay.of.pigs.endmap"));
}

TEST_CASE("Scratch pad maps: save games and other files stay") {
    const ScratchPadMapFiles scratchPadMapFiles;
    CHECK_FALSE(scratchPadMapFiles.isScratchPadMap("00000001.sav"));
    CHECK_FALSE(scratchPadMapFiles.isScratchPadMap("hormuz.endmap.sav"));
    CHECK_FALSE(scratchPadMapFiles.isScratchPadMap("hormuz.endmapx"));
    CHECK_FALSE(scratchPadMapFiles.isScratchPadMap("map"));
    CHECK_FALSE(scratchPadMapFiles.isScratchPadMap("endmap"));
    CHECK_FALSE(scratchPadMapFiles.isScratchPadMap("hormuz.ma"));
    CHECK_FALSE(scratchPadMapFiles.isScratchPadMap(""));
}
