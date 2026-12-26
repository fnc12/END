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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/GameModelFiles.h"

#include "Common/file.h"
#include "Common/FileSystem.h"

#include <algorithm>
#include <cctype>
#include <string>

bool GameModelFiles::exists(std::string_view path) const {
    return TheFileSystem != nullptr && TheFileSystem->doesFileExist(std::string(path).c_str());
}

bool GameModelFiles::read(std::string_view path, std::string& out) const {
    return this->readPrefix(path, UINT32_MAX, out);
}

bool GameModelFiles::readPrefix(std::string_view path, std::uint32_t maxBytes, std::string& out) const {
    if (TheFileSystem == nullptr) {
        return false;
    }
    File* file = TheFileSystem->openFile(std::string(path).c_str(), File::READ | File::BINARY);
    if (file == nullptr) {
        return false;
    }
    const Int size = file->size();
    out.resize(size_t(std::min<std::int64_t>(std::max<Int>(size, 0), maxBytes)));
    const Int read = out.empty() ? 0 : file->read(out.data(), Int(out.size()));
    file->close();
    return read == Int(out.size());
}

void GameModelFiles::visitModelPaths(const std::function<void(std::string_view)>& visit) const {
    if (TheFileSystem == nullptr) {
        return;
    }
    FilenameList filenameList;
    TheFileSystem->getFileListInDirectory("Art/W3D/", "*.w3d", filenameList, TRUE);
    for (const AsciiString& filename: filenameList) {
        // The model reader's form: lower case with '/' separators, from "art/w3d/".
        std::string path(filename.str());
        std::replace(path.begin(), path.end(), '\\', '/');
        std::transform(path.begin(), path.end(), path.begin(), [](unsigned char c) {
            return char(std::tolower(c));
        });
        const size_t folder = path.find("art/w3d/");
        if (folder != std::string::npos) {
            visit(std::string_view(path).substr(folder));
        }
    }
}
