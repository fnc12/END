// The blocks of a save read back with XferLoad. A save is a row of blocks, each with its size in front of it; a
// block's reader may stop before the block's end (a headless game reads only the logic height map of the terrain
// visual's block, not the trees and props after it) or skip a block whole without ending it (an unknown block,
// object or module). Either way the next block must be read from its own start.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/XferLoad.h"
#include "Common/XferSave.h"

#include "TemporaryFile.h"

TEST_CASE("A block read only in part is followed by the next block from its start", "[engine][xfer][load]") {
    const TemporaryFile saveFile("xfer_load_part_of_block.sav");
    XferSave xferSave;
    xferSave.open(saveFile.path().c_str());
    xferSave.beginBlock();
    Int savedValue11 = 11;
    xferSave.xferInt(&savedValue11);
    Int savedValue22 = 22;
    xferSave.xferInt(&savedValue22);
    xferSave.endBlock();
    xferSave.beginBlock();
    Int savedValue33 = 33;
    xferSave.xferInt(&savedValue33);
    Int savedValue44 = 44;
    xferSave.xferInt(&savedValue44);
    xferSave.endBlock();
    xferSave.close();

    XferLoad xferLoad;
    xferLoad.open(saveFile.path().c_str());
    CHECK(xferLoad.beginBlock() == 2 * static_cast<Int>(sizeof(Int)));
    Int firstBlockFirstValue = 0;
    xferLoad.xferInt(&firstBlockFirstValue);
    CHECK(firstBlockFirstValue == 11);
    xferLoad.endBlock();
    xferLoad.beginBlock();
    Int secondBlockFirstValue = 0;
    xferLoad.xferInt(&secondBlockFirstValue);
    CHECK(secondBlockFirstValue == 33);
    Int secondBlockSecondValue = 0;
    xferLoad.xferInt(&secondBlockSecondValue);
    CHECK(secondBlockSecondValue == 44);
    xferLoad.endBlock();
    xferLoad.close();
}

TEST_CASE("A nested block read only in part is followed by the rest of the block around it", "[engine][xfer][load]") {
    const TemporaryFile saveFile("xfer_load_part_of_nested_block.sav");
    XferSave xferSave;
    xferSave.open(saveFile.path().c_str());
    xferSave.beginBlock();
    xferSave.beginBlock();
    Int savedValue1 = 1;
    xferSave.xferInt(&savedValue1);
    Int savedValue2 = 2;
    xferSave.xferInt(&savedValue2);
    xferSave.endBlock();
    Int afterInnerBlock = 3;
    xferSave.xferInt(&afterInnerBlock);
    xferSave.endBlock();
    xferSave.beginBlock();
    Int savedValue4 = 4;
    xferSave.xferInt(&savedValue4);
    Int savedValue5 = 5;
    xferSave.xferInt(&savedValue5);
    xferSave.endBlock();
    xferSave.close();

    XferLoad xferLoad;
    xferLoad.open(saveFile.path().c_str());
    xferLoad.beginBlock();
    xferLoad.beginBlock();
    Int innerBlockFirstValue = 0;
    xferLoad.xferInt(&innerBlockFirstValue);
    CHECK(innerBlockFirstValue == 1);
    xferLoad.endBlock();
    Int valueAfterInnerBlock = 0;
    xferLoad.xferInt(&valueAfterInnerBlock);
    CHECK(valueAfterInnerBlock == 3);
    xferLoad.endBlock();
    xferLoad.beginBlock();
    Int nextBlockFirstValue = 0;
    xferLoad.xferInt(&nextBlockFirstValue);
    CHECK(nextBlockFirstValue == 4);
    xferLoad.endBlock();
    xferLoad.close();
}

TEST_CASE("A block skipped whole without its end does not move the end of the block around it",
          "[engine][xfer][load]") {
    const TemporaryFile saveFile("xfer_load_skipped_block.sav");
    XferSave xferSave;
    xferSave.open(saveFile.path().c_str());
    xferSave.beginBlock();
    xferSave.beginBlock();
    Int savedValue1 = 1;
    xferSave.xferInt(&savedValue1);
    Int savedValue2 = 2;
    xferSave.xferInt(&savedValue2);
    xferSave.endBlock();
    Int afterSkippedBlock = 3;
    xferSave.xferInt(&afterSkippedBlock);
    xferSave.endBlock();
    xferSave.beginBlock();
    Int savedValue4 = 4;
    xferSave.xferInt(&savedValue4);
    Int savedValue5 = 5;
    xferSave.xferInt(&savedValue5);
    xferSave.endBlock();
    xferSave.close();

    XferLoad xferLoad;
    xferLoad.open(saveFile.path().c_str());
    xferLoad.beginBlock();
    const Int skippedBlockSize = xferLoad.beginBlock();
    xferLoad.skip(skippedBlockSize);
    Int valueAfterSkippedBlock = 0;
    xferLoad.xferInt(&valueAfterSkippedBlock);
    CHECK(valueAfterSkippedBlock == 3);
    xferLoad.endBlock();
    xferLoad.beginBlock();
    Int nextBlockFirstValue = 0;
    xferLoad.xferInt(&nextBlockFirstValue);
    CHECK(nextBlockFirstValue == 4);
    Int nextBlockSecondValue = 0;
    xferLoad.xferInt(&nextBlockSecondValue);
    CHECK(nextBlockSecondValue == 5);
    xferLoad.endBlock();
    xferLoad.close();
}
