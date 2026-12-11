#include "end_triggers/saved_process_migrator.h"

#include "end_triggers/saved_process_version.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace etg {

    namespace {
        // The enumerations as save version 3 numbered them (ValueType and RuntimeErrorKind then). Frozen: they
        // read old saves, so they never follow a later change of the enumerations.
        constexpr std::array<std::string_view, 12> version3ValueTypeNames{
            "integer",
            "boolean",
            "player",
            "object",
            "object_type",
            "area",
            "text",
            "trigger",
            "kind_of",
            "object_status",
            "death_type",
            "radar_event_type",
        };

        constexpr std::array<std::string_view, 6> version3RuntimeErrorKindNames{
            "overflow",
            "division_by_zero",
            "out_of_range",
            "no_such_entry",
            "instruction_budget",
            "event_depth",
        };

        SavedField* findField(SavedRecord& savedRecord, std::string_view name) {
            for (SavedField& savedField: savedRecord.savedFields) {
                if (savedField.name == name) {
                    return &savedField;
                }
            }
            return nullptr;
        }

        // The field numbered by a frozen enumeration, renamed and given the enumerator's name; a damaged refusal
        // when it is not an integer of that enumeration.
        template<std::size_t count>
        std::optional<SaveRefusal> nameEnumerator(SavedRecord& savedRecord,
                                                  std::string_view indexName,
                                                  std::string_view newName,
                                                  const std::array<std::string_view, count>& names) {
            SavedField* savedField = findField(savedRecord, indexName);
            if (savedField == nullptr) {
                return std::nullopt;
            }
            const std::int64_t* index = std::get_if<std::int64_t>(&savedField->savedValue);
            if (index == nullptr || *index < 0 || *index >= static_cast<std::int64_t>(names.size())) {
                return SaveRefusal{SaveRefusalKind::damaged,
                                   "the record \"" + savedRecord.kind + "\" of save version 3 has a field \"" +
                                       std::string(indexName) + "\" that is not one of its enumerators"};
            }
            savedField->name = std::string(newName);
            savedField->savedValue = std::string(names.at(static_cast<std::size_t>(*index)));
            return std::nullopt;
        }
    }

    std::variant<std::vector<SavedRecord>, SaveRefusal>
    SavedProcessMigrator::migrate(std::vector<SavedRecord> savedRecords,
                                  std::uint32_t version,
                                  const Program& program) const {
        if (version > savedProcessVersion) {
            return SaveRefusal{SaveRefusalKind::newerVersion,
                               "the END triggers save version " + std::to_string(version) +
                                   " is newer than this build's " + std::to_string(savedProcessVersion)};
        }
        if (version < oldestSavedProcessVersion) {
            return SaveRefusal{
                SaveRefusalKind::olderVersion,
                "the END triggers save version " + std::to_string(version) +
                    " was written only by dev builds that queued engine events; no migration starts there"};
        }
        for (std::uint32_t step = version; step < savedProcessVersion; ++step) {
            std::optional<SaveRefusal> refusal;
            switch (step) {
                case 2:
                    refusal = this->fromVersion2(savedRecords, program);
                    break;
                case 3:
                    refusal = this->fromVersion3(savedRecords);
                    break;
                default:
                    refusal = SaveRefusal{SaveRefusalKind::olderVersion,
                                          "no migration from END triggers save version " + std::to_string(step)};
                    break;
            }
            if (refusal) {
                return std::move(*refusal);
            }
        }
        return savedRecords;
    }

    std::optional<SaveRefusal> SavedProcessMigrator::fromVersion2(std::vector<SavedRecord>& savedRecords,
                                                                  const Program& program) const {
        std::size_t variableCount = 0;
        std::size_t triggerCount = 0;
        for (const SavedRecord& savedRecord: savedRecords) {
            if (savedRecord.kind == "variable") {
                ++variableCount;
            } else if (savedRecord.kind == "trigger") {
                ++triggerCount;
            }
        }
        if (variableCount != program.programVariables.size()) {
            return SaveRefusal{SaveRefusalKind::notMapped,
                               "the save has " + std::to_string(variableCount) +
                                   " variables, its trigger set compiled now has " +
                                   std::to_string(program.programVariables.size())};
        }
        if (triggerCount != program.programTriggers.size()) {
            return SaveRefusal{SaveRefusalKind::notMapped,
                               "the save has " + std::to_string(triggerCount) +
                                   " trigger states, its trigger set compiled now has " +
                                   std::to_string(program.programTriggers.size()) + " triggers"};
        }
        // The same trigger set compiled again keeps its variables and triggers in file order.
        std::size_t variableIndex = 0;
        std::size_t triggerIndex = 0;
        for (SavedRecord& savedRecord: savedRecords) {
            if (savedRecord.kind == "variable") {
                savedRecord.savedFields.insert(savedRecord.savedFields.begin(),
                                               SavedField{"name", program.programVariables.at(variableIndex).name});
                ++variableIndex;
            } else if (savedRecord.kind == "trigger") {
                savedRecord.savedFields.insert(savedRecord.savedFields.begin(),
                                               SavedField{"name", program.programTriggers.at(triggerIndex).name});
                ++triggerIndex;
            }
        }
        return std::nullopt;
    }

    std::optional<SaveRefusal> SavedProcessMigrator::fromVersion3(std::vector<SavedRecord>& savedRecords) const {
        for (SavedRecord& savedRecord: savedRecords) {
            if (savedRecord.kind == "variable") {
                if (auto refusal = nameEnumerator(savedRecord, "value_type_index", "type", version3ValueTypeNames)) {
                    return refusal;
                }
            } else if (savedRecord.kind == "trigger") {
                if (auto refusal = nameEnumerator(savedRecord,
                                                  "failure_kind_index",
                                                  "failure_kind",
                                                  version3RuntimeErrorKindNames)) {
                    return refusal;
                }
            }
        }
        return std::nullopt;
    }
}
