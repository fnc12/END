#include "replay_trace/trace_writer.h"

#include "trace_storage.h"

#include <filesystem>
#include <system_error>

namespace replay_trace {

    TraceStorage::TraceStorage(std::string path) : storage(makeStorage(std::move(path))) {}

    TraceWriter::TraceWriter() = default;

    TraceWriter::~TraceWriter() {
        this->close();
    }

    std::string TraceWriter::open(std::string_view path) {
        this->close();
        const std::filesystem::path filePath(path);
        std::error_code errorCode;
        std::filesystem::remove(filePath, errorCode);
        try {
            this->traceStorage = std::make_unique<TraceStorage>(std::string(path));
            Storage& storage = this->traceStorage->storage;
            storage.open_forever();
            storage.pragma.journal_mode(sqlite_orm::journal_mode::OFF);
            storage.pragma.synchronous(0);
            storage.sync_schema();
        } catch (const std::exception& exception) {
            this->traceStorage.reset();
            return exception.what();
        }
        return {};
    }

    bool TraceWriter::isOpen() const {
        return this->traceStorage != nullptr;
    }

    void TraceWriter::beginTransactionIfNone() {
        if (!this->inTransaction) {
            this->traceStorage->storage.begin_transaction();
            this->inTransaction = true;
        }
    }

    void TraceWriter::commit() {
        if (this->traceStorage && this->inTransaction) {
            this->traceStorage->storage.commit();
            this->inTransaction = false;
        }
    }

    void TraceWriter::close() {
        this->commit();
        this->traceStorage.reset();
    }

    void TraceWriter::add(const MetaRow& metaRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(metaRow);
    }

    void TraceWriter::add(const PlayerRow& playerRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(playerRow);
    }

    void TraceWriter::add(const AreaRow& areaRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(areaRow);
    }

    void TraceWriter::add(const AreaPointRow& areaPointRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(areaPointRow);
    }

    void TraceWriter::add(const TerrainCellRow& terrainCellRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(terrainCellRow);
    }

    void TraceWriter::add(const ObjectTypeRow& objectTypeRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(objectTypeRow);
    }

    void TraceWriter::add(const ObjectTypeKindOfRow& objectTypeKindOfRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(objectTypeKindOfRow);
    }

    void TraceWriter::add(const ObjectRow& objectRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(objectRow);
    }

    void TraceWriter::add(const DamageRow& damageRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(damageRow);
    }

    void TraceWriter::add(const DeathRow& deathRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(deathRow);
    }

    void TraceWriter::add(const DeathAreaRow& deathAreaRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(deathAreaRow);
    }

    void TraceWriter::add(const RemovalRow& removalRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(removalRow);
    }

    void TraceWriter::add(const OwnerChangeRow& ownerChangeRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(ownerChangeRow);
    }

    void TraceWriter::add(const ConstructionRow& constructionRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(constructionRow);
    }

    void TraceWriter::add(const UpgradeRow& upgradeRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(upgradeRow);
    }

    void TraceWriter::add(const ScienceRow& scienceRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(scienceRow);
    }

    void TraceWriter::add(const RankRow& rankRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(rankRow);
    }

    void TraceWriter::add(const SpecialPowerRow& specialPowerRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(specialPowerRow);
    }

    void TraceWriter::add(const CommandRow& commandRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(commandRow);
    }

    void TraceWriter::add(const CommandArgumentRow& commandArgumentRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(commandArgumentRow);
    }

    void TraceWriter::add(const MoneyRow& moneyRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(moneyRow);
    }

    void TraceWriter::add(const TriggerVariableRow& triggerVariableRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(triggerVariableRow);
    }

    void TraceWriter::add(const TriggerStateRow& triggerStateRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(triggerStateRow);
    }

    void TraceWriter::add(const TriggerErrorRow& triggerErrorRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(triggerErrorRow);
    }

    void TraceWriter::add(const RadarEventRow& radarEventRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(radarEventRow);
    }

    void TraceWriter::add(const TriggerMessageRow& triggerMessageRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(triggerMessageRow);
    }

    void TraceWriter::add(const CrcRow& crcRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(crcRow);
    }

    void TraceWriter::add(const GameResultRow& gameResultRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(gameResultRow);
    }

    void TraceWriter::add(const PositionRow& positionRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(positionRow);
    }

    void TraceWriter::add(const MovementRow& movementRow) {
        this->beginTransactionIfNone();
        this->traceStorage->storage.replace(movementRow);
    }
}
