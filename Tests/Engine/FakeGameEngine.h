#pragma once

#include "Common/GameEngine.h"

// A GameEngine for the tests: GameEngine is abstract (its subsystems' factories are the platform's), this one makes
// none of them (every factory answers null). Never initialized: its destructor tears nothing down.
class FakeGameEngine final : public GameEngine {
  protected:
    LocalFileSystem* createLocalFileSystem() override;
    ArchiveFileSystem* createArchiveFileSystem() override;
    GameLogic* createGameLogic() override;
    GameClient* createGameClient() override;
    ModuleFactory* createModuleFactory() override;
    ThingFactory* createThingFactory() override;
    FunctionLexicon* createFunctionLexicon() override;
    Radar* createRadar(Bool dummy) override;
    ParticleSystemManager* createParticleSystemManager(Bool dummy) override;
    AudioManager* createAudioManager(Bool dummy) override;
};
