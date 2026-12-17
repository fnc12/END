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

// GeneralsX @feature fnc12 01/12/2026 The user's cache directory: files the game can always make again
// (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 7.6: converted EA maps), never shipped, never sent.
// The platform's own place for them, so the system may purge it and backups skip it:
//   Windows        %LOCALAPPDATA%\GeneralsX\Cache
//   macOS and iOS  ~/Library/Caches/GeneralsX (HOME is the app's container on iOS)
//   Linux          $XDG_CACHE_HOME/GeneralsX, else ~/.cache/GeneralsX
// Both games share it: whatever is cached says which game it is for.

#pragma once

#include <cstdlib>
#include <filesystem>
#include <optional>

namespace Platform {

    // The directory (not created here); nothing when the environment names no home.
    inline std::optional<std::filesystem::path> GetUserCacheDirectory() {
#if defined(_WIN32)
        const wchar_t* localAppData = _wgetenv(L"LOCALAPPDATA");
        if (localAppData == nullptr || localAppData[0] == L'\0') {
            return std::nullopt;
        }
        return std::filesystem::path(localAppData) / "GeneralsX" / "Cache";
#elif defined(__APPLE__)
        const char* home = getenv("HOME");
        if (home == nullptr || home[0] == '\0') {
            return std::nullopt;
        }
        return std::filesystem::path(home) / "Library" / "Caches" / "GeneralsX";
#else
        const char* xdgCacheHome = getenv("XDG_CACHE_HOME");
        if (xdgCacheHome != nullptr && xdgCacheHome[0] == '/') {
            return std::filesystem::path(xdgCacheHome) / "GeneralsX";
        }
        const char* home = getenv("HOME");
        if (home == nullptr || home[0] == '\0') {
            return std::nullopt;
        }
        return std::filesystem::path(home) / ".cache" / "GeneralsX";
#endif
    }

}  // namespace Platform
