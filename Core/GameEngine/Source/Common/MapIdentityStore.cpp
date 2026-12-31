/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/MapIdentityStore.h"

#include <fstream>
#include <system_error>

MapIdentityStore::MapIdentityStore(std::optional<std::filesystem::path> filePath, std::string build) :
    filePath(std::move(filePath)), build(std::move(build)) {}

MapIdentityText::Records MapIdentityStore::load() const {
    if (!this->filePath || this->build.empty()) {
        return {};
    }
    std::ifstream stream(*this->filePath, std::ios::binary | std::ios::ate);
    if (!stream) {
        return {};
    }
    const std::streamoff size = stream.tellg();
    if (size < 0) {
        return {};
    }
    std::string text(static_cast<std::size_t>(size), '\0');
    stream.seekg(0, std::ios::beg);
    if (!stream.read(text.data(), static_cast<std::streamsize>(text.size()))) {
        return {};
    }
    const MapIdentityText mapIdentityText;
    return mapIdentityText.read(this->build, text);
}

bool MapIdentityStore::save(const MapIdentityText::Records& records) const {
    if (!this->filePath || this->build.empty()) {
        return false;
    }
    std::error_code error;
    std::filesystem::create_directories(this->filePath->parent_path(), error);
    const MapIdentityText mapIdentityText;
    const std::string text = mapIdentityText.write(this->build, records);
    std::filesystem::path temporaryPath = *this->filePath;
    temporaryPath += ".tmp";
    {
        std::ofstream stream(temporaryPath, std::ios::binary | std::ios::trunc);
        if (!stream) {
            return false;
        }
        stream.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!stream) {
            return false;
        }
    }
    std::filesystem::rename(temporaryPath, *this->filePath, error);
    if (error) {
        std::filesystem::remove(temporaryPath, error);
        return false;
    }
    return true;
}
