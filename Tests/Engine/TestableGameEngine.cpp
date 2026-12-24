#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "TestableGameEngine.h"

LocalFileSystem* TestableGameEngine::createLocalFileSystem() {
    return nullptr;
}

ArchiveFileSystem* TestableGameEngine::createArchiveFileSystem() {
    return nullptr;
}

GameLogic* TestableGameEngine::createGameLogic() {
    return nullptr;
}

GameClient* TestableGameEngine::createGameClient() {
    return nullptr;
}

ModuleFactory* TestableGameEngine::createModuleFactory() {
    return nullptr;
}

ThingFactory* TestableGameEngine::createThingFactory() {
    return nullptr;
}

FunctionLexicon* TestableGameEngine::createFunctionLexicon() {
    return nullptr;
}

Radar* TestableGameEngine::createRadar(Bool) {
    return nullptr;
}

ParticleSystemManager* TestableGameEngine::createParticleSystemManager(Bool) {
    return nullptr;
}

AudioManager* TestableGameEngine::createAudioManager(Bool) {
    return nullptr;
}
