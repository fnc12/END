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

// GeneralsX @bugfix fnc12 07/12/2026 See LegacyUserDataFolderMigration.h.

#include "LegacyUserDataFolderMigration.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#include <cwchar>
#include <fstream>
#include <string>
#include <system_error>

namespace {
    // The text as wide characters, read in codePage; empty when it is not valid there (UTF-8 only: a code
    // page such as 1251 maps every byte, as the A functions do).
    std::wstring widen(std::string_view text, unsigned int codePage) {
        if (text.empty()) {
            return std::wstring();
        }
        const DWORD flags = codePage == CP_UTF8 ? MB_ERR_INVALID_CHARS : 0;
        const int length = ::MultiByteToWideChar(codePage, flags, text.data(), int(text.size()), nullptr, 0);
        if (length <= 0) {
            return std::wstring();
        }
        std::wstring wide(std::size_t(length), L'\0');
        ::MultiByteToWideChar(codePage, flags, text.data(), int(text.size()), wide.data(), length);
        return wide;
    }

    std::string utf8(std::wstring_view text) {
        if (text.empty()) {
            return std::string();
        }
        const int length =
            ::WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0, nullptr, nullptr);
        if (length <= 0) {
            return std::string();
        }
        std::string narrow(std::size_t(length), '\0');
        ::WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), narrow.data(), length, nullptr, nullptr);
        return narrow;
    }

    // The path without separators at its end (the engine's user data folder ends with one).
    std::wstring withoutTrailingSeparators(std::wstring path) {
        while (path.size() > 3 && (path.back() == L'\\' || path.back() == L'/')) {
            path.pop_back();
        }
        return path;
    }
}

std::filesystem::path LegacyUserDataFolderMigration::pathFromUtf8(std::string_view text) const {
    return std::filesystem::path(withoutTrailingSeparators(widen(text, CP_UTF8)));
}

std::filesystem::path LegacyUserDataFolderMigration::pathFromCodePage(std::string_view bytes,
                                                                      unsigned int codePage) const {
    return std::filesystem::path(withoutTrailingSeparators(widen(bytes, codePage)));
}

std::optional<std::filesystem::path> LegacyUserDataFolderMigration::legacyFolder(std::string_view userDataFolder,
                                                                                 unsigned int codePage) const {
    if (codePage == CP_UTF8) {
        return std::nullopt;
    }
    const std::filesystem::path folder = this->pathFromUtf8(userDataFolder);
    const std::filesystem::path legacy = this->pathFromCodePage(userDataFolder, codePage);
    if (folder.empty() || legacy.empty() || folder == legacy) {
        return std::nullopt;
    }
    return legacy;
}

unsigned int LegacyUserDataFolderMigration::systemAnsiCodePage() const {
    // The system's setting itself (65001 when "Use Unicode UTF-8 for worldwide language support" is on).
    wchar_t value[16] = {};
    DWORD size = sizeof(value);
    if (::RegGetValueW(HKEY_LOCAL_MACHINE,
                       L"SYSTEM\\CurrentControlSet\\Control\\Nls\\CodePage",
                       L"ACP",
                       RRF_RT_REG_SZ,
                       nullptr,
                       value,
                       &size) == ERROR_SUCCESS) {
        const unsigned long codePage = std::wcstoul(value, nullptr, 10);
        if (codePage != 0) {
            return static_cast<unsigned int>(codePage);
        }
    }
    DWORD codePage = 0;
    if (::GetLocaleInfoW(LOCALE_SYSTEM_DEFAULT,
                         LOCALE_IDEFAULTANSICODEPAGE | LOCALE_RETURN_NUMBER,
                         reinterpret_cast<LPWSTR>(&codePage),
                         sizeof(codePage) / sizeof(wchar_t)) > 0 &&
        codePage != 0) {
        return static_cast<unsigned int>(codePage);
    }
    return CP_UTF8;
}

std::optional<std::size_t> LegacyUserDataFolderMigration::migrate(const std::filesystem::path& legacyFolder,
                                                                  const std::filesystem::path& userDataFolder) const {
    std::error_code error;
    if (!std::filesystem::is_directory(legacyFolder, error)) {
        return std::size_t(0);
    }
    if (std::filesystem::exists(legacyFolder / noteFileName, error)) {
        return std::size_t(0);
    }

    bool complete = true;
    std::size_t copied = 0;
    std::filesystem::create_directories(userDataFolder, error);
    std::filesystem::recursive_directory_iterator entry(legacyFolder, error);
    if (error) {
        return std::nullopt;
    }
    for (; entry != std::filesystem::recursive_directory_iterator(); entry.increment(error)) {
        if (error) {
            complete = false;
            break;
        }
        const std::filesystem::path relative = entry->path().lexically_relative(legacyFolder);
        const std::filesystem::path target = userDataFolder / relative;
        std::error_code entryError;
        if (entry->is_symlink(entryError)) {
            continue;
        }
        if (entry->is_directory(entryError)) {
            std::filesystem::create_directories(target, entryError);
        } else if (entry->is_regular_file(entryError) && !std::filesystem::exists(target, entryError)) {
            std::filesystem::create_directories(target.parent_path(), entryError);
            if (std::filesystem::copy_file(entry->path(),
                                           target,
                                           std::filesystem::copy_options::skip_existing,
                                           entryError)) {
                ++copied;
            }
        }
        if (entryError) {
            fprintf(stderr,
                    "[UserData] cannot copy '%s': %s\n",
                    utf8(entry->path().native()).c_str(),
                    entryError.message().c_str());
            complete = false;
        }
    }
    if (error) {
        // The walk stopped early (the iterator is at its end after a failed step).
        complete = false;
    }
    if (!complete || !this->writeNote(legacyFolder, userDataFolder)) {
        return std::nullopt;
    }
    return copied;
}

bool LegacyUserDataFolderMigration::writeNote(const std::filesystem::path& legacyFolder,
                                              const std::filesystem::path& userDataFolder) const {
    std::ofstream note(legacyFolder / noteFileName, std::ios::binary);
    note << "\xEF\xBB\xBF"
         << "END used this folder by mistake: Windows read the name of your Documents folder in the wrong\r\n"
         << "code page. The game now uses the right folder:\r\n\r\n"
         << utf8(userDataFolder.native()) << "\r\n\r\n"
         << "Every file of this folder that the right one did not have was copied there (saves, Options.ini,\r\n"
         << "replays, maps). Nothing was deleted or replaced. Once you have checked that your saves and maps\r\n"
         << "are there, you may delete this folder.\r\n";
    return bool(note);
}

void LegacyUserDataFolderMigration::run(std::string_view userDataFolder) const {
    if (::GetACP() != CP_UTF8) {
        fprintf(stderr,
                "[UserData] the process does not run with the UTF-8 code page (Windows before 10 1903?): "
                "a user data folder with letters outside code page %u will not work\n",
                ::GetACP());
        return;
    }
    const std::optional<std::filesystem::path> legacy = this->legacyFolder(userDataFolder, this->systemAnsiCodePage());
    if (!legacy) {
        return;
    }
    const std::optional<std::size_t> copied = this->migrate(*legacy, this->pathFromUtf8(userDataFolder));
    if (!copied) {
        fprintf(stderr,
                "[UserData] the files of the old user data folder '%s' were not all copied; the next start "
                "tries again\n",
                utf8(legacy->native()).c_str());
    } else if (*copied > 0) {
        fprintf(stderr,
                "[UserData] copied %zu files of the old user data folder '%s' to '%.*s'\n",
                *copied,
                utf8(legacy->native()).c_str(),
                int(userDataFolder.size()),
                userDataFolder.data());
    }
}
