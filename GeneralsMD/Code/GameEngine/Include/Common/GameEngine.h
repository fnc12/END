/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: GameEngine.h /////////////////////////////////////////////////////////
// The Game engine interface
// Author: Michael S. Booth, April 2001

#pragma once

// Need fprintf for debug logging
#include <stdio.h>

#include <memory>

#include "Common/SubsystemInterface.h"
#include "Common/GameType.h"
#include "Common/OSDisplay.h"

// forward declarations
class AudioManager;
class GameLogic;
class GameClient;
class GameStateFoldersImpl;
class MessageStream;  ///< @todo Create a MessageStreamInterface abstract class
class FileSystem;
class Keyboard;
class LocalFileSystem;
class ArchiveFileSystem;
class FileSystem;
class Mouse;
class NetworkInterface;
class ModuleFactory;
class ThingFactory;
class FunctionLexicon;
class Radar;
class ParticleSystemManager;
class TestMap;

class GameEngine : public SubsystemInterface {
  public:
    GameEngine();
    ~GameEngine() override;

    void init() override;  ///< Init engine by creating client and logic
    // Instead of init(), only what the map lists need (-listMaps,
    // Common/MapListReport.h): the file systems with the game's archives and the mods, the name keys and the game's
    // strings, made as init() makes them. No window, graphics, audio, INI data, logic, client or map cache. An engine
    // made so is destroyed without reset(), which needs the client.
    void initForMapLists();
    void reset() override;  ///< reset system to starting state
    void update() override;  ///< per frame update

    // One update of a network game without a window (-lanTest, Common/LanTest.h):
    // what update() does for the logic and the network, without drawing. TRUE when a logic frame ran.
    Bool updateHeadlessNetworkGame();

    virtual void execute(); /**< The "main loop" of the game engine.
																								 It will not return until the game exits. */

    static Bool isTimeFrozen();  ///< Returns true if a script has frozen time.
    static Bool isGameHalted();  ///< Returns true if the game is paused or the network is stalling.

    virtual void setQuitting(Bool quitting);  ///< set quitting status
    virtual Bool getQuitting();  ///< is app getting ready to quit.

    virtual Bool isMultiplayerSession();
    virtual void serviceWindowsOS() {}  ///< service the native OS
    virtual void setBusyState(Bool busyDisplay, Bool busySystem) {
    }  ///< tell the OS to keep the display and/or system awake
    // Display a warning box to the user with the specified localized prompt, message, and
    // buttons. (Feel free to add buttons as appropriate to the OSDisplayButtonType enum).
    // This function will return the button pressed to close the dialog.
    virtual OSDisplayButtonType
    displayWarningBox(AsciiString p, AsciiString m, UnsignedInt buttonFlags, UnsignedInt otherFlags) {
        return OSDBT_ERROR;
    }
    virtual Bool isActive() {
        return m_isActive;
    }  ///< returns whether app has OS focus.
    virtual void setIsActive(Bool isActive) {
        m_isActive = isActive;
    }

    // The -testMap run the command line asked for (Common/TestMap.h); null when it asked for none.
    TestMap* getTestMap() const;

    // Once per frame of update(): the test map's orders of this frame (TestMap::updateOrders), when there is a test map.
    void updateTestMap();

    // The -testMap run the command line asked for (Common/TestMap.h), made by init(); null when it asked for none.
    std::unique_ptr<TestMap> testMap;

  protected:
    void executeFrame();
    virtual void resetSubsystems();

    Bool canUpdateGameLogic(UnsignedInt logicTimeQueryFlags = 0);
    Bool canUpdateNetworkGameLogic();
    Bool canUpdateRegularGameLogic(UnsignedInt logicTimeQueryFlags);

    virtual FileSystem* createFileSystem();  ///< Factory for FileSystem classes
    virtual LocalFileSystem* createLocalFileSystem() = 0;  ///< Factory for LocalFileSystem classes
    virtual ArchiveFileSystem* createArchiveFileSystem() = 0;  ///< Factory for ArchiveFileSystem classes
    virtual GameLogic* createGameLogic() = 0;  ///< Factory for GameLogic classes.
    virtual GameClient* createGameClient() = 0;  ///< Factory for GameClient classes.
    virtual MessageStream* createMessageStream();  ///< Factory for the message stream
    virtual ModuleFactory* createModuleFactory() = 0;  ///< Factory for modules
    virtual ThingFactory* createThingFactory() = 0;  ///< Factory for the thing factory
    virtual FunctionLexicon* createFunctionLexicon() = 0;  ///< Factory for Function Lexicon
    virtual Radar* createRadar(Bool dummy) = 0;  ///< Factory for radar
    virtual ParticleSystemManager* createParticleSystemManager(Bool dummy) = 0;
    virtual AudioManager* createAudioManager(Bool dummy) = 0;  ///< Factory for Audio Manager

    Real m_logicTimeAccumulator;  ///< Frame time accumulated towards submitting a new logic frame

    Bool m_quitting;  ///< true when we need to quit the game
    Bool m_isActive;  ///< app has OS focus.
    Bool isInitializedForMapListsOnly = FALSE;
    // Whether init() ran: an engine never initialized (a unit test's) has no subsystems to tear down.
    Bool isInitialized = FALSE;

    // The folders GameState saves to; it gets them in its constructor and they outlive it (the subsystems are
    // deleted in the destructor's body).
    std::unique_ptr<GameStateFoldersImpl> gameStateFoldersImpl;
};

inline void GameEngine::setQuitting(Bool quitting) {
    m_quitting = quitting;
}
inline Bool GameEngine::getQuitting() {
    return m_quitting;
}

// the game engine singleton
extern GameEngine* TheGameEngine;

/// This function creates a new game engine instance, and is device specific
extern GameEngine* CreateGameEngine();

/// The entry point for the game system
extern Int GameMain();
