#pragma once

// Writes a replay trace database (the engine's -replayTrace, GameLogic/ReplayTrace.h): a new file, the
// tables of schema.h, then rows. Rows go into a transaction that commit() ends (and the next row starts
// a new one), so the engine commits once every few hundred frames. The journal and syncing are off: a
// trace is written once, by one process, and a broken one is simply made again.

#include "replay_trace/meta_row.h"
#include "replay_trace/player_row.h"
#include "replay_trace/area_row.h"
#include "replay_trace/area_point_row.h"
#include "replay_trace/terrain_cell_row.h"
#include "replay_trace/object_type_row.h"
#include "replay_trace/object_type_kind_of_row.h"
#include "replay_trace/object_row.h"
#include "replay_trace/damage_row.h"
#include "replay_trace/death_row.h"
#include "replay_trace/death_area_row.h"
#include "replay_trace/removal_row.h"
#include "replay_trace/owner_change_row.h"
#include "replay_trace/construction_row.h"
#include "replay_trace/upgrade_row.h"
#include "replay_trace/science_row.h"
#include "replay_trace/rank_row.h"
#include "replay_trace/special_power_row.h"
#include "replay_trace/command_row.h"
#include "replay_trace/command_argument_row.h"
#include "replay_trace/money_row.h"
#include "replay_trace/trigger_variable_row.h"
#include "replay_trace/trigger_state_row.h"
#include "replay_trace/trigger_error_row.h"
#include "replay_trace/radar_event_row.h"
#include "replay_trace/trigger_message_row.h"
#include "replay_trace/crc_row.h"
#include "replay_trace/game_result_row.h"
#include "replay_trace/position_row.h"
#include "replay_trace/movement_row.h"

#include <memory>
#include <string>
#include <string_view>

namespace replay_trace {

    class TraceStorage;

    class TraceWriter {
      public:
        TraceWriter();

        ~TraceWriter();

        // Creates the file (an existing one is replaced) and its tables; the error text when that failed.
        std::string open(std::string_view path);

        bool isOpen() const;

        // Ends the transaction of the rows added since the last commit.
        void commit();

        // Commits and closes the file.
        void close();

        void add(const MetaRow& metaRow);

        void add(const PlayerRow& playerRow);

        void add(const AreaRow& areaRow);

        void add(const AreaPointRow& areaPointRow);

        void add(const TerrainCellRow& terrainCellRow);

        void add(const ObjectTypeRow& objectTypeRow);

        void add(const ObjectTypeKindOfRow& objectTypeKindOfRow);

        void add(const ObjectRow& objectRow);

        void add(const DamageRow& damageRow);

        void add(const DeathRow& deathRow);

        void add(const DeathAreaRow& deathAreaRow);

        void add(const RemovalRow& removalRow);

        void add(const OwnerChangeRow& ownerChangeRow);

        void add(const ConstructionRow& constructionRow);

        void add(const UpgradeRow& upgradeRow);

        void add(const ScienceRow& scienceRow);

        void add(const RankRow& rankRow);

        void add(const SpecialPowerRow& specialPowerRow);

        void add(const CommandRow& commandRow);

        void add(const CommandArgumentRow& commandArgumentRow);

        void add(const MoneyRow& moneyRow);

        void add(const TriggerVariableRow& triggerVariableRow);

        void add(const TriggerStateRow& triggerStateRow);

        void add(const TriggerErrorRow& triggerErrorRow);

        void add(const RadarEventRow& radarEventRow);

        void add(const TriggerMessageRow& triggerMessageRow);

        void add(const CrcRow& crcRow);

        void add(const GameResultRow& gameResultRow);

        void add(const PositionRow& positionRow);
        void add(const MovementRow& movementRow);

      private:
        void beginTransactionIfNone();

        std::unique_ptr<TraceStorage> traceStorage;

        bool inTransaction = false;
    };
}
