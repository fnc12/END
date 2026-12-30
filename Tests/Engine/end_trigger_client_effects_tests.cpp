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

// EndTriggerClientEffects (GameLogic/EndTriggerClientEffects.h): the sounds, the music, the camera and the selection of
// the END triggers through EndTriggerClientServicesMock. That the game plays them is the headless trigger test's
// (scripts/qa/maps/run-trigger-client-effects-test-macos.sh) and the windowed check's.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/XferCRC.h"
#include "Common/XferLoad.h"
#include "Common/XferSave.h"
#include "EndTriggerClientServicesMock.h"
#include "GameLogic/EndTriggerClientEffects.h"
#include "TemporaryFile.h"

#include "end_triggers/fixed_point.h"
#include "end_triggers/position.h"

#include <string>
#include <vector>

namespace {
    using Mock = EndTriggerClientServicesMock;

    // The fixed cell of seconds given in thousandths (1500: 1.5 s).
    std::int32_t secondsCell(std::int32_t thousandths) {
        return static_cast<std::int32_t>(std::int64_t{thousandths} * etg::fixedOne / 1000);
    }

    // The test line of frame 7 with these fields.
    Mock::PrintTestLineCall testLine(const std::string& kind, const std::string& fields) {
        return Mock::PrintTestLineCall{"TEST_MAP " + kind + " frame=7 " + fields + "\n"};
    }

    // A mock at frame 7, this computer's player 2, the sound Boom and the track Salsa known, the ground 12 high.
    Mock gameMock() {
        Mock mock;
        mock.frame = 7;
        mock.localPlayer = 2;
        mock.sounds = {"Boom"};
        mock.musicTracks = {"Salsa"};
        mock.ground = 12.0f;
        return mock;
    }
}

TEST_CASE("EndTriggerClientEffects", "[playSound]") {
    Mock mock = gameMock();
    EndTriggerClientEffects endTriggerClientEffects(mock);
    SECTION("a known sound plays for everyone, not in the world") {
        endTriggerClientEffects.playSound("Boom");

        const std::vector<Mock::Call> expectedCalls{
            Mock::HasSoundCall{"Boom"},
            Mock::PlaySoundCall{"Boom"},
            Mock::LogicFrameCall{},
            testLine("trigger_sound", "sound=Boom for=everyone at=nowhere result=played")};
        CHECK(mock.calls == expectedCalls);
    }
    SECTION("a sound the audio manager does not know plays nothing") {
        endTriggerClientEffects.playSound("Salsa");

        const std::vector<Mock::Call> expectedCalls{
            Mock::HasSoundCall{"Salsa"},
            Mock::LogicFrameCall{},
            testLine("trigger_sound", "sound=Salsa for=everyone at=nowhere result=unknown_sound")};
        CHECK(mock.calls == expectedCalls);
    }
}

TEST_CASE("EndTriggerClientEffects", "[playSoundForPlayer]") {
    Mock mock = gameMock();
    EndTriggerClientEffects endTriggerClientEffects(mock);
    SECTION("the sound of this computer's player plays") {
        endTriggerClientEffects.playSoundForPlayer("Boom", 2);

        const std::vector<Mock::Call> expectedCalls{
            Mock::LocalPlayerIndexCall{},
            Mock::HasSoundCall{"Boom"},
            Mock::PlaySoundCall{"Boom"},
            Mock::LogicFrameCall{},
            testLine("trigger_sound", "sound=Boom for=player2 at=nowhere result=played")};
        CHECK(mock.calls == expectedCalls);
    }
    SECTION("the sound of another player plays on his computer only") {
        endTriggerClientEffects.playSoundForPlayer("Boom", 3);

        const std::vector<Mock::Call> expectedCalls{
            Mock::LocalPlayerIndexCall{},
            Mock::HasSoundCall{"Boom"},
            Mock::LogicFrameCall{},
            testLine("trigger_sound", "sound=Boom for=player3 at=nowhere result=other_player")};
        CHECK(mock.calls == expectedCalls);
    }
    SECTION("an unknown sound plays nothing, also for this computer's player") {
        endTriggerClientEffects.playSoundForPlayer("Missing", 2);

        const std::vector<Mock::Call> expectedCalls{
            Mock::LocalPlayerIndexCall{},
            Mock::HasSoundCall{"Missing"},
            Mock::LogicFrameCall{},
            testLine("trigger_sound", "sound=Missing for=player2 at=nowhere result=unknown_sound")};
        CHECK(mock.calls == expectedCalls);
    }
    SECTION("no player: nothing") {
        endTriggerClientEffects.playSoundForPlayer("Boom", -1);

        const std::vector<Mock::Call> expectedCalls{
            Mock::LogicFrameCall{},
            testLine("trigger_sound", "sound=Boom for=no_player result=no_player")};
        CHECK(mock.calls == expectedCalls);
    }
}

TEST_CASE("EndTriggerClientEffects", "[playSoundAt]") {
    Mock mock = gameMock();
    EndTriggerClientEffects endTriggerClientEffects(mock);
    SECTION("a known sound plays from the point on the ground") {
        endTriggerClientEffects.playSoundAt("Boom", etg::Position{100, 200}.cell());

        const std::vector<Mock::Call> expectedCalls{
            Mock::HasSoundCall{"Boom"},
            Mock::GroundHeightCall{100.0f, 200.0f},
            Mock::PlaySoundCall{"Boom", true, 100.0f, 200.0f, 12.0f},
            Mock::LogicFrameCall{},
            testLine("trigger_sound", "sound=Boom for=everyone at=100,200 result=played")};
        CHECK(mock.calls == expectedCalls);
    }
    SECTION("an unknown sound plays nothing") {
        endTriggerClientEffects.playSoundAt("Missing", etg::Position{-5, 0}.cell());

        const std::vector<Mock::Call> expectedCalls{
            Mock::HasSoundCall{"Missing"},
            Mock::LogicFrameCall{},
            testLine("trigger_sound", "sound=Missing for=everyone at=-5,0 result=unknown_sound")};
        CHECK(mock.calls == expectedCalls);
    }
    SECTION("no position: nothing") {
        endTriggerClientEffects.playSoundAt("Boom", etg::noPositionValue);

        const std::vector<Mock::Call> expectedCalls{
            Mock::LogicFrameCall{},
            testLine("trigger_sound", "sound=Boom for=everyone at=no_position result=no_position")};
        CHECK(mock.calls == expectedCalls);
    }
}

TEST_CASE("EndTriggerClientEffects", "[playMusic]") {
    Mock mock = gameMock();
    EndTriggerClientEffects endTriggerClientEffects(mock);
    SECTION("a known track stops the music and plays instead of the background music") {
        endTriggerClientEffects.playMusic("Salsa");

        const std::vector<Mock::Call> expectedCalls{Mock::HasMusicTrackCall{"Salsa"},
                                                    Mock::StopMusicCall{},
                                                    Mock::PlayMusicTrackCall{"Salsa"},
                                                    Mock::LogicFrameCall{},
                                                    testLine("trigger_music", "track=Salsa result=played")};
        CHECK(mock.calls == expectedCalls);
        CHECK(endTriggerClientEffects.overridesBackgroundMusic());
    }
    SECTION("a name that is no music track stops nothing and plays nothing") {
        endTriggerClientEffects.playMusic("Boom");

        const std::vector<Mock::Call> expectedCalls{Mock::HasMusicTrackCall{"Boom"},
                                                    Mock::LogicFrameCall{},
                                                    testLine("trigger_music", "track=Boom result=unknown_track")};
        CHECK(mock.calls == expectedCalls);
        CHECK_FALSE(endTriggerClientEffects.overridesBackgroundMusic());
    }
}

TEST_CASE("EndTriggerClientEffects", "[restoreMusic]") {
    Mock mock = gameMock();
    EndTriggerClientEffects endTriggerClientEffects(mock);
    SECTION("no track of playMusic: nothing") {
        endTriggerClientEffects.restoreMusic();

        const std::vector<Mock::Call> expectedCalls{Mock::LogicFrameCall{},
                                                    testLine("trigger_music_restore", "result=no_override")};
        CHECK(mock.calls == expectedCalls);
    }
    SECTION("after playMusic") {
        endTriggerClientEffects.playMusic("Salsa");
        mock.calls.clear();
        SECTION("the track stops and EA's last track plays again") {
            mock.backgroundTrack = "Track1";

            endTriggerClientEffects.restoreMusic();

            const std::vector<Mock::Call> expectedCalls{
                Mock::StopMusicCall{},
                Mock::BackgroundTrackNameCall{},
                Mock::PlayMusicTrackCall{"Track1"},
                Mock::LogicFrameCall{},
                testLine("trigger_music_restore", "background=Track1 result=restored")};
            CHECK(mock.calls == expectedCalls);
            CHECK_FALSE(endTriggerClientEffects.overridesBackgroundMusic());
        }
        SECTION("the track stops, and no background track: silence") {
            endTriggerClientEffects.restoreMusic();

            const std::vector<Mock::Call> expectedCalls{
                Mock::StopMusicCall{},
                Mock::BackgroundTrackNameCall{},
                Mock::LogicFrameCall{},
                testLine("trigger_music_restore", "background=none result=restored")};
            CHECK(mock.calls == expectedCalls);
            CHECK_FALSE(endTriggerClientEffects.overridesBackgroundMusic());
        }
    }
}

TEST_CASE("EndTriggerClientEffects", "[overridesBackgroundMusic]") {
    Mock mock = gameMock();
    EndTriggerClientEffects endTriggerClientEffects(mock);
    CHECK_FALSE(endTriggerClientEffects.overridesBackgroundMusic());
    endTriggerClientEffects.playMusic("Salsa");
    mock.calls.clear();

    CHECK(endTriggerClientEffects.overridesBackgroundMusic());
    CHECK(mock.calls.empty());
}

TEST_CASE("EndTriggerClientEffects", "[moveCamera]") {
    Mock mock = gameMock();
    EndTriggerClientEffects endTriggerClientEffects(mock);
    const std::int32_t point = etg::Position{300, 400}.cell();
    SECTION("this computer's player's camera moves to the point on the ground, the ease times held within the move") {
        // The seconds, the ease-in and the ease-out in thousandths of a second, and the milliseconds the camera gets.
        const auto [seconds, easeIn, easeOut, milliseconds, easeInMilliseconds, easeOutMilliseconds] =
            GENERATE(table<std::int32_t, std::int32_t, std::int32_t, Int, Int, Int>({
                {1500, 500, 250, 1500, 500, 250},
                {1000, 2000, 500, 1000, 1000, 0},  // an ease-in longer than the move is the move, no ease-out is left
                {1000, 750, 500, 1000, 750, 250},  // the ease-out cut to what the ease-in leaves
                {1000, -1000, -500, 1000, 0, 0},  // ease times below 0 are 0
                {-1000, 500, 500, 0, 0, 0},  // less than 0 seconds: at once
                {0, 0, 0, 0, 0, 0},
            }));
        INFO(seconds << " " << easeIn << " " << easeOut);

        endTriggerClientEffects.moveCamera(2, point, secondsCell(seconds), secondsCell(easeIn), secondsCell(easeOut));

        const std::string fields = "for=player2 x=300 y=400 milliseconds=" + std::to_string(milliseconds) +
                                   " ease_in=" + std::to_string(easeInMilliseconds) +
                                   " ease_out=" + std::to_string(easeOutMilliseconds) + " result=moved";
        const std::vector<Mock::Call> expectedCalls{Mock::LocalPlayerIndexCall{},
                                                    Mock::GroundHeightCall{300.0f, 400.0f},
                                                    Mock::MoveCameraCall{300.0f,
                                                                         400.0f,
                                                                         12.0f,
                                                                         milliseconds,
                                                                         static_cast<Real>(easeInMilliseconds),
                                                                         static_cast<Real>(easeOutMilliseconds)},
                                                    Mock::LogicFrameCall{},
                                                    testLine("trigger_camera", fields)};
        CHECK(mock.calls == expectedCalls);
    }
    SECTION("another player's camera moves on his computer only") {
        endTriggerClientEffects.moveCamera(3, point, secondsCell(1000), 0, 0);

        const std::vector<Mock::Call> expectedCalls{
            Mock::LocalPlayerIndexCall{},
            Mock::LogicFrameCall{},
            testLine("trigger_camera",
                     "for=player3 x=300 y=400 milliseconds=1000 ease_in=0 ease_out=0 result=other_player")};
        CHECK(mock.calls == expectedCalls);
    }
    SECTION("no player: nothing") {
        endTriggerClientEffects.moveCamera(-1, point, secondsCell(1000), 0, 0);

        const std::vector<Mock::Call> expectedCalls{Mock::LogicFrameCall{},
                                                    testLine("trigger_camera", "for=no_player result=no_player")};
        CHECK(mock.calls == expectedCalls);
    }
    SECTION("no position: nothing") {
        endTriggerClientEffects.moveCamera(2, etg::noPositionValue, secondsCell(1000), 0, 0);

        const std::vector<Mock::Call> expectedCalls{Mock::LogicFrameCall{},
                                                    testLine("trigger_camera", "for=player2 result=no_position")};
        CHECK(mock.calls == expectedCalls);
    }
}

TEST_CASE("EndTriggerClientEffects", "[selectObject]") {
    Mock mock = gameMock();
    EndTriggerClientEffects endTriggerClientEffects(mock);
    SECTION("the object of this computer's player is selected") {
        endTriggerClientEffects.selectObject(5, 2);

        const std::vector<Mock::Call> expectedCalls{Mock::LocalPlayerIndexCall{},
                                                    Mock::SelectObjectCall{5},
                                                    Mock::LogicFrameCall{},
                                                    testLine("trigger_select", "object=5 for=player2 result=selected")};
        CHECK(mock.calls == expectedCalls);
    }
    SECTION("an object of this computer's player that cannot be selected: nothing") {
        mock.selectable = false;

        endTriggerClientEffects.selectObject(5, 2);

        const std::vector<Mock::Call> expectedCalls{
            Mock::LocalPlayerIndexCall{},
            Mock::SelectObjectCall{5},
            Mock::LogicFrameCall{},
            testLine("trigger_select", "object=5 for=player2 result=not_selectable")};
        CHECK(mock.calls == expectedCalls);
    }
    SECTION("another player's object is selected on his computer only") {
        endTriggerClientEffects.selectObject(5, 3);

        const std::vector<Mock::Call> expectedCalls{
            Mock::LocalPlayerIndexCall{},
            Mock::LogicFrameCall{},
            testLine("trigger_select", "object=5 for=player3 result=other_player")};
        CHECK(mock.calls == expectedCalls);
    }
    SECTION("an object of no player: nothing") {
        endTriggerClientEffects.selectObject(5, -1);

        const std::vector<Mock::Call> expectedCalls{Mock::LogicFrameCall{},
                                                    testLine("trigger_select", "object=5 for=no_player result=no_player")};
        CHECK(mock.calls == expectedCalls);
    }
    SECTION("no object: nothing") {
        endTriggerClientEffects.selectObject(0, -1);

        const std::vector<Mock::Call> expectedCalls{Mock::LogicFrameCall{},
                                                    testLine("trigger_select", "object=none result=no_object")};
        CHECK(mock.calls == expectedCalls);
    }
}

TEST_CASE("EndTriggerClientEffects", "[reset]") {
    Mock mock = gameMock();
    EndTriggerClientEffects endTriggerClientEffects(mock);
    endTriggerClientEffects.playMusic("Salsa");
    mock.calls.clear();

    endTriggerClientEffects.reset();

    CHECK_FALSE(endTriggerClientEffects.overridesBackgroundMusic());
    CHECK(mock.calls.empty());
}

TEST_CASE("EndTriggerClientEffects", "[crc]") {
    Mock mock = gameMock();
    EndTriggerClientEffects endTriggerClientEffects(mock);
    endTriggerClientEffects.playMusic("Salsa");
    mock.calls.clear();
    XferCRC emptyCrc;
    emptyCrc.open("empty");
    emptyCrc.close();
    XferCRC xferCrc;
    xferCrc.open("client_effects");

    endTriggerClientEffects.crc(&xferCrc);

    xferCrc.close();
    CHECK(xferCrc.getCRC() == emptyCrc.getCRC());
    CHECK(mock.calls.empty());
}

TEST_CASE("EndTriggerClientEffects", "[xfer]") {
    Mock mock = gameMock();
    const TemporaryFile saveFile("end_trigger_client_effects.sav");
    EndTriggerClientEffects savedEffects(mock);
    const bool overriding = GENERATE(true, false);
    if (overriding) {
        savedEffects.playMusic("Salsa");
    }
    XferSave xferSave;
    xferSave.open(saveFile.path().c_str());
    savedEffects.xfer(&xferSave);
    xferSave.close();
    mock.calls.clear();
    EndTriggerClientEffects loadedEffects(mock);
    XferLoad xferLoad;
    xferLoad.open(saveFile.path().c_str());

    loadedEffects.xfer(&xferLoad);

    xferLoad.close();
    CHECK(loadedEffects.overridesBackgroundMusic() == overriding);
    CHECK(mock.calls.empty());
}

TEST_CASE("EndTriggerClientEffects", "[loadPostProcess]") {
    Mock mock = gameMock();
    EndTriggerClientEffects endTriggerClientEffects(mock);
    SECTION("no track of playMusic: the script engine's music stays") {
        endTriggerClientEffects.loadPostProcess();

        CHECK(mock.calls.empty());
    }
    SECTION("the track of playMusic plays again") {
        endTriggerClientEffects.playMusic("Salsa");
        mock.calls.clear();

        endTriggerClientEffects.loadPostProcess();

        const std::vector<Mock::Call> expectedCalls{Mock::StopMusicCall{}, Mock::PlayMusicTrackCall{"Salsa"}};
        CHECK(mock.calls == expectedCalls);
        CHECK(endTriggerClientEffects.overridesBackgroundMusic());
    }
}
