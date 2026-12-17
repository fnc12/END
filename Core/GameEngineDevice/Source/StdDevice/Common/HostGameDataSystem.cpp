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

// GeneralsX @feature fnc12 08/12/2026 The system as GameDataLocator sees it (StdDevice/Common/HostGameDataSystem.h).

#include "StdDevice/Common/HostGameDataSystem.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#include <array>
#include <cstdint>
#else
#include <unistd.h>
#include <array>
#endif

namespace {
    std::filesystem::path pathOf(std::string_view text) {
        return std::filesystem::path(std::string(text));
    }

#ifdef _WIN32
    std::wstring wideText(std::string_view text) {
        if (text.empty()) {
            return std::wstring();
        }
        const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
        std::wstring result(static_cast<size_t>(size), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
        return result;
    }

    std::string utf8Text(std::wstring_view text) {
        if (text.empty()) {
            return std::string();
        }
        const int size =
            WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
        std::string result(static_cast<size_t>(size), '\0');
        WideCharToMultiByte(CP_UTF8,
                            0,
                            text.data(),
                            static_cast<int>(text.size()),
                            result.data(),
                            size,
                            nullptr,
                            nullptr);
        return result;
    }

    std::optional<std::string> registryText(HKEY root, std::string_view keyPath, std::string_view valueName) {
        HKEY key = nullptr;
        if (RegOpenKeyExW(root, wideText(keyPath).c_str(), 0, KEY_READ, &key) != ERROR_SUCCESS) {
            return std::nullopt;
        }
        const std::wstring wideValueName = wideText(valueName);
        DWORD type = 0;
        DWORD size = 0;
        std::optional<std::string> result;
        if (RegQueryValueExW(key, wideValueName.c_str(), nullptr, &type, nullptr, &size) == ERROR_SUCCESS &&
            (type == REG_SZ || type == REG_EXPAND_SZ) && size > 0) {
            std::wstring value(size / sizeof(wchar_t) + 1, L'\0');
            if (RegQueryValueExW(key,
                                 wideValueName.c_str(),
                                 nullptr,
                                 &type,
                                 reinterpret_cast<LPBYTE>(value.data()),
                                 &size) == ERROR_SUCCESS) {
                value.resize(wcsnlen(value.c_str(), value.size()));
                if (!value.empty()) {
                    result = utf8Text(value);
                }
            }
        }
        RegCloseKey(key);
        return result;
    }
#endif
}

std::optional<std::string> HostGameDataSystem::environmentVariable(std::string_view name) const {
    const char* value = std::getenv(std::string(name).c_str());
    if (value == nullptr || value[0] == '\0') {
        return std::nullopt;
    }
    return std::string(value);
}

std::optional<std::string> HostGameDataSystem::currentUserRegistryText(std::string_view keyPath,
                                                                       std::string_view valueName) const {
#ifdef _WIN32
    return registryText(HKEY_CURRENT_USER, keyPath, valueName);
#else
    (void)keyPath;
    (void)valueName;
    return std::nullopt;
#endif
}

std::optional<std::string> HostGameDataSystem::localMachineRegistryText(std::string_view keyPath,
                                                                        std::string_view valueName) const {
#ifdef _WIN32
    return registryText(HKEY_LOCAL_MACHINE, keyPath, valueName);
#else
    (void)keyPath;
    (void)valueName;
    return std::nullopt;
#endif
}

bool HostGameDataSystem::fileExists(std::string_view path) const {
    std::error_code errorCode;
    return std::filesystem::is_regular_file(pathOf(path), errorCode);
}

std::optional<std::string> HostGameDataSystem::readTextFile(std::string_view path) const {
    std::ifstream stream(pathOf(path), std::ios::binary);
    if (!stream) {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

std::vector<std::string> HostGameDataSystem::subdirectories(std::string_view path) const {
    std::vector<std::string> folders;
    std::error_code errorCode;
    for (std::filesystem::directory_iterator iterator(pathOf(path), errorCode), end; !errorCode && iterator != end;
         iterator.increment(errorCode)) {
        std::error_code typeErrorCode;
        if (iterator->is_directory(typeErrorCode)) {
            folders.push_back(iterator->path().string());
        }
    }
    return folders;
}

std::string HostGameDataSystem::executableDirectory() const {
#ifdef _WIN32
    std::wstring buffer(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size()) {
        return std::string();
    }
    buffer.resize(length);
    return utf8Text(std::filesystem::path(buffer).parent_path().wstring());
#elif defined(__APPLE__)
    std::array<char, 4096> buffer{};
    uint32_t size = static_cast<uint32_t>(buffer.size());
    if (_NSGetExecutablePath(buffer.data(), &size) != 0) {
        return std::string();
    }
    return std::filesystem::path(buffer.data()).parent_path().string();
#else
    std::array<char, 4096> buffer{};
    const ssize_t length = readlink("/proc/self/exe", buffer.data(), buffer.size() - 1);
    if (length <= 0) {
        return std::string();
    }
    return std::filesystem::path(std::string(buffer.data(), static_cast<size_t>(length))).parent_path().string();
#endif
}

// GeneralsX @feature fnc12 10/12/2026 The remembered Zero Hour folder (Common/GameDataSettings.h): a temporary file next
// to the file, renamed over it (rename replaces the old file on every system, MoveFileEx on Windows).
bool HostGameDataSystem::writeTextFile(std::string_view path, std::string_view text) const {
    const std::filesystem::path filePath = pathOf(path);
    std::error_code errorCode;
    if (filePath.has_parent_path()) {
        std::filesystem::create_directories(filePath.parent_path(), errorCode);
        if (errorCode) {
            return false;
        }
    }
    std::filesystem::path temporaryPath = filePath;
    temporaryPath += ".new";
    {
        std::ofstream stream(temporaryPath, std::ios::binary | std::ios::trunc);
        if (!stream) {
            return false;
        }
        stream.write(text.data(), static_cast<std::streamsize>(text.size()));
        stream.flush();
        if (!stream) {
            stream.close();
            std::filesystem::remove(temporaryPath, errorCode);
            return false;
        }
    }
    std::filesystem::rename(temporaryPath, filePath, errorCode);
    if (errorCode) {
        std::error_code removeErrorCode;
        std::filesystem::remove(temporaryPath, removeErrorCode);
        return false;
    }
    return true;
}
