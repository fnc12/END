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

// TestMapAudioEventReport (Common/TestMapAudioEventReport.h): -testMapAudioEvents. The engine's globals stay null
// here: without an audio manager no event is known (a known one, a map's own included, is covered by the headless
// map-audio script, scripts/qa/maps/run-map-audio-test-macos.sh).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/TestMapAudioEventReport.h"
#include "Common/TestMapListParser.h"
#include "StandardErrorCapture.h"

TEST_CASE("TestMapAudioEventReport", "[print]") {
    const TestMapListParser testMapListParser;
    const TestMapAudioEventReport testMapAudioEventReport(testMapListParser);
    StandardErrorCapture standardErrorCapture;

    SECTION("each event: not known without an audio manager") {
        testMapAudioEventReport.print("BurtonRespawn;Reggaeton");

        CHECK(standardErrorCapture.text() == "TEST_MAP audio_event name=BurtonRespawn known=no\n"
                                             "TEST_MAP audio_event name=Reggaeton known=no\n");
    }
    SECTION("no events: nothing") {
        testMapAudioEventReport.print("");

        CHECK(standardErrorCapture.text().empty());
    }
}
