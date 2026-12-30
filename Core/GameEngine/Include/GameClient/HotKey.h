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

// FILE: HotKey.h /////////////////////////////////////////////////
//-----------------------------------------------------------------------------
//
//                       Electronic Arts Pacific.
//
//                       Confidential Information
//                Copyright (C) 2002 - All Rights Reserved
//
//-----------------------------------------------------------------------------
//
//	created:	Sep 2002
//
//	Filename: 	HotKey.h
//
//	author:		Chris Huybregts
//
//	purpose:
//
//-----------------------------------------------------------------------------
///////////////////////////////////////////////////////////////////////////////

#pragma once

//-----------------------------------------------------------------------------
// SYSTEM INCLUDES ////////////////////////////////////////////////////////////
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// USER INCLUDES //////////////////////////////////////////////////////////////
//-----------------------------------------------------------------------------
#include "Common/SubsystemInterface.h"
#include "Common/MessageStream.h"
#include "GameClient/KeyDefs.h"

#include <set>
//-----------------------------------------------------------------------------
// FORWARD REFERENCES /////////////////////////////////////////////////////////
//-----------------------------------------------------------------------------
class AsciiString;
class GameWindow;
//-----------------------------------------------------------------------------
// TYPE DEFINES ///////////////////////////////////////////////////////////////
//-----------------------------------------------------------------------------
class HotKeyTranslator : public GameMessageTranslator {
  public:
    GameMessageDisposition translateGameMessage(const GameMessage* msg) override;
    ~HotKeyTranslator() override {}
};

//-----------------------------------------------------------------------------
class HotKey {
  public:
    HotKey();
    GameWindow* m_win;
    AsciiString m_key;
    // we may need a checkmark system.
};

//-----------------------------------------------------------------------------
class HotKeyManager : public SubsystemInterface {
  public:
    HotKeyManager();
    ~HotKeyManager() override;
    // Inherited from subsystem interface -----------------------------------------------------------
    void init() override;  ///< Initialize the Hotkey system
    void update() override {}  ///< A No-op for us
    void reset() override;  ///< Reset
    //-----------------------------------------------------------------------------------------------

    void addHotKey(GameWindow* win, const AsciiString& key);
    Bool executeHotKey(const AsciiString& key);  // called front eh HotKeyTranslator
    // Whether a shown window (a command bar button) has this hotkey: executeHotKey would answer it, with a click or,
    // when the button is disabled, the disabled click.
    Bool isHotKeyShown(const AsciiString& key) const;

    // A hotkey that goes before the key bindings of CommandMap.ini (MetaEventTranslator): an inventory slot's Z X C of
    // the map Corridors (X is EA's SCATTER). Until the next reset.
    void addHotKeyBeforeKeyBindings(GameWindow* win, const AsciiString& key);
    // Whether the key, pressed with no modifier, belongs to a shown hotkey that goes before the key bindings.
    bool takesKeyFromKeyBindings(KeyDefType key) const;

    AsciiString searchHotKey(const AsciiString& label);
    AsciiString searchHotKey(const UnicodeString& uStr);

  private:
    using HotKeyMap = std::map<AsciiString, HotKey>;
    HotKeyMap m_hotKeyMap;
    std::set<AsciiString> keysBeforeKeyBindings;
};
extern HotKeyManager* TheHotKeyManager;
//-----------------------------------------------------------------------------
// INLINING ///////////////////////////////////////////////////////////////////
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// EXTERNALS //////////////////////////////////////////////////////////////////
//-----------------------------------------------------------------------------
