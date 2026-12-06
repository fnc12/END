#include "scripts_file_reader.h"

#include <algorithm>

namespace end_editor {

    namespace {
        // K_PLAYERS_NAMES_FOR_SCRIPTS_VERSION_2: the names are preceded by whether each has a dictionary.
        constexpr std::uint16_t playersVersionWithDictionaries = 2;
    }

    ScriptsFile ScriptsFileReader::read(std::string_view bytes) const {
        ScriptsFile scriptsFile;
        DataChunkReader file(bytes);
        scriptsFile.names = file.nameTable();
        DataChunkReader::Chunk chunk;
        while (file.openChunk(chunk)) {
            if (chunk.name == "PlayerScriptsList") {
                DataChunkReader::Chunk list;
                while (file.openChunk(list)) {
                    if (list.name != "ScriptList") {
                        throw ChunkError("PlayerScriptsList holds a chunk \"" + list.name + "\"");
                    }
                    ScriptsFileList& scriptsFileList = scriptsFile.lists.emplace_back();
                    DataChunkReader::Chunk entry;
                    while (file.openChunk(entry)) {
                        const auto whole =
                            std::string(bytes.substr(entry.start - DataChunkReader::headerBytes,
                                                     entry.end - entry.start + DataChunkReader::headerBytes));
                        if (entry.name == "Script") {
                            scriptsFileList.scripts.push_back(whole);
                        } else if (entry.name == "ScriptGroup") {
                            scriptsFileList.groups.push_back(whole);
                        } else {
                            throw ChunkError("a script list holds a chunk \"" + entry.name + "\"");
                        }
                        file.closeChunk();
                    }
                    file.closeChunk();
                }
            } else if (chunk.name == "ScriptsPlayers") {
                // ScriptDialog::ParsePlayersDataChunk.
                const bool dictionaries = chunk.version >= playersVersionWithDictionaries && file.readInt() != 0;
                const auto count = file.readInt();
                if (count < 0 || std::size_t(count) > file.left()) {
                    throw ChunkError("implausible player count");
                }
                for (std::int32_t i = 0; i < count; ++i) {
                    scriptsFile.playerNames.push_back(file.readAsciiString());
                    if (dictionaries) {
                        file.readDict();  // a side WorldBuilder adds when the map lacks it
                    }
                }
            } else if (chunk.name == "ScriptTeams") {
                // ScriptDialog::ParseTeamsDataChunk: dictionaries up to the chunk's end.
                while (!file.atEndOfChunk()) {
                    scriptsFile.teams.push_back(file.readDict());
                }
            } else if (chunk.name == "ObjectsList") {
                DataChunkReader::Chunk object;
                while (file.openChunk(object)) {
                    scriptsFile.objectCount += object.name == "Object" ? 1 : 0;
                    file.closeChunk();
                }
            } else if (chunk.name == "PolygonTriggers") {
                scriptsFile.polygonTriggerCount = std::size_t(std::max(file.readInt(), 0));
            } else if (chunk.name == "WaypointsList") {
                scriptsFile.waypointLinkCount = std::size_t(std::max(file.readInt(), 0));
            }
            file.closeChunk();
        }
        return scriptsFile;
    }
}
