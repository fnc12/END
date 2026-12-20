#pragma once

#include "Common/AsciiString.h"

// The folders GameState reads and writes: the save folder and the two map folders a save file's map path is made
// portable against, and whether a path lies in one of them. GameState gets them through its constructor, so a test
// gives it folders of its own.
class GameStateFolders {
  public:
    virtual ~GameStateFolders() = default;

    // The folder of the save files, ending in a path separator.
    virtual AsciiString getSaveDirectory() const = 0;

    // The game's map folder (MapCache::getMapDir), without a trailing path separator.
    virtual AsciiString getMapDirectory() const = 0;

    // The player's map folder (MapCache::getUserMapDir), without a trailing path separator.
    virtual AsciiString getUserMapDirectory() const = 0;

    // Whether the path, once normalized (no "." or ".." left), lies in the directory (FileSystem::isPathInDirectory).
    virtual Bool isPathInDirectory(const AsciiString& path, const AsciiString& directory) const = 0;
};
