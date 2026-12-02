#pragma once

#include "agent/readers/script_reader.h"
#include "storage.h"

#include <string>

namespace end_editor::agent {

    // ScriptReader over the core's store (map_script_*), with sqlite_orm.
    class StoreScriptReader : public ScriptReader {
      public:
        explicit StoreScriptReader(Storage& storage);

        ScriptTree scriptTree(std::string_view search) const override;

        std::optional<ScriptDetail> scriptDetail(std::int64_t id) const override;

      private:
        // The hints of a player (scriptId 0), of a script, or of the map (both 0).
        std::vector<ScriptHint> scriptHints(std::int64_t playerId, std::int64_t scriptId) const;

        // The lines of one section ("then", "else") of a script.
        std::vector<ScriptLine> scriptLines(std::int64_t scriptId, std::string_view section) const;

        // The conditions ("if"), one list per OR block.
        std::vector<std::vector<ScriptLine>> conditionBlocks(std::int64_t scriptId) const;

        ScriptLine scriptLine(MapScriptLineRow& mapScriptLineRow) const;

        Storage& storage;
    };
}
