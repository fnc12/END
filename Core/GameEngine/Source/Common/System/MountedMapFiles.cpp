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

#include "PreRTS.h"

#include "Common/MountedMapFiles.h"

#include "Common/FileSystem.h"

std::string MountedMapFiles::keyOf(std::string_view path) const {
    const std::string pathText(path);
    Char keyBuffer[_MAX_PATH];
    if (!FileSystem::makePathKey(keyBuffer, ARRAY_SIZE(keyBuffer), pathText.c_str())) {
        return {};
    }
    return keyBuffer;
}

void MountedMapFiles::add(std::string_view path, const std::vector<char>& bytes) {
    const std::string key = this->keyOf(path);
    if (key.empty()) {
        return;
    }
    this->filesByKey.insert_or_assign(key, bytes);
}

void MountedMapFiles::clear() {
    this->filesByKey.clear();
}

bool MountedMapFiles::isEmpty() const {
    return this->filesByKey.empty();
}

const std::vector<char>* MountedMapFiles::find(std::string_view path) const {
    if (this->filesByKey.empty()) {
        return nullptr;
    }
    const auto found = this->filesByKey.find(this->keyOf(path));
    if (found == this->filesByKey.end()) {
        return nullptr;
    }
    return &found->second;
}

std::vector<std::string> MountedMapFiles::keys() const {
    std::vector<std::string> result;
    for (const auto& [key, bytes]: this->filesByKey) {
        result.push_back(key);
    }
    return result;
}
