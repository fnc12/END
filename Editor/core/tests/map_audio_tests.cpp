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

// The map's own audio in the editor core (map_audio/): the map.audio.* commands read once (MapAudioCommandParser) and
// run on the map's audio files (MapAudioEditor).
#include "command_arguments.h"
#include "map_audio/map_audio_command_parser.h"
#include "map_audio/map_audio_editor.h"
#include "temporary_folder.h"
#include "test_audio_writer.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

using namespace end_editor;
using namespace end_editor_tests;

namespace {
    commands::CommandArguments arguments(std::vector<std::string> values) {
        return commands::CommandArguments(std::move(values));
    }

    using Parsed = std::variant<MapAudioEdit, commands::Error>;

    std::string errorCode(const Parsed& parsed) {
        if (const auto* error = std::get_if<commands::Error>(&parsed)) {
            return error->code;
        }
        return "";
    }

    std::filesystem::path writeFile(const std::filesystem::path& path, const std::string& bytes) {
        std::ofstream(path, std::ios::binary) << bytes;
        return path;
    }
}

TEST_CASE("MapAudioCommandParser", "[handles]") {
    const MapAudioCommandParser mapAudioCommandParser;
    CHECK(mapAudioCommandParser.handles("map.audio.add"));
    CHECK(mapAudioCommandParser.handles("map.audio.delete"));
    CHECK_FALSE(mapAudioCommandParser.handles("map.slots.add"));
    CHECK_FALSE(mapAudioCommandParser.handles("map.audiox"));
}

TEST_CASE("MapAudioCommandParser", "[parse]") {
    const MapAudioCommandParser mapAudioCommandParser;
    const auto parsed = [&](std::string_view name, std::vector<std::string> values) {
        return mapAudioCommandParser.parse(name, arguments(std::move(values)));
    };
    SECTION("map.audio.add: the event's name, its kind and the file") {
        CHECK(parsed("map.audio.add", {"BurtonRespawn", "sound", "/tmp/a b.wav"}) ==
              Parsed(MapAudioEdit{AddMapAudio{"BurtonRespawn", end_map::MapAudioKind::sound, "/tmp/a b.wav"}}));
        CHECK(parsed("map.audio.add", {"Salsa", "music", "salsa.mp3"}) ==
              Parsed(MapAudioEdit{AddMapAudio{"Salsa", end_map::MapAudioKind::music, "salsa.mp3"}}));
    }
    SECTION("map.audio.add without its arguments, with a bad name or kind: refused") {
        CHECK(errorCode(parsed("map.audio.add", {"BurtonRespawn", "sound"})) == "error:missing_argument");
        CHECK(errorCode(parsed("map.audio.add", {"BurtonRespawn", "sound", ""})) == "error:missing_argument");
        CHECK(errorCode(parsed("map.audio.add", {"Burton Respawn", "sound", "a.wav"})) == "error:bad_argument");
        CHECK(errorCode(parsed("map.audio.add", {"BurtonRespawn", "speech", "a.wav"})) == "error:bad_argument");
    }
    SECTION("map.audio.delete: the event's name") {
        CHECK(parsed("map.audio.delete", {"BurtonRespawn"}) == Parsed(MapAudioEdit{DeleteMapAudio{"BurtonRespawn"}}));
        CHECK(errorCode(parsed("map.audio.delete", {})) == "error:missing_argument");
        CHECK(errorCode(parsed("map.audio.delete", {"a.b"})) == "error:bad_argument");
    }
    SECTION("another map.audio command: unknown") {
        CHECK(errorCode(parsed("map.audio.play", {"BurtonRespawn"})) == "error:unknown_command");
    }
}

TEST_CASE("MapAudioEditor", "[run]") {
    TemporaryFolder temporaryFolder("map-audio-editor");
    const auto& folder = temporaryFolder.path();
    const MapAudioEditor mapAudioEditor;
    std::map<std::string, std::string> audioFiles;
    const auto run = [&](MapAudioEdit mapAudioEdit) {
        return mapAudioEditor.run(mapAudioEdit, audioFiles);
    };
    using end_map::MapAudioKind;

    SECTION("add: the file under its event's name and kind, the extension in lowercase") {
        const auto sound = writeFile(folder / "Teleport.WAV", waveFile());
        const auto music = writeFile(folder / "salsa.mp3", mp3File());

        const auto addedSound = run(AddMapAudio{"BurtonRespawn", MapAudioKind::sound, sound.string()});
        const auto addedMusic = run(AddMapAudio{"Salsa", MapAudioKind::music, music.string()});

        CHECK(addedSound == MapAudioEditResult{"",
                                               "Added the map's sound BurtonRespawn (audio/sounds/BurtonRespawn.wav, " +
                                                   std::to_string(waveFile().size()) + " bytes)"});
        CHECK(addedMusic.error.empty());
        CHECK(audioFiles == std::map<std::string, std::string>{{"audio/music/Salsa.mp3", mp3File()},
                                                               {"audio/sounds/BurtonRespawn.wav", waveFile()}});
    }
    SECTION("add an event the map has, in any case and of any kind: replaced") {
        audioFiles = {{"audio/sounds/BurtonRespawn.wav", waveFile()}};
        const auto music = writeFile(folder / "respawn.wav", waveFile(2));

        const auto replaced = run(AddMapAudio{"burtonrespawn", MapAudioKind::music, music.string()});

        CHECK(replaced.done.starts_with("Replaced the map's music burtonrespawn (audio/music/burtonrespawn.wav"));
        CHECK(audioFiles == std::map<std::string, std::string>{{"audio/music/burtonrespawn.wav", waveFile(2)}});
    }
    SECTION("add a file the END map would refuse, one that cannot be read or of another extension: refused") {
        const auto stereo = writeFile(folder / "stereo.wav", waveFile(2));
        const auto mp3 = writeFile(folder / "sound.mp3", mp3File());

        CHECK(run(AddMapAudio{"Stereo", MapAudioKind::sound, stereo.string()}).error ==
              stereo.string() + ": a sound has one channel (mono)");
        CHECK(run(AddMapAudio{"Mp3", MapAudioKind::sound, mp3.string()}).error ==
              "a sound is a .wav file (mono, PCM or IMA ADPCM): " + mp3.string());
        CHECK(run(AddMapAudio{"Ogg", MapAudioKind::music, (folder / "a.ogg").string()}).error ==
              "music is a .mp3 or .wav file: " + (folder / "a.ogg").string());
        CHECK(run(AddMapAudio{"Missing", MapAudioKind::sound, (folder / "missing.wav").string()}).error ==
              "cannot read " + (folder / "missing.wav").string());
        CHECK(audioFiles.empty());
    }
    SECTION("delete: the event's file, its name in any case") {
        audioFiles = {{"audio/sounds/BurtonRespawn.wav", waveFile()}, {"audio/music/Salsa.mp3", mp3File()}};

        const auto deleted = run(DeleteMapAudio{"burtonRESPAWN"});

        CHECK(deleted ==
              MapAudioEditResult{"", "Deleted the map's audio burtonRESPAWN (audio/sounds/BurtonRespawn.wav)"});
        CHECK(audioFiles == std::map<std::string, std::string>{{"audio/music/Salsa.mp3", mp3File()}});
    }
    SECTION("delete an event the map does not have: refused") {
        CHECK(run(DeleteMapAudio{"Nothing"}).error == "the map has no audio named Nothing");
    }
}
