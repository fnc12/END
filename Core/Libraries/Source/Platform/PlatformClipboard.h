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

// GeneralsX @feature fnc12 09/12/2026 PlatformClipboard.h: text onto the system clipboard (the online sign-in's COPY LINK).
// SDL3 builds (macOS, Linux): SDL_SetClipboardText (the game's SDL window owns the clipboard on X11 and Wayland while it
// runs). Windows builds without SDL: the Win32 clipboard as CF_UNICODETEXT.

#pragma once

#if defined(SAGE_USE_SDL3)
#include <SDL3/SDL.h>
#elif defined(_WIN32)
#include <windows.h>
#include <cstring>
#endif

namespace Platform {

    // `utf8` onto the clipboard; false when it could not be put there.
    inline bool SetClipboardText(const char* utf8) {
        if (!utf8) {
            return false;
        }
#if defined(SAGE_USE_SDL3)
        return SDL_SetClipboardText(utf8);
#elif defined(_WIN32)
        const int wideLength = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
        if (wideLength <= 0) {
            return false;
        }
        HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, static_cast<SIZE_T>(wideLength) * sizeof(wchar_t));
        if (memory == nullptr) {
            return false;
        }
        wchar_t* wide = static_cast<wchar_t*>(GlobalLock(memory));
        if (wide == nullptr) {
            GlobalFree(memory);
            return false;
        }
        MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wide, wideLength);
        GlobalUnlock(memory);
        if (!OpenClipboard(nullptr)) {
            GlobalFree(memory);
            return false;
        }
        EmptyClipboard();
        const bool placed = SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
        CloseClipboard();
        if (!placed) {
            GlobalFree(memory);  // the clipboard owns it only when SetClipboardData succeeded
        }
        return placed;
#else
        return false;
#endif
    }

}  // namespace Platform
