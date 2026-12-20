#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "GameStateFoldersMock.h"

AsciiString GameStateFoldersMock::getSaveDirectory() const {
    this->calls.push_back(GetSaveDirectoryCall{});
    return AsciiString(this->saveDirectory.c_str());
}

AsciiString GameStateFoldersMock::getMapDirectory() const {
    this->calls.push_back(GetMapDirectoryCall{});
    return AsciiString(this->mapDirectory.c_str());
}

AsciiString GameStateFoldersMock::getUserMapDirectory() const {
    this->calls.push_back(GetUserMapDirectoryCall{});
    return AsciiString(this->userMapDirectory.c_str());
}

Bool GameStateFoldersMock::isPathInDirectory(const AsciiString& path, const AsciiString& directory) const {
    this->calls.push_back(IsPathInDirectoryCall{path.str(), directory.str()});
    return this->isPathInDirectoryResult;
}
