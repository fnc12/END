#pragma once

#include "Common/GameStateFolders.h"

// The game's folders: the save folder under the player's data folder (GlobalData::getPath_UserData) and the map
// cache's map folders, read at every call (the map cache is made after GameState); paths are checked by the file
// system.
class GameStateFoldersImpl final : public GameStateFolders {
  public:
    AsciiString getSaveDirectory() const override;
    AsciiString getMapDirectory() const override;
    AsciiString getUserMapDirectory() const override;
    Bool isPathInDirectory(const AsciiString& path, const AsciiString& directory) const override;
};
