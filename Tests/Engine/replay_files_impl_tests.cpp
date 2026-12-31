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

// ReplayFilesImpl on a folder of its own in the system's temporary folder: one test case per function, a section
// per branch. The real files: listed, copied (never over a file that is there) and deleted.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/ReplayFilesImpl.h"

#include "TemporaryReplayFolder.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

TEST_CASE("ReplayFilesImpl", "[getReplayFileNames]") {
    TemporaryReplayFolder temporaryReplayFolder;
    ReplayFilesImpl replayFilesImpl(temporaryReplayFolder.getDirectory(), ".rep");

    SECTION("the replay files of the folder by their names, the extension in any case; no other files, no folders") {
        temporaryReplayFolder.write("00000000.rep", "a");
        temporaryReplayFolder.write("Auto 2026-12-30 14-05-33 Tournament Desert.rep", "b");
        temporaryReplayFolder.write("pig.REP", "c");
        temporaryReplayFolder.write("notes.txt", "d");
        temporaryReplayFolder.write("rep", "e");
        temporaryReplayFolder.createFolder("folder.rep");

        std::vector<std::string> fileNames = replayFilesImpl.getReplayFileNames();

        std::sort(fileNames.begin(), fileNames.end());
        const std::vector<std::string> expectedFileNames = {
            "00000000.rep",
            "Auto 2026-12-30 14-05-33 Tournament Desert.rep",
            "pig.REP",
        };
        CHECK(fileNames == expectedFileNames);
    }

    SECTION("a folder that is not there has no replays") {
        temporaryReplayFolder.remove();

        CHECK(replayFilesImpl.getReplayFileNames().empty());
    }
}

TEST_CASE("ReplayFilesImpl", "[copyReplayFile]") {
    TemporaryReplayFolder temporaryReplayFolder;
    ReplayFilesImpl replayFilesImpl(temporaryReplayFolder.getDirectory(), ".rep");
    temporaryReplayFolder.write("00000000.rep", "the last match");

    SECTION("a copy under a new name") {
        CHECK(replayFilesImpl.copyReplayFile("00000000.rep", "Auto 2026-12-30 14-05-33.rep"));

        CHECK(temporaryReplayFolder.read("Auto 2026-12-30 14-05-33.rep") == "the last match");
        CHECK(temporaryReplayFolder.read("00000000.rep") == "the last match");
    }

    SECTION("a file of the new name is never overwritten") {
        temporaryReplayFolder.write("pig.rep", "the player's replay");

        CHECK_FALSE(replayFilesImpl.copyReplayFile("00000000.rep", "pig.rep"));

        CHECK(temporaryReplayFolder.read("pig.rep") == "the player's replay");
    }

    SECTION("a replay that is not there is not copied") {
        CHECK_FALSE(replayFilesImpl.copyReplayFile("missing.rep", "Auto 2026-12-30 14-05-33.rep"));

        CHECK_FALSE(temporaryReplayFolder.exists("Auto 2026-12-30 14-05-33.rep"));
    }
}

TEST_CASE("ReplayFilesImpl", "[deleteReplayFile]") {
    TemporaryReplayFolder temporaryReplayFolder;
    ReplayFilesImpl replayFilesImpl(temporaryReplayFolder.getDirectory(), ".rep");

    SECTION("a replay of the folder is deleted, the others stay") {
        temporaryReplayFolder.write("Auto 2026-12-30 14-05-33.rep", "old");
        temporaryReplayFolder.write("pig.rep", "the player's replay");

        CHECK(replayFilesImpl.deleteReplayFile("Auto 2026-12-30 14-05-33.rep"));

        CHECK_FALSE(temporaryReplayFolder.exists("Auto 2026-12-30 14-05-33.rep"));
        CHECK(temporaryReplayFolder.exists("pig.rep"));
    }

    SECTION("a replay that is not there is not deleted") {
        CHECK_FALSE(replayFilesImpl.deleteReplayFile("missing.rep"));
    }
}
