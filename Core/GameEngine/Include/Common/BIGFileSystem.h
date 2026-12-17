/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

//////// BIGFileSystem.h ///////////////////////////
// Bryan Cleveland, August 2002
/////////////////////////////////////////////////////////////

#pragma once

#include "Common/ArchiveFileSystem.h"

class BIGFileSystem : public ArchiveFileSystem {
  public:
    BIGFileSystem();
    ~BIGFileSystem() override;

    void init() override;
    void update() override;
    void reset() override;
    void postProcessLoad() override;

    // GeneralsX @refactor fnc12 08/12/2026 "override" without "virtual".

    // ArchiveFile operations
    void closeAllArchiveFiles() override;  ///< Close all Archivefiles currently open

    // File operations
    ArchiveFile* openArchiveFile(const Char* filename) override;
    void closeArchiveFile(const Char* filename) override;
    void closeAllFiles() override;  ///< Close all files associated with ArchiveFiles

    Bool loadArchiveFilesFromDirectory(AsciiString dir, AsciiString fileMask, Bool overwrite = FALSE) override;

    // GeneralsX @bugfix UnicodeApocalypse 11/09/2026 allowPatchPrecedence=FALSE for fallback asset
    // roots so their Patch*.big can't outrank content already loaded from the primary root.
    Bool
    loadArchiveFilesFromDirectory(AsciiString dir, AsciiString fileMask, Bool overwrite, Bool allowPatchPrecedence);

    Bool loadBigFilesFromDirectory(AsciiString dir, AsciiString fileMask, Bool overwrite = FALSE) {
        return loadArchiveFilesFromDirectory(dir, fileMask, overwrite);
    }
    Bool loadBigFilesFromDirectory(AsciiString dir, AsciiString fileMask, Bool overwrite, Bool allowPatchPrecedence) {
        return loadArchiveFilesFromDirectory(dir, fileMask, overwrite, allowPatchPrecedence);
    }

    void loadMods() override;

  protected:
    // GeneralsX @feature fnc12 08/12/2026 END's own archives (generalsx*.big, EndMaps.big) come with END, not with the
    // player's game data: they are mounted from END's folder (the executable's; on macOS also END.app's Resources)
    // after the game data, over it. The launchers no longer copy them into the game's folder.
    void loadEndArchives(const AsciiString& primaryAssetsDirectory);

    // GeneralsX @bugfix UnicodeApocalypse 11/09/2026 Opens one BIG file and merges it into the directory tree.
    // Returns TRUE if opened and added.
    Bool loadOneArchiveFile(const AsciiString& archivePath, Bool overwrite);
};
