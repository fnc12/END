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

#include "Common/MapFileStampsImpl.h"

#include "Common/FileSystem.h"

MapFileStamp MapFileStampsImpl::stamp(std::string_view path) const {
    MapFileStamp mapFileStamp;
    mapFileStamp.path = std::string(path);
    if (TheFileSystem == nullptr) {
        return mapFileStamp;
    }
    FileInfo fileInfo;
    if (!TheFileSystem->getFileInfo(AsciiString(path.data(), static_cast<int>(path.size())), &fileInfo)) {
        return mapFileStamp;
    }
    mapFileStamp.exists = true;
    mapFileStamp.size = fileInfo.size();
    mapFileStamp.timestamp = fileInfo.timestamp();
    return mapFileStamp;
}
