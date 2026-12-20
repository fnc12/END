// END @build fnc12 17/12/2026 The engine unit tests' main: the engine's process setup (EngineTestProcess), then Catch2.
#include <catch2/catch_session.hpp>

#include "EngineTestProcess.h"

int main(int argumentCount, char* argumentValues[]) {
    EngineTestProcess engineTestProcess;
    return Catch::Session().run(argumentCount, argumentValues);
}
