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

// MapAudioEvents (Common/MapAudioEvents.h): a map's audio files as the game's audio events, through
// MapAudioServicesMock. That the game then opens and plays them is the headless map-audio script's
// (scripts/qa/maps/run-map-audio-test-macos.sh).
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "Common/MapAudioEvents.h"
#include "MapAudioServicesMock.h"
#include "StandardErrorCapture.h"

#include "end_map/map_file_row.h"

#include <string>
#include <vector>

namespace {
    std::vector<char> bytesOf(const std::string& text) {
        return std::vector<char>(text.begin(), text.end());
    }
}

TEST_CASE("MapAudioEvents", "[registerFor]") {
    MapAudioServicesMock mapAudioServicesMock;
    const MapAudioEvents mapAudioEvents(mapAudioServicesMock);
    StandardErrorCapture standardErrorCapture;
    using Mock = MapAudioServicesMock;

    SECTION("a sound: mounted where its sound name's file is opened, and registered") {
        mapAudioEvents.registerFor({end_map::MapFileRow{"audio/sounds/BurtonRespawn.wav", bytesOf("RIFF")}});

        const std::vector<Mock::Call> expectedCalls{
            Mock::HasAudioEventCall{"BurtonRespawn"},
            Mock::SoundFilePathCall{"EndMap\\BurtonRespawn"},
            Mock::MountFileCall{"Sounds\\EndMap\\BurtonRespawn.wav", bytesOf("RIFF")},
            Mock::AddSoundEventCall{"BurtonRespawn", "EndMap\\BurtonRespawn"},
        };
        CHECK(mapAudioServicesMock.calls == expectedCalls);
        CHECK(standardErrorCapture.text() ==
              "[MapAudio] registered sound 'BurtonRespawn' (Sounds\\EndMap\\BurtonRespawn.wav, 4 bytes)\n");
    }
    SECTION("music: mounted with its extension where its file name is opened, and registered") {
        mapAudioEvents.registerFor({end_map::MapFileRow{"audio/music/Reggaeton.mp3", bytesOf("ID3")}});

        const std::vector<Mock::Call> expectedCalls{
            Mock::HasAudioEventCall{"Reggaeton"},
            Mock::MusicFilePathCall{"EndMap\\Reggaeton.mp3"},
            Mock::MountFileCall{"Tracks\\EndMap\\Reggaeton.mp3", bytesOf("ID3")},
            Mock::AddMusicEventCall{"Reggaeton", "EndMap\\Reggaeton.mp3"},
        };
        CHECK(mapAudioServicesMock.calls == expectedCalls);
    }
    SECTION("an event the game has already: the game's, the map's file is left out") {
        mapAudioServicesMock.gameEvents = {"ShipVoiceSelect"};

        mapAudioEvents.registerFor({end_map::MapFileRow{"audio/sounds/ShipVoiceSelect.wav", bytesOf("RIFF")}});

        const std::vector<Mock::Call> expectedCalls{Mock::HasAudioEventCall{"ShipVoiceSelect"}};
        CHECK(mapAudioServicesMock.calls == expectedCalls);
        CHECK(standardErrorCapture.text().find("is an audio event of the game already") != std::string::npos);
    }
    SECTION("a path the game has a file of: not mounted, no event") {
        mapAudioServicesMock.gameFiles = {"Sounds\\EndMap\\Taken.wav"};

        mapAudioEvents.registerFor({end_map::MapFileRow{"audio/sounds/Taken.wav", bytesOf("RIFF")}});

        const std::vector<Mock::Call> expectedCalls{
            Mock::HasAudioEventCall{"Taken"},
            Mock::SoundFilePathCall{"EndMap\\Taken"},
            Mock::MountFileCall{"Sounds\\EndMap\\Taken.wav", bytesOf("RIFF")},
        };
        CHECK(mapAudioServicesMock.calls == expectedCalls);
        CHECK(standardErrorCapture.text().find("is a file of the game already") != std::string::npos);
    }
    SECTION("the map's other files: nothing") {
        mapAudioEvents.registerFor({end_map::MapFileRow{"art/w3d/endprone.w3d", bytesOf("x")},
                                    end_map::MapFileRow{"readme.txt", bytesOf("x")},
                                    end_map::MapFileRow{"audio/sounds/NotASound.mp3", bytesOf("x")}});

        CHECK(mapAudioServicesMock.calls.empty());
        CHECK(standardErrorCapture.text().empty());
    }
}
