#pragma once

#include "Common/GameStateFolders.h"

// Folders for GameState in the tests: fixed paths under a root that never exists on disk (nothing is read or written),
// and a path check by text alone: the path, with "." and ".." resolved, starts with the directory.
class FakeGameStateFolders : public GameStateFolders {
  public:
    // "<root>userdata<separator>save<separator>", "<root>maps", "<root>userdata<separator>maps" with the platform's
    // separator; the root is "c:\endtest\" on Windows and "/endtest/" elsewhere, all lower case (Windows lowers the
    // real map paths GameState makes).
    FakeGameStateFolders();

    AsciiString getSaveDirectory() const override;
    AsciiString getMapDirectory() const override;
    AsciiString getUserMapDirectory() const override;
    Bool isPathInDirectory(const AsciiString& path, const AsciiString& directory) const override;

    // The root with the parts joined by the platform's separator, e.g. nativePath({"maps", "alpine"}).
    static AsciiString nativePath(std::initializer_list<const char*> parts);

  private:
    AsciiString saveDirectory;
    AsciiString mapDirectory;
    AsciiString userMapDirectory;
};
