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

// AutoReplayKeeper with the replay folder it is given (ReplayFilesMock): one test case per function, a section per
// branch: the calls it makes to the folder (exactly these, no others) and what it answers. The game keeps the replays
// of the last AutoReplayKeeper::keptReplayCount matches next to "Last Replay" and never touches a replay the player
// saved by a name.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include "Common/AutoReplayKeeper.h"

#include "ReplayFilesMock.h"

#include <algorithm>
#include <format>
#include <string>
#include <string_view>
#include <vector>

namespace {
    using Call = ReplayFilesMock::Call;
    using GetReplayFileNamesCall = ReplayFilesMock::GetReplayFileNamesCall;
    using CopyReplayFileCall = ReplayFilesMock::CopyReplayFileCall;
    using DeleteReplayFileCall = ReplayFilesMock::DeleteReplayFileCall;

    SYSTEMTIME makeTime(int year, int month, int day, int hour, int minute, int second) {
        SYSTEMTIME time = {};
        time.wYear = static_cast<WORD>(year);
        time.wMonth = static_cast<WORD>(month);
        time.wDay = static_cast<WORD>(day);
        time.wHour = static_cast<WORD>(hour);
        time.wMinute = static_cast<WORD>(minute);
        time.wSecond = static_cast<WORD>(second);
        return time;
    }

    // The auto replay of a match on 30.12.2026 that started at 10:00 plus the given minutes, on Tournament Desert.
    std::string autoReplayAt(int minutes) {
        return std::format("Auto 2026-12-30 {:02d}-{:02d}-00 Tournament Desert.rep", 10 + minutes / 60, minutes % 60);
    }

    // Replays the player saved by a name, and names that only look like auto replays: never deleted.
    const std::vector<std::string> playerReplayNames = {
        "00000000.rep",
        "3cors.rep",
        "pig.rep",
        "Auto save.rep",
        "Auto 2026-12-30.rep",
        "Auto 2026-12-30 10-00-00x.rep",
        "auto 2026-12-30 10-00-00 Tournament Desert.rep",
        "My Auto 2026-12-30 10-00-00 Tournament Desert.rep",
    };
}

TEST_CASE("AutoReplayKeeper", "[keepReplay]") {
    ReplayFilesMock replayFilesMock;
    AutoReplayKeeper autoReplayKeeper(replayFilesMock, ".rep");
    const SYSTEMTIME startTime = makeTime(2026, 12, 30, 14, 5, 33);
    const std::string newReplay = "Auto 2026-12-30 14-05-33 Tournament Desert.rep";

    SECTION("the finished replay is copied to an auto replay; with at most 10 auto replays none is deleted") {
        const int autoReplayCount = GENERATE(0, 5, 9);
        replayFilesMock.replayFileNames = playerReplayNames;
        for (int index = 0; index < autoReplayCount; ++index) {
            replayFilesMock.replayFileNames.push_back(autoReplayAt(index));
        }
        replayFilesMock.replayFileNames.push_back(newReplay);

        const std::string keptFileName =
            autoReplayKeeper.keepReplay("00000000.rep", startTime, "Maps\\Tournament Desert\\Tournament Desert.map");

        CHECK(keptFileName == newReplay);
        const std::vector<Call> expectedCalls = {
            CopyReplayFileCall{"00000000.rep", newReplay},
            GetReplayFileNamesCall{},
        };
        CHECK(replayFilesMock.calls == expectedCalls);
    }

    SECTION("the 11th auto replay deletes the oldest auto one only, never a replay saved by a name") {
        replayFilesMock.replayFileNames = playerReplayNames;
        for (int index = 9; index >= 0; --index) {
            replayFilesMock.replayFileNames.push_back(autoReplayAt(index));
        }
        replayFilesMock.replayFileNames.push_back(newReplay);

        const std::string keptFileName =
            autoReplayKeeper.keepReplay("00000000.rep", startTime, "Maps/Tournament Desert/Tournament Desert.map");

        CHECK(keptFileName == newReplay);
        const std::vector<Call> expectedCalls = {
            CopyReplayFileCall{"00000000.rep", newReplay},
            GetReplayFileNamesCall{},
            DeleteReplayFileCall{autoReplayAt(0)},
        };
        CHECK(replayFilesMock.calls == expectedCalls);
    }

    SECTION("a name that is taken already (a match started in the same second) gets the next number") {
        replayFilesMock.copyReplayFileResults = {false, false};
        replayFilesMock.replayFileNames = {"Auto 2026-12-30 14-05-33 Tournament Desert (3).rep"};

        const std::string keptFileName =
            autoReplayKeeper.keepReplay("00000000.rep", startTime, "Maps\\Tournament Desert\\Tournament Desert.map");

        CHECK(keptFileName == "Auto 2026-12-30 14-05-33 Tournament Desert (3).rep");
        const std::vector<Call> expectedCalls = {
            CopyReplayFileCall{"00000000.rep", newReplay},
            CopyReplayFileCall{"00000000.rep", "Auto 2026-12-30 14-05-33 Tournament Desert (2).rep"},
            CopyReplayFileCall{"00000000.rep", "Auto 2026-12-30 14-05-33 Tournament Desert (3).rep"},
            GetReplayFileNamesCall{},
        };
        CHECK(replayFilesMock.calls == expectedCalls);
    }

    SECTION("a replay that cannot be copied keeps nothing and deletes nothing") {
        replayFilesMock.copyReplayFileResults.assign(AutoReplayKeeper::keptReplayCount, false);

        const std::string keptFileName = autoReplayKeeper.keepReplay("00000000.rep", startTime, "");

        CHECK(keptFileName.empty());
        std::vector<Call> expectedCalls = {
            CopyReplayFileCall{"00000000.rep", "Auto 2026-12-30 14-05-33.rep"},
        };
        for (std::size_t number = 2; number <= AutoReplayKeeper::keptReplayCount; ++number) {
            expectedCalls.push_back(
                CopyReplayFileCall{"00000000.rep", std::format("Auto 2026-12-30 14-05-33 ({}).rep", number)});
        }
        CHECK(replayFilesMock.calls == expectedCalls);
    }
}

TEST_CASE("AutoReplayKeeper", "[deleteOldAutoReplays]") {
    ReplayFilesMock replayFilesMock;
    AutoReplayKeeper autoReplayKeeper(replayFilesMock, ".rep");

    SECTION("10 auto replays or fewer: nothing is deleted") {
        const int autoReplayCount = GENERATE(0, 1, 10);
        replayFilesMock.replayFileNames = playerReplayNames;
        for (int index = 0; index < autoReplayCount; ++index) {
            replayFilesMock.replayFileNames.push_back(autoReplayAt(index));
        }

        autoReplayKeeper.deleteOldAutoReplays();

        const std::vector<Call> expectedCalls = {GetReplayFileNamesCall{}};
        CHECK(replayFilesMock.calls == expectedCalls);
    }

    SECTION("more than 10: the oldest by their start are deleted, oldest first, whatever order the folder lists") {
        replayFilesMock.replayFileNames = playerReplayNames;
        // Listed out of order, with other maps (the map is not what sorts them) and the extension in capitals.
        const std::vector<std::string> autoReplayNames = {
            autoReplayAt(5),
            "Auto 2026-12-30 10-02-00 Zebra Lake.rep",
            autoReplayAt(12),
            "Auto 2025-01-01 23-59-59 Alpine Assault.REP",
            autoReplayAt(7),
            autoReplayAt(1),
            autoReplayAt(3),
            "Auto 2026-12-30 10-06-00.rep",
            autoReplayAt(11),
            autoReplayAt(4),
            autoReplayAt(9),
            autoReplayAt(8),
            autoReplayAt(10),
        };
        replayFilesMock.replayFileNames.insert(replayFilesMock.replayFileNames.end(),
                                               autoReplayNames.begin(),
                                               autoReplayNames.end());

        autoReplayKeeper.deleteOldAutoReplays();

        const std::vector<Call> expectedCalls = {
            GetReplayFileNamesCall{},
            DeleteReplayFileCall{"Auto 2025-01-01 23-59-59 Alpine Assault.REP"},
            DeleteReplayFileCall{autoReplayAt(1)},
            DeleteReplayFileCall{"Auto 2026-12-30 10-02-00 Zebra Lake.rep"},
        };
        CHECK(replayFilesMock.calls == expectedCalls);
    }

    SECTION("matches started in the same second: the numbered copies are the newer ones") {
        replayFilesMock.replayFileNames = {
            "Auto 2026-12-30 10-00-00 Map (10).rep",
            "Auto 2026-12-30 10-00-00 Map (2).rep",
            "Auto 2026-12-30 10-00-00 Map.rep",
        };
        for (int index = 1; index <= 9; ++index) {
            replayFilesMock.replayFileNames.push_back(autoReplayAt(index));
        }

        autoReplayKeeper.deleteOldAutoReplays();

        const std::vector<Call> expectedCalls = {
            GetReplayFileNamesCall{},
            DeleteReplayFileCall{"Auto 2026-12-30 10-00-00 Map.rep"},
            DeleteReplayFileCall{"Auto 2026-12-30 10-00-00 Map (2).rep"},
        };
        CHECK(replayFilesMock.calls == expectedCalls);
    }

    SECTION("a replay that cannot be deleted is skipped: the next oldest are still deleted, no more") {
        replayFilesMock.deleteReplayFileResult = false;
        for (int index = 0; index < 12; ++index) {
            replayFilesMock.replayFileNames.push_back(autoReplayAt(index));
        }

        autoReplayKeeper.deleteOldAutoReplays();

        const std::vector<Call> expectedCalls = {
            GetReplayFileNamesCall{},
            DeleteReplayFileCall{autoReplayAt(0)},
            DeleteReplayFileCall{autoReplayAt(1)},
        };
        CHECK(replayFilesMock.calls == expectedCalls);
    }
}

TEST_CASE("AutoReplayKeeper", "[makeFileName]") {
    ReplayFilesMock replayFilesMock;
    AutoReplayKeeper autoReplayKeeper(replayFilesMock, ".rep");

    const auto [mapPath, number, expectedFileName] = GENERATE(table<std::string, int, std::string>({
        {"Maps\\Tournament Desert\\Tournament Desert.map", 1, "Auto 2026-01-02 03-04-05 Tournament Desert.rep"},
        {"Maps/HormuzTest/HormuzTest.endmap", 1, "Auto 2026-01-02 03-04-05 HormuzTest.rep"},
        {"Maps\\Tournament Desert\\Tournament Desert.map", 2, "Auto 2026-01-02 03-04-05 Tournament Desert (2).rep"},
        {"", 1, "Auto 2026-01-02 03-04-05.rep"},
        {"", 10, "Auto 2026-01-02 03-04-05 (10).rep"},
    }));

    CHECK(autoReplayKeeper.makeFileName(makeTime(2026, 1, 2, 3, 4, 5), mapPath, number) == expectedFileName);
    CHECK(autoReplayKeeper.isAutoReplayFileName(expectedFileName));
    CHECK(replayFilesMock.calls.empty());
}

TEST_CASE("AutoReplayKeeper", "[isAutoReplayFileName]") {
    ReplayFilesMock replayFilesMock;
    AutoReplayKeeper autoReplayKeeper(replayFilesMock, ".rep");

    SECTION("auto replays") {
        const std::string fileName = GENERATE("Auto 2026-12-30 14-05-33.rep",
                                              "Auto 2026-12-30 14-05-33 Tournament Desert.rep",
                                              "Auto 2026-12-30 14-05-33 Tournament Desert (2).rep",
                                              "Auto 2026-12-30 14-05-33 x.REP");

        CHECK(autoReplayKeeper.isAutoReplayFileName(fileName));
    }

    SECTION("other replays") {
        const std::string fileName =
            GENERATE(Catch::Generators::from_range(playerReplayNames.begin(), playerReplayNames.end()));

        CHECK_FALSE(autoReplayKeeper.isAutoReplayFileName(fileName));
    }

    SECTION("not replays or broken dates") {
        const std::string fileName = GENERATE("Auto 2026-12-30 14-05-33 Tournament Desert.txt",
                                              "Auto 2026-12-30 14-05-33",
                                              "Auto 2026-12-30 14-05-3a.rep",
                                              "Auto 2026/12/30 14-05-33.rep",
                                              "Auto 2026-12-30 14-05-33 .rep",
                                              "");

        CHECK_FALSE(autoReplayKeeper.isAutoReplayFileName(fileName));
    }
    CHECK(replayFilesMock.calls.empty());
}

TEST_CASE("AutoReplayKeeper", "[makeMapName]") {
    const auto [mapPath, expectedMapName] = GENERATE(table<std::string, std::string>({
        {"Maps\\Tournament Desert\\Tournament Desert.map", "Tournament Desert"},
        {"maps/bay of pigs/bay of pigs.endmap", "bay of pigs"},
        {"Tournament Desert.map", "Tournament Desert"},
        {"NoExtension", "NoExtension"},
        {"Maps\\Odd\\a:b*c?d\"e<f>g|h.map", "a_b_c_d_e_f_g_h"},
        {"Maps\\Odd\\  spaced  .map", "spaced"},
        {"", ""},
        {"Maps\\Folder\\", ""},
        {"Maps/" + std::string(100, 'm') + ".map", std::string(AutoReplayKeeper::maximumMapNameLength, 'm')},
        // Cut in the middle of a two byte UTF-8 character ("\xD0\x96" is Cyrillic Zhe): the character goes.
        {"Maps/" + std::string(AutoReplayKeeper::maximumMapNameLength - 1, 'm') + "\xD0\x96.map",
         std::string(AutoReplayKeeper::maximumMapNameLength - 1, 'm')},
        {"Maps/" + std::string(AutoReplayKeeper::maximumMapNameLength - 2, 'm') + "\xD0\x96.map",
         std::string(AutoReplayKeeper::maximumMapNameLength - 2, 'm') + "\xD0\x96"},
    }));

    CHECK(AutoReplayKeeper::makeMapName(mapPath) == expectedMapName);
}
