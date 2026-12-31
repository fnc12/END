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

#include "Common/ReplayFilesImpl.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <system_error>
#include <utility>

ReplayFilesImpl::ReplayFilesImpl(std::string replayDirectory, std::string replayExtension) :
    replayDirectory(std::move(replayDirectory)), replayExtension(std::move(replayExtension)) {}

std::vector<std::string> ReplayFilesImpl::getReplayFileNames() const {
    std::vector<std::string> fileNames;
    std::error_code errorCode;
    std::filesystem::directory_iterator iterator(std::filesystem::path(this->replayDirectory), errorCode);
    if (errorCode) {
        return fileNames;
    }
    for (const std::filesystem::directory_entry& entry: iterator) {
        std::error_code entryErrorCode;
        if (!entry.is_regular_file(entryErrorCode)) {
            continue;
        }
        std::string fileName = entry.path().filename().string();
        if (this->hasReplayExtension(fileName)) {
            fileNames.push_back(std::move(fileName));
        }
    }
    return fileNames;
}

bool ReplayFilesImpl::copyReplayFile(std::string_view sourceFileName, std::string_view targetFileName) {
    std::error_code errorCode;
    const bool copied = std::filesystem::copy_file(this->getPath(sourceFileName),
                                                   this->getPath(targetFileName),
                                                   std::filesystem::copy_options::none,
                                                   errorCode);
    return copied && !errorCode;
}

bool ReplayFilesImpl::deleteReplayFile(std::string_view fileName) {
    std::error_code errorCode;
    const bool deleted = std::filesystem::remove(this->getPath(fileName), errorCode);
    return deleted && !errorCode;
}

std::filesystem::path ReplayFilesImpl::getPath(std::string_view fileName) const {
    std::string path = this->replayDirectory;
    path.append(fileName);
    return std::filesystem::path(path);
}

bool ReplayFilesImpl::hasReplayExtension(std::string_view fileName) const {
    // A file named only the extension is not a replay.
    if (fileName.size() <= this->replayExtension.size()) {
        return false;
    }
    const std::string_view extension = fileName.substr(fileName.size() - this->replayExtension.size());
    return std::equal(extension.begin(),
                      extension.end(),
                      this->replayExtension.begin(),
                      this->replayExtension.end(),
                      [](char left, char right) {
                          return std::tolower(static_cast<unsigned char>(left)) ==
                                 std::tolower(static_cast<unsigned char>(right));
                      });
}
