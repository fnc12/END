// TestMapSoundReport (Common/TestMapSoundReport.h): a template's sound in the TEST_MAP lines. The engine's globals stay
// null here: with no audio manager no event is known (a known one is covered by the headless shipyard script).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/AudioEventRTS.h"
#include "Common/TestMapSoundReport.h"

#include <string>

TEST_CASE("TestMapSoundReport", "[name]") {
    SECTION("no sound: -") {
        CHECK(std::string(TestMapSoundReport(nullptr).name()) == "-");
    }
    SECTION("a sound: its event's name") {
        const AudioEventRTS audioEvent("ShipVoiceSelect");

        CHECK(std::string(TestMapSoundReport(&audioEvent).name()) == "ShipVoiceSelect");
    }
}

TEST_CASE("TestMapSoundReport", "[known]") {
    SECTION("no sound: no") {
        CHECK(std::string(TestMapSoundReport(nullptr).known()) == "no");
    }
    SECTION("a sound without an audio manager: no") {
        const AudioEventRTS audioEvent("ShipVoiceSelect");

        CHECK(std::string(TestMapSoundReport(&audioEvent).known()) == "no");
    }
}
