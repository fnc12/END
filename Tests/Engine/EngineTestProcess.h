#pragma once

// END @build fnc12 17/12/2026 What the engine needs of its process before any engine object is made, as the game's
// main sets it up: the memory manager (memory pools, the engine's operator new). Nothing else: the engine's globals
// (The*) stay null, every test gives its object what it needs through the constructor.
class EngineTestProcess {
  public:
    EngineTestProcess();
    ~EngineTestProcess();

    EngineTestProcess(const EngineTestProcess&) = delete;
    EngineTestProcess& operator=(const EngineTestProcess&) = delete;
};
