#pragma once

#include "Common/GameStateMapInterface.h"
#include "Common/Xfer.h"

// END @build fnc12 17/12/2026 GameState's map chunk for the tests: one number instead of the map file, and a count of
// each call. The game's GameStateMap would write the map into the save and delete the .map files of the save folder.
class FakeGameStateMap : public GameStateMapInterface {
  public:
    Int chunkValue = 0;
    Int xferCount = 0;
    Int clearScratchPadMapsCount = 0;

    void clearScratchPadMaps() override {
        ++this->clearScratchPadMapsCount;
    }

  protected:
    void crc(Xfer* xfer) override {}

    void xfer(Xfer* xfer) override {
        ++this->xferCount;
        xfer->xferInt(&this->chunkValue);
    }

    void loadPostProcess() override {}
};
