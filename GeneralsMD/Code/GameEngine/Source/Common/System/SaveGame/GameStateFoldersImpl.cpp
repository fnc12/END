#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/GameStateFoldersImpl.h"

#include "Common/FileSystem.h"
#include "Common/GlobalData.h"
#include "GameClient/MapUtil.h"

AsciiString GameStateFoldersImpl::getSaveDirectory() const {
    AsciiString saveDirectory = TheGlobalData->getPath_UserData();
    // A POSIX separator on other systems than Windows, so the saves go into a real Save folder.
#ifdef _WIN32
    saveDirectory.concat("Save\\");
#else
    saveDirectory.concat("Save/");
#endif
    return saveDirectory;
}

AsciiString GameStateFoldersImpl::getMapDirectory() const {
    return TheMapCache->getMapDir();
}

AsciiString GameStateFoldersImpl::getUserMapDirectory() const {
    return TheMapCache->getUserMapDir();
}

Bool GameStateFoldersImpl::isPathInDirectory(const AsciiString& path, const AsciiString& directory) const {
    return FileSystem::isPathInDirectory(path, directory);
}
