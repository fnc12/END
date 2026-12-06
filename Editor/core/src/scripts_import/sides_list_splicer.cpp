#include "sides_list_splicer.h"

#include "data_chunk.h"
#include "single_chunk_file.h"

#include <algorithm>
#include <vector>

namespace end_editor {

    namespace {
        constexpr std::uint16_t sidesVersionWithTeams = 2;  // K_SIDES_DATA_VERSION_2
        constexpr std::uint16_t sidesVersionWithBuildListScripts = 3;  // K_SIDES_DATA_VERSION_3

        void putU32At(std::string& out, std::size_t at, std::uint32_t value) {
            for (std::size_t i = 0; i < 4; ++i) {
                out.at(at + i) = char((value >> (8 * i)) & 0xFF);
            }
        }

        std::uint32_t readU32At(std::string_view bytes, std::size_t at) {
            std::uint32_t value = 0;
            for (std::size_t i = 0; i < 4; ++i) {
                value |= std::uint32_t(std::uint8_t(bytes.at(at + i))) << (8 * i);
            }
            return value;
        }

        // Bytes to put in at an offset of the original data; at the same offset, the lower `order` first.
        struct Placement {
            std::size_t offset = 0;
            int order = 0;
            const std::string* bytes = nullptr;
        };

        // Where a ScriptList is: its header, its first ScriptGroup (or its end), its end (offsets in the data).
        struct ScriptListSpan {
            std::size_t header = 0;
            std::size_t firstGroup = 0;
            std::size_t end = 0;
        };
    }

    std::string SidesListSplicer::insert(std::string_view data,
                                         std::uint16_t version,
                                         const std::map<std::uint32_t, std::string>& names,
                                         const SidesListInsertion& sidesListInsertion) const {
        if (version < sidesVersionWithTeams) {
            throw ChunkError("the SidesList chunk is of version 1, which has no teams");
        }
        const SingleChunkFile singleChunkFile;
        const auto chunkFile = singleChunkFile.make(names, "SidesList", version, data);
        DataChunkReader file(chunkFile);
        DataChunkReader::Chunk sidesList;
        file.openChunk(sidesList);
        const auto base = sidesList.start;
        // The sides and their build lists (SidesList::ParseSidesDataChunk), only to get past them.
        const auto sideCount = file.readInt();
        if (sideCount < 0 || std::size_t(sideCount) > data.size()) {
            throw ChunkError("implausible side count");
        }
        for (std::int32_t i = 0; i < sideCount; ++i) {
            file.readDict();
            const auto buildListCount = file.readInt();
            for (std::int32_t j = 0; j < buildListCount; ++j) {
                file.readAsciiString();
                file.readAsciiString();
                for (int k = 0; k < 4; ++k) {
                    file.readReal();
                }
                file.readByte();
                file.readInt();
                if (version >= sidesVersionWithBuildListScripts) {
                    file.readAsciiString();
                    file.readInt();
                    file.readByte();
                    file.readByte();
                    file.readByte();
                }
            }
        }
        const auto teamCountAt = file.offset() - base;
        const auto teamCount = file.readInt();
        for (std::int32_t i = 0; i < teamCount; ++i) {
            file.readDict();
        }
        const auto teamsEnd = file.offset() - base;
        DataChunkReader::Chunk playerScriptsList;
        bool found = false;
        std::vector<ScriptListSpan> scriptLists;
        while (!found && file.openChunk(playerScriptsList)) {
            if (playerScriptsList.name == "PlayerScriptsList") {
                found = true;
                DataChunkReader::Chunk scriptList;
                while (file.openChunk(scriptList)) {
                    if (scriptList.name == "ScriptList") {
                        ScriptListSpan span{scriptList.start - DataChunkReader::headerBytes - base,
                                            scriptList.end - base,
                                            scriptList.end - base};
                        DataChunkReader::Chunk entry;
                        while (file.openChunk(entry)) {
                            if (entry.name == "ScriptGroup" && span.firstGroup == span.end) {
                                span.firstGroup = entry.start - DataChunkReader::headerBytes - base;
                            }
                            file.closeChunk();
                        }
                        scriptLists.push_back(span);
                    }
                    file.closeChunk();
                }
            }
            file.closeChunk();
        }
        if (!found) {
            throw ChunkError("the SidesList has no PlayerScriptsList");
        }
        const auto playerScriptsListHeader = playerScriptsList.start - DataChunkReader::headerBytes - base;
        if (playerScriptsListHeader != teamsEnd) {
            throw ChunkError("the SidesList has bytes between its teams and its PlayerScriptsList");
        }

        // The counts and sizes first, in a copy of the original, then the new bytes from the back.
        std::string out(data);
        std::size_t added = 0;
        std::vector<Placement> placements;
        placements.push_back(Placement{teamsEnd, 0, &sidesListInsertion.teams});
        for (const auto& sideScriptsInsertion: sidesListInsertion.sideScripts) {
            if (sideScriptsInsertion.side >= scriptLists.size()) {
                throw ChunkError("player " + std::to_string(sideScriptsInsertion.side + 1) + " has no ScriptList");
            }
            const auto& span = scriptLists.at(sideScriptsInsertion.side);
            const auto more = sideScriptsInsertion.scripts.size() + sideScriptsInsertion.groups.size();
            putU32At(out, span.header + 6, std::uint32_t(readU32At(data, span.header + 6) + more));
            added += more;
            placements.push_back(
                Placement{span.header + DataChunkReader::headerBytes, 0, &sideScriptsInsertion.scripts});
            placements.push_back(Placement{span.firstGroup, 1, &sideScriptsInsertion.groups});
        }
        putU32At(out, playerScriptsListHeader + 6, std::uint32_t(readU32At(data, playerScriptsListHeader + 6) + added));
        putU32At(out, teamCountAt, std::uint32_t(teamCount + sidesListInsertion.teamCount));
        std::stable_sort(placements.begin(), placements.end(), [](const Placement& left, const Placement& right) {
            return left.offset != right.offset ? left.offset > right.offset : left.order > right.order;
        });
        for (const auto& placement: placements) {
            out.insert(placement.offset, *placement.bytes);
        }
        return out;
    }
}
