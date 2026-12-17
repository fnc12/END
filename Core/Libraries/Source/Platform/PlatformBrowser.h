/*
**	Command & Conquer(tm)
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

// PlatformBrowser.h - Cross-platform default web browser dispatch
// GeneralsX @feature fbraz3 27/09/2026 Platform abstraction for browser launching

#pragma once

#if defined(SAGE_USE_SDL3)
#include <SDL3/SDL.h>
#endif
#include <cstdio>
#include <cstring>
#include <string>
#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#endif

namespace Platform {

    inline bool OpenBrowserURL(const char* url) {
        if (!url || url[0] == '\0') {
            return false;
        }
#if defined(SAGE_USE_SDL3)
        return SDL_OpenURL(url);
#elif defined(_WIN32)
        HINSTANCE hInst = ShellExecuteA(nullptr, "open", url, nullptr, nullptr, SW_SHOWNORMAL);
        return (reinterpret_cast<intptr_t>(hInst) > 32);
#else
        return false;
#endif
    }

    // GeneralsX @feature fnc12 09/12/2026 Opens a link of an app's own scheme (tg://...) only when an app handles that
    // scheme, so the caller can fall back to a web link. macOS (NSWorkspace) reports a scheme nobody handles as a failure.
    // Windows offers the Store's "find an app" dialog instead, so there the scheme's registration (HKEY_CLASSES_ROOT\<scheme>
    // with "URL Protocol") is checked first; on Linux SDL reports success as soon as xdg-open started, so the desktop's
    // handler (xdg-mime query default x-scheme-handler/<scheme>) is checked first.
    inline bool OpenAppURL(const char* url) {
        if (!url || url[0] == '\0') {
            return false;
        }
        const char* colon = strchr(url, ':');
        if (colon == nullptr || colon == url) {
            return false;
        }
        const std::string scheme(url, colon);
        for (const char character: scheme) {
            const bool schemeCharacter = (character >= 'a' && character <= 'z') ||
                                         (character >= '0' && character <= '9') || character == '+' ||
                                         character == '-' || character == '.';
            if (!schemeCharacter) {
                return false;
            }
        }
#if defined(_WIN32)
        HKEY key = nullptr;
        if (RegOpenKeyExA(HKEY_CLASSES_ROOT, scheme.c_str(), 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) {
            return false;
        }
        const bool registered =
            RegQueryValueExA(key, "URL Protocol", nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
        RegCloseKey(key);
        if (!registered) {
            return false;
        }
#elif defined(__linux__)
        const std::string query = "xdg-mime query default x-scheme-handler/" + scheme + " 2>/dev/null";
        FILE* handler = popen(query.c_str(), "r");
        if (handler == nullptr) {
            return false;
        }
        char desktopFile[256] = {};
        const bool found = fgets(desktopFile, sizeof(desktopFile), handler) != nullptr && desktopFile[0] != '\n';
        pclose(handler);
        if (!found) {
            return false;
        }
#endif
        return OpenBrowserURL(url);
    }

    inline bool CanOpenBrowser() {
#if defined(SAGE_USE_SDL3) || defined(_WIN32)
        return true;
#else
        return false;
#endif
    }

}  // namespace Platform
