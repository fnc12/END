#include "EngineTestProcess.h"

#include "Common/GameMemory.h"

EngineTestProcess::EngineTestProcess() {
    initMemoryManager();
}

// The memory manager is not shut down: Catch2 and the static objects of the program free their memory through the
// engine's operator delete after main returns.
EngineTestProcess::~EngineTestProcess() = default;
