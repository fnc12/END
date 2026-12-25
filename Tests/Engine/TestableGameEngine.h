#pragma once

#include "Common/GameEngine.h"

// GameEngine with null factories (GameEngine is abstract), so its own methods can be called in a test.
class TestableGameEngine final : public GameEngine {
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
