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

// A map's own audio through the C ABI as a client (or the agent server, POST /command) sends it: map.audio.add reads
// a file into the open map, the map is edited, Save writes the file into the .endmap (map_files, format version 6),
// the map opened again has it and saves it again, map.audio.delete takes it away (the format version of before).
#include "end_editor/editor_core_c.h"
#include "storage.h"
#include "temporary_folder.h"
#include "test_audio_writer.h"
#include "test_big_writer.h"
#include "test_commands.h"
#include "test_map_writer.h"

#include "end_map/format_version_rule.h"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

using namespace end_editor;
using namespace end_editor_tests;

namespace {
    // The test map in a made-up game, opened.
    class MapAudioFlow {
      public:
        explicit MapAudioFlow(const std::string& name) :
            gameTemporaryFolder(name), savedTemporaryFolder(name + "-saved") {
            this->folder = this->gameTemporaryFolder.path();
            this->saved = this->savedTemporaryFolder.path();
            writeBig(this->folder / "MapsZH.big", {{"Maps\\Test Map\\Test Map.map", refPack(testMap(2))}});
            writeBig(this->folder / "INIZH.big",
                     {{"Data\\INI\\Object\\Test.ini", "Object TestTank\n  Side = America\n  KindOf = VEHICLE\nEnd\n"},
                      {"Data\\INI\\Default\\Object.ini",
                       "Object DefaultThingTemplate\n  BuildCost = 0\n  BuildTime = 1\n  Scale = 1.0\nEnd\n"}});
            this->dbPath = (this->folder / "store.sqlite").string();
            REQUIRE(end_editor_initialize(this->dbPath.c_str()));
            this->reader.emplace(makeStorage(this->dbPath));
            this->send("game.open\t" + argument(this->folder));
            this->open("maps/test map/test map.map");
        }

        ~MapAudioFlow() {
            end_editor_shutdown();
        }

        void open(const std::string& path) {
            this->send("map.open\t" + argument(path));
            REQUIRE(this->reader->get<MapRow>(1).state == "ready");
        }

        void send(const std::string& command) {
            const std::string result = end_editor_send(command.c_str());
            INFO(command);
            REQUIRE(result.empty());
            this->run();
            INFO(this->reader->get<MapEditorRow>(1).note);
            REQUIRE(this->reader->get<MapEditorRow>(1).noteKind != "error");
        }

        // A command refused when it is read: its code; when it runs: its note.
        std::string refused(const std::string& command) {
            const std::string result = end_editor_send(command.c_str());
            this->run();
            if (!result.empty()) {
                return result;
            }
            const auto editor = this->reader->get<MapEditorRow>(1);
            if (editor.noteKind != "error") {
                return "";
            }
            return editor.note;
        }

        void run() {
            while (end_editor_pending_work() > 0) {
                end_editor_update();
            }
        }

        bool edited() {
            return this->reader->get<MapRow>(1).edited;
        }

        // A file of the test's own.
        std::filesystem::path write(const std::string& name, const std::string& bytes) {
            const auto path = this->saved / name;
            std::ofstream(path, std::ios::binary) << bytes;
            return path;
        }

        TemporaryFolder gameTemporaryFolder;
        TemporaryFolder savedTemporaryFolder;
        std::filesystem::path folder;
        std::filesystem::path saved;
        std::string dbPath;
        std::optional<Storage> reader;
    };

    // The audio files of an END map file: name -> bytes.
    std::vector<std::pair<std::string, std::string>> audioFilesOf(const end_map::MapContent& mapContent) {
        std::vector<std::pair<std::string, std::string>> audioFiles;
        for (const auto& mapFileRow: mapContent.mapFiles) {
            if (mapFileRow.name.starts_with("audio/")) {
                audioFiles.emplace_back(mapFileRow.name, std::string(mapFileRow.bytes.begin(), mapFileRow.bytes.end()));
            }
        }
        return audioFiles;
    }
}

TEST_CASE("Map audio: added by map.audio.add, saved into the .endmap, opened and saved again, deleted") {
    MapAudioFlow flow("end-editor-map-audio");
    CHECK_FALSE(flow.edited());
    const auto sound = flow.write("teleport.wav", waveFile());
    const auto music = flow.write("salsa.mp3", mp3File());

    flow.send("map.audio.add\tBurtonRespawn\tsound\t" + argument(sound));
    CHECK(flow.reader->get<MapEditorRow>(1).note ==
          "Added the map's sound BurtonRespawn (audio/sounds/BurtonRespawn.wav, " + std::to_string(waveFile().size()) +
              " bytes)");
    CHECK(flow.edited());
    flow.send("map.audio.add\tSalsa\tmusic\t" + argument(music));

    // Refused when it is read, and when it runs: the map keeps what it had.
    CHECK(flow.refused("map.audio.add\tBurton Respawn\tsound\t" + argument(sound)) == "error:bad_argument");
    const auto stereo = flow.write("stereo.wav", waveFile(2));
    CHECK(flow.refused("map.audio.add\tStereo\tsound\t" + argument(stereo)) ==
          "error: " + stereo.string() + ": a sound has one channel (mono)");

    const auto withAudio = flow.saved / "with-audio.endmap";
    flow.send("map.save\t" + argument(withAudio));
    CHECK_FALSE(flow.edited());
    auto content = endMapContent(withAudio);
    using AudioFiles = std::vector<std::pair<std::string, std::string>>;
    CHECK(audioFilesOf(content) ==
          AudioFiles{{"audio/music/Salsa.mp3", mp3File()}, {"audio/sounds/BurtonRespawn.wav", waveFile()}});
    CHECK(content.mapInfo.formatVersion == end_map::FormatVersionRule::mapAudioVersion);

    // Opened again: the same files, nothing edited; saved again (to another file) it keeps them.
    flow.open(withAudio.string());
    CHECK_FALSE(flow.edited());
    const auto savedAgain = flow.saved / "saved-again.endmap";
    flow.send("map.save\t" + argument(savedAgain));
    CHECK(audioFilesOf(endMapContent(savedAgain)) == audioFilesOf(content));

    // Deleted: saved without them, in the format version of before.
    flow.send("map.audio.delete\tSalsa");
    flow.send("map.audio.delete\tburtonrespawn");
    CHECK(flow.edited());
    CHECK(flow.refused("map.audio.delete\tSalsa") == "error: the map has no audio named Salsa");
    const auto withoutAudio = flow.saved / "without-audio.endmap";
    flow.send("map.save\t" + argument(withoutAudio));
    content = endMapContent(withoutAudio);
    CHECK(audioFilesOf(content).empty());
    CHECK(content.mapInfo.formatVersion < end_map::FormatVersionRule::mapAudioVersion);
}
