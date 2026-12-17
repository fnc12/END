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

// GeneralsX @feature fnc12 10/12/2026 The "Where is Zero Hour?" dialog on macOS and Linux (Common/GameDataPrompt.h):
// SDL's message box (NSAlert on macOS) with "Choose folder..." (Enter), "Open Steam page" (SDL_OpenURL, then the box
// comes back: a message box closes on any button) and "Quit" (Esc), then SDL's folder picker
// (NSOpenPanel on macOS; on Linux the desktop portal's FileChooser, or zenity without a portal). In the Flatpak the
// FileChooser grants the game the picked folder: a folder the sandbox cannot see comes back as a document portal path
// (/run/user/<uid>/doc/<id>/<name>), registered as persistent (xdg-desktop-portal, get_document_add_flags in
// desktop-portal/xdp-documents.c: DOCUMENT_ADD_FLAGS_PERSISTENT | REUSE_EXISTING), so the remembered path still
// opens after a restart; a folder the sandbox sees already (~/GeneralsX, /mnt, Steam's folders) comes back as is.

#pragma once

#include "Common/GameDataPrompt.h"

class SdlGameDataPrompt : public GameDataPrompt {
  public:
    ~SdlGameDataPrompt() override;

    std::optional<std::string> askForFolder(const GameDataQuestion& gameDataQuestion) override;

    std::string systemLanguage() const override;

  private:
    // The folder picked; empty when the picker was closed without one or could not open.
    std::string pickFolder(const GameDataQuestion& gameDataQuestion);

    bool videoStarted = false;
};
