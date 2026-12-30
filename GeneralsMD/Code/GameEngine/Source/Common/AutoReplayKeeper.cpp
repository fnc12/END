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

#include "Common/AutoReplayKeeper.h"

#include "Common/ReplayFiles.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <utility>
#include <vector>

AutoReplayKeeper::AutoReplayKeeper(ReplayFiles& replayFiles, std::string replayExtension) :
    replayFiles(replayFiles), replayExtension(std::move(replayExtension)) {}

std::string AutoReplayKeeper::keepReplay(std::string_view replayFileName,
                                         const SYSTEMTIME& startTime,
                                         std::string_view mapPath) {
    for (int number = 1; number <= static_cast<int>(keptReplayCount); ++number) {
        std::string autoReplayFileName = this->makeFileName(startTime, mapPath, number);
        if (this->replayFiles.copyReplayFile(replayFileName, autoReplayFileName)) {
            this->deleteOldAutoReplays();
            return autoReplayFileName;
        }
    }
    return {};
}

void AutoReplayKeeper::deleteOldAutoReplays() {
    std::vector<std::string> autoReplayFileNames = this->replayFiles.getReplayFileNames();
    std::erase_if(autoReplayFileNames,
                  [this](const std::string& fileName) { return !this->isAutoReplayFileName(fileName); });
    if (autoReplayFileNames.size() <= keptReplayCount) {
        return;
    }
    std::sort(autoReplayFileNames.begin(), autoReplayFileNames.end(), isOlderAutoReplay);
    const std::size_t deletedCount = autoReplayFileNames.size() - keptReplayCount;
    for (std::size_t index = 0; index < deletedCount; ++index) {
        this->replayFiles.deleteReplayFile(autoReplayFileNames.at(index));
    }
}

std::string AutoReplayKeeper::makeFileName(const SYSTEMTIME& startTime, std::string_view mapPath, int number) const {
    std::string fileName = std::format("{}{:04d}-{:02d}-{:02d} {:02d}-{:02d}-{:02d}",
                                       fileNamePrefix,
                                       startTime.wYear,
                                       startTime.wMonth,
                                       startTime.wDay,
                                       startTime.wHour,
                                       startTime.wMinute,
                                       startTime.wSecond);
    const std::string mapName = makeMapName(mapPath);
    if (!mapName.empty()) {
        fileName.append(" ");
        fileName.append(mapName);
    }
    if (number > 1) {
        fileName.append(std::format(" ({})", number));
    }
    fileName.append(this->replayExtension);
    return fileName;
}

bool AutoReplayKeeper::isAutoReplayFileName(std::string_view fileName) const {
    const std::size_t shortestSize = fileNamePrefix.size() + startTimePattern.size() + this->replayExtension.size();
    if (fileName.size() < shortestSize || !fileName.starts_with(fileNamePrefix)) {
        return false;
    }
    const std::string_view extension = fileName.substr(fileName.size() - this->replayExtension.size());
    if (!equalsNoCase(extension, this->replayExtension)) {
        return false;
    }
    const std::string_view startTime = fileName.substr(fileNamePrefix.size(), startTimePattern.size());
    for (std::size_t index = 0; index < startTimePattern.size(); ++index) {
        const char character = startTime.at(index);
        const char patternCharacter = startTimePattern.at(index);
        if (patternCharacter == '9') {
            if (!std::isdigit(static_cast<unsigned char>(character))) {
                return false;
            }
        } else if (character != patternCharacter) {
            return false;
        }
    }
    // After the start time: the extension, or a space and the map name and/or number (not starting with a space).
    const std::string_view rest = fileName.substr(fileNamePrefix.size() + startTimePattern.size(),
                                                  fileName.size() - shortestSize);
    if (rest.empty()) {
        return true;
    }
    return rest.size() >= 2 && rest.at(0) == ' ' && rest.at(1) != ' ';
}

std::string AutoReplayKeeper::makeMapName(std::string_view mapPath) {
    std::string_view mapName = mapPath;
    if (const std::size_t separator = mapName.find_last_of("/\\"); separator != std::string_view::npos) {
        mapName.remove_prefix(separator + 1);
    }
    if (const std::size_t dot = mapName.find_last_of('.'); dot != std::string_view::npos) {
        mapName = mapName.substr(0, dot);
    }
    std::string fileNamePart;
    for (const char character: mapName) {
        if (isCharacterAllowedInFileName(character)) {
            fileNamePart.push_back(character);
        } else {
            fileNamePart.push_back('_');
        }
    }
    const std::size_t first = fileNamePart.find_first_not_of(' ');
    if (first == std::string::npos) {
        return {};
    }
    const std::size_t last = fileNamePart.find_last_not_of(' ');
    fileNamePart = fileNamePart.substr(first, last - first + 1);
    if (fileNamePart.size() > maximumMapNameLength) {
        // Not cut in the middle of a UTF-8 character, and no space left at the end.
        fileNamePart.resize(maximumMapNameLength);
        removeIncompleteLastCharacter(fileNamePart);
        while (!fileNamePart.empty() && fileNamePart.back() == ' ') {
            fileNamePart.pop_back();
        }
    }
    return fileNamePart;
}

bool AutoReplayKeeper::equalsNoCase(std::string_view left, std::string_view right) {
    return std::equal(left.begin(), left.end(), right.begin(), right.end(), [](char leftChar, char rightChar) {
        return std::tolower(static_cast<unsigned char>(leftChar)) == std::tolower(static_cast<unsigned char>(rightChar));
    });
}

bool AutoReplayKeeper::isCharacterAllowedInFileName(char character) {
    if (static_cast<unsigned char>(character) < 0x20) {
        return false;
    }
    constexpr std::string_view forbiddenCharacters = "<>:\"/\\|?*";
    return forbiddenCharacters.find(character) == std::string_view::npos;
}

bool AutoReplayKeeper::isOlderAutoReplay(const std::string& left, const std::string& right) {
    const std::string_view leftStart = std::string_view(left).substr(fileNamePrefix.size(), startTimePattern.size());
    const std::string_view rightStart = std::string_view(right).substr(fileNamePrefix.size(), startTimePattern.size());
    if (leftStart != rightStart) {
        return leftStart < rightStart;
    }
    if (left.size() != right.size()) {
        return left.size() < right.size();
    }
    return left < right;
}

void AutoReplayKeeper::removeIncompleteLastCharacter(std::string& text) {
    std::size_t lastStart = text.size();
    while (lastStart > 0 && (static_cast<unsigned char>(text.at(lastStart - 1)) & 0xC0) == 0x80 &&
           text.size() - lastStart < 3) {
        --lastStart;
    }
    if (lastStart == 0) {
        return;
    }
    const unsigned char leadByte = static_cast<unsigned char>(text.at(lastStart - 1));
    std::size_t characterSize = 1;
    if ((leadByte & 0xE0) == 0xC0) {
        characterSize = 2;
    } else if ((leadByte & 0xF0) == 0xE0) {
        characterSize = 3;
    } else if ((leadByte & 0xF8) == 0xF0) {
        characterSize = 4;
    }
    if (text.size() - (lastStart - 1) < characterSize) {
        text.resize(lastStart - 1);
    }
}
