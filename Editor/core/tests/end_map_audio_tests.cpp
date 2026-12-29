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

// A map's own audio files (end_map::MapAudioFileName): the names map_files takes for them, what MapAudioFileChecker
// accepts (only what every audio player of the game plays), MapAudioFiles that puts them into a map's content, the
// format version they need (6) and the END map file that carries them.
#include "end_map_fixtures.h"
#include "test_audio_writer.h"

#include "end_map/end_map_reader.h"
#include "end_map/end_map_writer.h"
#include "end_map/format.h"
#include "end_map/format_version_rule.h"
#include "end_map/map_audio_file_checker.h"
#include "end_map/map_audio_file_name.h"
#include "end_map/map_audio_files.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <string>

using namespace end_map;
using namespace end_map_tests;
using namespace end_editor_tests;

namespace {
    std::optional<std::string>
    problemOf(MapAudioKind mapAudioKind, std::string_view extension, const std::string& bytes) {
        return MapAudioFileChecker().check(mapAudioKind, extension, bytesOf(bytes));
    }

    std::string writeError(const MapContent& mapContent) {
        const auto written = EndMapWriter().write(mapContent);
        if (const auto* error = std::get_if<WriteError>(&written)) {
            return error->message;
        }
        return "";
    }
}

TEST_CASE("MapAudioFileName", "[kind]") {
    const MapAudioFileName mapAudioFileName;
    SECTION("a sound: a .wav file in audio/sounds") {
        CHECK(mapAudioFileName.kind("audio/sounds/BurtonRespawn.wav") == MapAudioKind::sound);
        CHECK(mapAudioFileName.kind("audio/sounds/a.wav") == MapAudioKind::sound);
        CHECK(mapAudioFileName.kind("audio/sounds/" + std::string(64, 'x') + ".wav") == MapAudioKind::sound);
    }
    SECTION("music: a .mp3 or .wav file in audio/music") {
        CHECK(mapAudioFileName.kind("audio/music/Reggaeton_1.mp3") == MapAudioKind::music);
        CHECK(mapAudioFileName.kind("audio/music/Reggaeton.wav") == MapAudioKind::music);
    }
    SECTION("any other name: none") {
        const std::string name = GENERATE(std::string("audio/sounds/Respawn.mp3"),
                                          std::string("audio/sounds/Respawn.WAV"),
                                          std::string("Audio/Sounds/Respawn.wav"),
                                          std::string("audio/sounds/.wav"),
                                          std::string("audio/sounds/Respawn"),
                                          std::string("audio/sounds/sub/Respawn.wav"),
                                          std::string("audio/sounds/../Respawn.wav"),
                                          std::string("audio/sounds/Burton Respawn.wav"),
                                          std::string("audio/sounds/Respawn.x.wav"),
                                          std::string("audio/sounds/") + std::string(65, 'x') + ".wav",
                                          std::string("audio/music/Salsa.ogg"),
                                          std::string("audio/Salsa.mp3"),
                                          std::string("art/w3d/endprone.w3d"),
                                          std::string("readme.txt"));
        CHECK_FALSE(mapAudioFileName.kind(name).has_value());
    }
}

TEST_CASE("MapAudioFileName", "[isAudioFileName]") {
    const MapAudioFileName mapAudioFileName;
    CHECK(mapAudioFileName.isAudioFileName("audio/sounds/BurtonRespawn.wav"));
    CHECK(mapAudioFileName.isAudioFileName("audio/music/Salsa.mp3"));
    CHECK_FALSE(mapAudioFileName.isAudioFileName("audio/sounds/BurtonRespawn.mp3"));
    CHECK_FALSE(mapAudioFileName.isAudioFileName("preview.tga"));
}

TEST_CASE("MapAudioFileName", "[eventName]") {
    const MapAudioFileName mapAudioFileName;
    CHECK(mapAudioFileName.eventName("audio/sounds/BurtonRespawn.wav") == "BurtonRespawn");
    CHECK(mapAudioFileName.eventName("audio/music/Salsa.mp3") == "Salsa");
    CHECK(mapAudioFileName.eventName("readme.txt").empty());
}

TEST_CASE("MapAudioFileName", "[extension]") {
    const MapAudioFileName mapAudioFileName;
    CHECK(mapAudioFileName.extension("audio/sounds/BurtonRespawn.wav") == ".wav");
    CHECK(mapAudioFileName.extension("audio/music/Salsa.mp3") == ".mp3");
    CHECK(mapAudioFileName.extension("readme.txt").empty());
}

TEST_CASE("MapAudioFileName", "[isEventName]") {
    const MapAudioFileName mapAudioFileName;
    CHECK(mapAudioFileName.isEventName("BurtonRespawn"));
    CHECK(mapAudioFileName.isEventName("a_1_B"));
    CHECK(mapAudioFileName.isEventName(std::string(64, 'x')));
    CHECK_FALSE(mapAudioFileName.isEventName(""));
    CHECK_FALSE(mapAudioFileName.isEventName(std::string(65, 'x')));
    CHECK_FALSE(mapAudioFileName.isEventName("Burton Respawn"));
    CHECK_FALSE(mapAudioFileName.isEventName("Burton.Respawn"));
    CHECK_FALSE(mapAudioFileName.isEventName("Burton/Respawn"));
    CHECK_FALSE(mapAudioFileName.isEventName("Respawn\xC3\xA9"));
}

TEST_CASE("MapAudioFileName", "[takesExtension]") {
    const MapAudioFileName mapAudioFileName;
    CHECK(mapAudioFileName.takesExtension(MapAudioKind::sound, ".wav"));
    CHECK_FALSE(mapAudioFileName.takesExtension(MapAudioKind::sound, ".mp3"));
    CHECK(mapAudioFileName.takesExtension(MapAudioKind::music, ".wav"));
    CHECK(mapAudioFileName.takesExtension(MapAudioKind::music, ".mp3"));
    CHECK_FALSE(mapAudioFileName.takesExtension(MapAudioKind::music, ".ogg"));
    CHECK_FALSE(mapAudioFileName.takesExtension(MapAudioKind::music, ".MP3"));
}

TEST_CASE("MapAudioFileName", "[fileName]") {
    const MapAudioFileName mapAudioFileName;
    SECTION("an event of a kind with an extension it takes: its file name") {
        CHECK(mapAudioFileName.fileName(MapAudioKind::sound, "BurtonRespawn", ".wav") ==
              "audio/sounds/BurtonRespawn.wav");
        CHECK(mapAudioFileName.fileName(MapAudioKind::music, "Salsa", ".mp3") == "audio/music/Salsa.mp3");
    }
    SECTION("a bad event name or an extension the kind does not take: none") {
        CHECK(mapAudioFileName.fileName(MapAudioKind::sound, "Burton Respawn", ".wav").empty());
        CHECK(mapAudioFileName.fileName(MapAudioKind::sound, "BurtonRespawn", ".mp3").empty());
    }
}

TEST_CASE("MapAudioFileChecker", "[check]") {
    SECTION("a mono sound of PCM or IMA ADPCM samples: accepted") {
        CHECK_FALSE(problemOf(MapAudioKind::sound, ".wav", waveFile()));
        CHECK_FALSE(problemOf(MapAudioKind::sound,
                              ".wav",
                              waveOf(formatChunk(1, 1, 8) + riffChunk("data", std::string(3, '\x80')))));
        CHECK_FALSE(problemOf(MapAudioKind::sound,
                              ".wav",
                              waveOf(formatChunk(0x11, 1, 4) + riffChunk("data", std::string(256, '\0')))));
        // Other chunks around them, an odd sized one padded.
        CHECK_FALSE(problemOf(MapAudioKind::sound,
                              ".wav",
                              waveOf(riffChunk("LIST", "abc") + formatChunk(1, 1, 16) +
                                     riffChunk("data", std::string(2, '\0')) + riffChunk("cue ", "x"))));
    }
    SECTION("music: stereo too, a .wav or a .mp3 with or without its ID3 tag") {
        CHECK_FALSE(problemOf(MapAudioKind::music, ".wav", waveFile(2)));
        CHECK_FALSE(problemOf(MapAudioKind::music, ".mp3", mp3File()));
        CHECK_FALSE(problemOf(MapAudioKind::music, ".mp3", mp3File(false)));
    }
    SECTION("a stereo sound: refused, the game places sounds in the world") {
        CHECK(problemOf(MapAudioKind::sound, ".wav", waveFile(2)) == "a sound has one channel (mono)");
    }
    SECTION("a .mp3 sound or another extension: refused") {
        CHECK(problemOf(MapAudioKind::sound, ".mp3", mp3File()) == "a sound is a .wav file, music a .mp3 or .wav file");
        CHECK(problemOf(MapAudioKind::music, ".ogg", "OggS") == "a sound is a .wav file, music a .mp3 or .wav file");
    }
    SECTION("an empty file: refused") {
        CHECK(problemOf(MapAudioKind::sound, ".wav", "") == "the file is empty");
    }
    SECTION("a WAVE file the game's players do not all play: refused") {
        CHECK(problemOf(MapAudioKind::sound, ".wav", "RIFX0000WAVE") == "not a WAVE file (no RIFF WAVE header)");
        CHECK(problemOf(MapAudioKind::sound, ".wav", mp3File()) == "not a WAVE file (no RIFF WAVE header)");
        // 32 bit float samples, 24 bit PCM.
        CHECK(problemOf(MapAudioKind::sound, ".wav", waveOf(formatChunk(3, 1, 32) + riffChunk("data", "1234"))) ==
              "the samples are neither PCM of 8 or 16 bits nor IMA ADPCM");
        CHECK(problemOf(MapAudioKind::sound, ".wav", waveOf(formatChunk(1, 1, 24) + riffChunk("data", "123456"))) ==
              "the samples are neither PCM of 8 or 16 bits nor IMA ADPCM");
        CHECK(problemOf(MapAudioKind::music, ".wav", waveOf(formatChunk(1, 3, 16) + riffChunk("data", "123456"))) ==
              "music has one or two channels");
        CHECK(problemOf(MapAudioKind::sound, ".wav", waveOf(riffChunk("data", "12") + formatChunk(1, 1, 16))) ==
              "the data chunk comes before the format chunk");
        CHECK(problemOf(MapAudioKind::sound, ".wav", waveOf(formatChunk(1, 1, 16))) == "no data chunk");
        CHECK(problemOf(MapAudioKind::sound, ".wav", waveOf(formatChunk(1, 1, 16) + riffChunk("data", ""))) ==
              "the data chunk holds no sound");
        CHECK(problemOf(MapAudioKind::sound, ".wav", waveOf(riffChunk("data", "12"))) ==
              "the data chunk comes before the format chunk");
        CHECK(problemOf(MapAudioKind::sound, ".wav", waveOf(riffChunk("LIST", "ab"))) == "no format chunk");
        CHECK(problemOf(MapAudioKind::sound, ".wav", waveOf(riffChunk("fmt ", "short"))) ==
              "the format chunk is too short");
    }
    SECTION("a WAVE file cut short anywhere: refused, never read past the end") {
        const std::string whole = waveFile();
        for (std::size_t size = 1; size < whole.size(); ++size) {
            CHECK(problemOf(MapAudioKind::sound, ".wav", whole.substr(0, size)).has_value());
        }
    }
    SECTION("not an MP3 file: refused") {
        CHECK(problemOf(MapAudioKind::music, ".mp3", waveFile()) ==
              "not an MP3 file (no MPEG audio layer III frame at its start)");
        // Layer II.
        CHECK(problemOf(MapAudioKind::music, ".mp3", std::string("\xFF\xFD\x90\x00", 4)) ==
              "not an MP3 file (no MPEG audio layer III frame at its start)");
        CHECK(problemOf(MapAudioKind::music, ".mp3", std::string("\xFF\xFB\xF0\x00", 4)) ==
              "the first MPEG frame has no valid bit rate or sample rate");
        CHECK(problemOf(MapAudioKind::music, ".mp3", std::string("ID3\x03\x00\x00\x00\x00\x00\x7F", 10)) ==
              "no MPEG audio frame after the ID3 tag");
        CHECK(problemOf(MapAudioKind::music, ".mp3", std::string("ID3\x03\x00\x00\x80\x00\x00\x00", 10)) ==
              "the ID3 tag's size is not a sync safe number");
        CHECK(problemOf(MapAudioKind::music, ".mp3", "ID3") == "the ID3 tag is cut short");
    }
}

TEST_CASE("MapAudioFiles", "[addTo]") {
    const MapAudioFiles mapAudioFiles;
    MapContent mapContent = fullContent();
    SECTION("audio files: in map_files in name order, format version 6 with its release") {
        mapAudioFiles.addTo(mapContent,
                            {{"audio/sounds/BurtonRespawn.wav", waveFile()}, {"audio/music/Salsa.mp3", mp3File()}});

        std::vector<std::string> names;
        for (const auto& mapFileRow: mapContent.mapFiles) {
            names.push_back(mapFileRow.name);
        }
        CHECK(names == std::vector<std::string>{"assetusage.txt",
                                                "audio/music/Salsa.mp3",
                                                "audio/sounds/BurtonRespawn.wav",
                                                "preview.tga",
                                                "readme.txt"});
        CHECK(mapContent.mapInfo.formatVersion == FormatVersionRule::mapAudioVersion);
        CHECK(mapContent.mapInfo.minimumEndVersion == "0.1.7");
    }
    SECTION("a name it has already: replaced") {
        mapAudioFiles.addTo(mapContent, {{"audio/sounds/BurtonRespawn.wav", waveFile()}});
        const std::string other = waveOf(formatChunk(1, 1, 8) + riffChunk("data", "1"));

        mapAudioFiles.addTo(mapContent, {{"audio/sounds/BurtonRespawn.wav", other}});

        CHECK(mapContent.mapFiles.size() == fullContent().mapFiles.size() + 1);
        CHECK(mapContent.mapFiles.at(1).bytes == bytesOf(other));
    }
    SECTION("no audio files: the content as it was") {
        mapAudioFiles.addTo(mapContent, {});

        CHECK(mapContent == fullContent());
    }
}

TEST_CASE("Map audio files: an END map file carries them; a bad file or a second file of one event is refused") {
    MapContent mapContent = fullContent();
    MapAudioFiles().addTo(mapContent,
                          {{"audio/sounds/BurtonRespawn.wav", waveFile()}, {"audio/music/Salsa.mp3", mp3File()}});
    const auto written = EndMapWriter().write(mapContent);
    const auto* bytes = std::get_if<std::string>(&written);
    REQUIRE(bytes != nullptr);
    CHECK(std::uint8_t(bytes->at(63)) == FormatVersionRule::mapAudioVersion);
    CHECK(valueOf<MapContent>(EndMapReader().read(*bytes)) == mapContent);

    SECTION("a file the checker refuses") {
        MapContent stereoSound = mapContent;
        stereoSound.mapFiles.at(2).bytes = bytesOf(waveFile(2));
        CHECK(writeError(stereoSound) ==
              "not written: map_files: audio/sounds/BurtonRespawn.wav: a sound has one channel (mono)");
    }
    SECTION("two files of one event name, in another case or of another kind") {
        MapContent twice = mapContent;
        MapAudioFiles().addTo(twice, {{"audio/music/burtonrespawn.wav", waveFile()}});
        CHECK(
            writeError(twice) ==
            "not written: map_files: audio/sounds/BurtonRespawn.wav: another audio file of the map has its event name");
    }
    SECTION("an audio file in a map that claims an older version") {
        MapContent older = mapContent;
        older.mapInfo.formatVersion = FormatVersionRule::radarVersion;
        CHECK_FALSE(writeError(older).empty());
    }
}
