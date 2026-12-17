#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "EngineTestProcess.h"

#include "Common/GameMemory.h"

EngineTestProcess::EngineTestProcess() {
    initMemoryManager();
}

// The memory manager is not shut down: Catch2 and the static objects of the program free their memory through the
// engine's operator delete after main returns.
EngineTestProcess::~EngineTestProcess() = default;
