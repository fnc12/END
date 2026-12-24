#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "FakeGameEngine.h"

LocalFileSystem* FakeGameEngine::createLocalFileSystem() {
    return nullptr;
}

ArchiveFileSystem* FakeGameEngine::createArchiveFileSystem() {
    return nullptr;
}

GameLogic* FakeGameEngine::createGameLogic() {
    return nullptr;
}

GameClient* FakeGameEngine::createGameClient() {
    return nullptr;
}

ModuleFactory* FakeGameEngine::createModuleFactory() {
    return nullptr;
}

ThingFactory* FakeGameEngine::createThingFactory() {
    return nullptr;
}

FunctionLexicon* FakeGameEngine::createFunctionLexicon() {
    return nullptr;
}

Radar* FakeGameEngine::createRadar(Bool) {
    return nullptr;
}

ParticleSystemManager* FakeGameEngine::createParticleSystemManager(Bool) {
    return nullptr;
}

AudioManager* FakeGameEngine::createAudioManager(Bool) {
    return nullptr;
}
