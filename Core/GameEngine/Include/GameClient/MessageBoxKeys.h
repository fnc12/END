/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

// GeneralsX @bugfix fnc12 10/12/2026 A message box answers Esc and Enter: the owner's report of 10/12/2026, the MAP
// LINK box ("The map could not be opened: ...") has a single OK and neither key did anything. EA's message boxes
// (MessageBox.wnd, QuitMessageBox.wnd, ExtendedMessageBox.wnd) take the keyboard focus but never handle a key, so the
// key comes back to WindowTranslator unused; it asks this class before anything else acts on Esc or Enter.
// Which button: EscapeRouting::messageBoxButton (GameClient/EscapeRouting.h); this class finds the buttons of the
// modal window on top and presses the chosen one the way a mouse click does. A box that handles a key itself (the
// online sign-in's boxes take Esc) never passes it on, so this never sees it.

#pragma once

#include "GameClient/MessageBoxKey.h"

class MessageBoxKeys {
  public:
    // TRUE when the modal window on top is a message box that answers `key`: the key is used, down and up, and the
    // button is pressed when the key is released (`released`). FALSE when no message box is up or it leaves the key
    // alone (the key goes on as before).
    Bool handleKey(MessageBoxKey key, Bool released) const;
};
