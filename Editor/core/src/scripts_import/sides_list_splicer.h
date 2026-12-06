#pragma once

#include "sides_list_insertion.h"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>

namespace end_editor {

    // Adds teams and scripts to a SidesList chunk's data (SidesList::ParseSidesDataChunk's layout: the
    // sides with their build lists, the team count and team dictionaries, then the PlayerScriptsList with a
    // ScriptList per player, whose scripts come before its groups as ScriptList::WriteScriptsDataChunk writes
    // them). Everything else stays byte for byte; the counts and the sizes of the chunks around the new
    // bytes are written again.
    class SidesListSplicer {
      public:
        // `names`: the map's name table (the chunk's ids). Throws ChunkError when the data cannot be read,
        // the chunk is of version 1 (no teams), it has no PlayerScriptsList or a player has no ScriptList.
        std::string insert(std::string_view data,
                           std::uint16_t version,
                           const std::map<std::uint32_t, std::string>& names,
                           const SidesListInsertion& sidesListInsertion) const;
    };
}
