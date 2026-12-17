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

// GeneralsX @feature fnc12 10/12/2026 Paths as text (Common/GameDataPathText.h).

#include "Common/GameDataPathText.h"

namespace {
    bool isSeparator(char character) {
        return character == '/' || character == '\\';
    }
}

std::string GameDataPathText::join(std::string_view folder, std::string_view name) const {
    std::string path(folder);
    if (!path.empty() && !isSeparator(path.back())) {
        // The separator the folder uses: "C:\Users\me" goes on with "\".
        const bool windowsStyle = path.find('\\') != std::string::npos && path.find('/') == std::string::npos;
        path.push_back(windowsStyle ? '\\' : '/');
    }
    path.append(name);
    return path;
}

std::string GameDataPathText::withoutTrailingSeparator(std::string_view path) const {
    while (path.size() > 1 && isSeparator(path.back())) {
        path.remove_suffix(1);
    }
    return std::string(path);
}

std::string GameDataPathText::parent(std::string_view path) const {
    const std::string trimmed = this->withoutTrailingSeparator(path);
    const size_t separator = trimmed.find_last_of("/\\");
    if (separator == std::string::npos || trimmed.size() == 1) {
        return std::string();
    }
    if (separator == 0) {
        return trimmed.substr(0, 1);
    }
    // "C:\Games" is in "C:\", not in "C:".
    if (separator == 2 && trimmed.at(1) == ':') {
        return trimmed.substr(0, 3);
    }
    return trimmed.substr(0, separator);
}

std::string GameDataPathText::name(std::string_view path) const {
    const std::string trimmed = this->withoutTrailingSeparator(path);
    const size_t separator = trimmed.find_last_of("/\\");
    return separator == std::string::npos ? trimmed : trimmed.substr(separator + 1);
}
