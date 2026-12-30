#include "end_triggers/saved_process_records.h"

#include "saved_record_reader.h"

#include <string>
#include <utility>

namespace etg {

    namespace {
        SavedField field(std::string_view name, SavedValue savedValue) {
            return SavedField{std::string(name), std::move(savedValue)};
        }

        SavedField integerField(std::string_view name, std::int64_t value) {
            return field(name, SavedValue{value});
        }

        // The failure details of the versions by names (3 and later), after the kind's own field.
        void addFailureDetails(std::vector<SavedField>& savedFields, const SavedFailure& savedFailure) {
            savedFields.push_back(integerField("failure_frame", savedFailure.frame));
            savedFields.push_back(integerField("failure_instruction", savedFailure.instructionIndex));
            savedFields.push_back(field("failure_line_path", savedFailure.linePath));
            savedFields.push_back(integerField("failure_first_operand", savedFailure.firstOperand));
            savedFields.push_back(integerField("failure_second_operand", savedFailure.secondOperand));
        }

        SavedRecord processRecord(std::string_view programHash, bool mapInitialized) {
            return SavedRecord{
                "process",
                {field("program_hash", std::string(programHash)), field("map_initialized", mapInitialized)}};
        }
    }

    std::vector<SavedRecord> SavedProcessRecords::records(const SavedProcess& savedProcess) const {
        std::vector<SavedRecord> savedRecords;
        savedRecords.reserve(1 + savedProcess.variables.size() + savedProcess.triggers.size());
        savedRecords.push_back(processRecord(savedProcess.programHash, savedProcess.mapInitialized));
        for (const SavedVariable& savedVariable: savedProcess.variables) {
            SavedRecord savedRecord{"variable", {field("name", savedVariable.name)}};
            if (savedVariable.valueType) {
                savedRecord.savedFields.push_back(field("type", std::string(valueTypeName(*savedVariable.valueType))));
            }
            if (savedVariable.value) {
                savedRecord.savedFields.push_back(integerField("value", *savedVariable.value));
            }
            savedRecords.push_back(std::move(savedRecord));
        }
        for (const SavedTrigger& savedTrigger: savedProcess.triggers) {
            SavedRecord savedRecord{"trigger", {field("name", savedTrigger.name)}};
            if (savedTrigger.on) {
                savedRecord.savedFields.push_back(field("on", *savedTrigger.on));
            }
            if (const std::optional<SavedFailure>& savedFailure = savedTrigger.failure) {
                savedRecord.savedFields.push_back(
                    field("failure_kind", std::string(runtimeErrorKindName(savedFailure->runtimeErrorKind))));
                addFailureDetails(savedRecord.savedFields, *savedFailure);
            }
            savedRecords.push_back(std::move(savedRecord));
        }
        for (const SavedSuspendedRun& savedSuspendedRun: savedProcess.suspendedRuns) {
            const EventResponses& eventResponses = savedSuspendedRun.eventResponses;
            savedRecords.push_back(SavedRecord{"suspended_run",
                                               {field("trigger", savedSuspendedRun.triggerName),
                                                field("line_path", savedSuspendedRun.linePath),
                                                integerField("resume_frame", savedSuspendedRun.resumeFrame),
                                                integerField("object", eventResponses.object),
                                                integerField("killer", eventResponses.killer),
                                                integerField("death_type", eventResponses.deathType),
                                                integerField("kill_scored", eventResponses.killScored),
                                                integerField("attacker", eventResponses.attacker),
                                                integerField("attacking_player", eventResponses.attackingPlayer),
                                                integerField("player", eventResponses.player)}});
        }
        return savedRecords;
    }

    std::variant<SavedProcess, SaveRefusal>
    SavedProcessRecords::savedProcess(const std::vector<SavedRecord>& savedRecords) const {
        SavedProcess savedProcess;
        bool processSeen = false;
        for (const SavedRecord& savedRecord: savedRecords) {
            SavedRecordReader savedRecordReader(savedRecord);
            if (savedRecord.kind == "process") {
                if (processSeen) {
                    return SaveRefusal{SaveRefusalKind::damaged,
                                       "the END triggers records hold two \"process\" records"};
                }
                processSeen = true;
                savedProcess.programHash = savedRecordReader.text("program_hash").value_or("");
                const std::optional<bool> mapInitialized = savedRecordReader.boolean("map_initialized");
                savedRecordReader.require("map_initialized", mapInitialized.has_value());
                savedProcess.mapInitialized = mapInitialized.value_or(false);
            } else if (savedRecord.kind == "variable") {
                SavedVariable savedVariable;
                std::optional<std::string> name = savedRecordReader.text("name");
                savedRecordReader.require("name", name.has_value());
                savedVariable.name = name.value_or("");
                if (const std::optional<std::string> type = savedRecordReader.text("type")) {
                    savedVariable.valueType = valueTypeFromName(*type);
                    if (!savedVariable.valueType) {
                        return SaveRefusal{SaveRefusalKind::unknownContent,
                                           "the variable \"" + savedVariable.name + "\" has the type \"" + *type +
                                               "\", which this build does not know"};
                    }
                }
                savedVariable.value = savedRecordReader.signedInteger("value");
                savedProcess.variables.push_back(std::move(savedVariable));
            } else if (savedRecord.kind == "trigger") {
                SavedTrigger savedTrigger;
                std::optional<std::string> name = savedRecordReader.text("name");
                savedRecordReader.require("name", name.has_value());
                savedTrigger.name = name.value_or("");
                savedTrigger.on = savedRecordReader.boolean("on");
                const std::optional<std::string> failureKind = savedRecordReader.text("failure_kind");
                SavedFailure savedFailure;
                savedFailure.frame = savedRecordReader.unsignedInteger("failure_frame").value_or(0);
                savedFailure.instructionIndex = savedRecordReader.unsignedInteger("failure_instruction").value_or(0);
                savedFailure.linePath = savedRecordReader.text("failure_line_path").value_or("");
                savedFailure.firstOperand = savedRecordReader.signedInteger("failure_first_operand").value_or(0);
                savedFailure.secondOperand = savedRecordReader.signedInteger("failure_second_operand").value_or(0);
                if (failureKind) {
                    const std::optional<RuntimeErrorKind> runtimeErrorKind = runtimeErrorKindFromName(*failureKind);
                    if (!runtimeErrorKind) {
                        return SaveRefusal{SaveRefusalKind::unknownContent,
                                           "the trigger \"" + savedTrigger.name + "\" failed with \"" + *failureKind +
                                               "\", a runtime error this build does not know"};
                    }
                    savedFailure.runtimeErrorKind = *runtimeErrorKind;
                    savedTrigger.failure = std::move(savedFailure);
                }
                savedProcess.triggers.push_back(std::move(savedTrigger));
            } else if (savedRecord.kind == "suspended_run") {
                SavedSuspendedRun savedSuspendedRun;
                const std::optional<std::string> trigger = savedRecordReader.text("trigger");
                savedRecordReader.require("trigger", trigger.has_value());
                const std::optional<std::string> linePath = savedRecordReader.text("line_path");
                savedRecordReader.require("line_path", linePath.has_value());
                const std::optional<std::uint32_t> resumeFrame = savedRecordReader.unsignedInteger("resume_frame");
                savedRecordReader.require("resume_frame", resumeFrame.has_value());
                savedSuspendedRun.triggerName = trigger.value_or("");
                savedSuspendedRun.linePath = linePath.value_or("");
                savedSuspendedRun.resumeFrame = resumeFrame.value_or(0);
                // A response the record does not hold is the one of no event (EventResponses' own values).
                EventResponses& eventResponses = savedSuspendedRun.eventResponses;
                eventResponses.object = savedRecordReader.signedInteger("object").value_or(eventResponses.object);
                eventResponses.killer = savedRecordReader.signedInteger("killer").value_or(eventResponses.killer);
                eventResponses.deathType =
                    savedRecordReader.signedInteger("death_type").value_or(eventResponses.deathType);
                eventResponses.killScored =
                    savedRecordReader.signedInteger("kill_scored").value_or(eventResponses.killScored);
                eventResponses.attacker = savedRecordReader.signedInteger("attacker").value_or(eventResponses.attacker);
                eventResponses.attackingPlayer =
                    savedRecordReader.signedInteger("attacking_player").value_or(eventResponses.attackingPlayer);
                eventResponses.player = savedRecordReader.signedInteger("player").value_or(eventResponses.player);
                savedProcess.suspendedRuns.push_back(std::move(savedSuspendedRun));
            } else {
                return SaveRefusal{SaveRefusalKind::unknownContent,
                                   "the END triggers records hold a \"" + savedRecord.kind +
                                       "\" record, which this build does not know"};
            }
            if (std::optional<SaveRefusal> problem = savedRecordReader.problem()) {
                return std::move(*problem);
            }
        }
        if (!processSeen) {
            return SaveRefusal{SaveRefusalKind::damaged, "the END triggers records hold no \"process\" record"};
        }
        return savedProcess;
    }

    std::vector<SavedRecord> SavedProcessRecords::version2Records(std::string_view programHash,
                                                                  const Process& placedProcess) const {
        std::vector<SavedRecord> savedRecords;
        savedRecords.reserve(1 + placedProcess.variableValues.size() + placedProcess.triggerStates.size());
        savedRecords.push_back(processRecord(programHash, placedProcess.mapInitialized));
        for (const std::int32_t value: placedProcess.variableValues) {
            savedRecords.push_back(SavedRecord{"variable", {integerField("value", value)}});
        }
        for (const TriggerState& triggerState: placedProcess.triggerStates) {
            SavedRecord savedRecord{"trigger", {field("on", triggerState.on)}};
            if (const std::optional<RuntimeError>& failure = triggerState.failure) {
                savedRecord.savedFields.push_back(
                    integerField("failure_kind_index", static_cast<std::uint8_t>(failure->runtimeErrorKind)));
                savedRecord.savedFields.push_back(integerField("failure_frame", failure->frame));
                savedRecord.savedFields.push_back(integerField("failure_instruction", failure->instructionIndex));
                savedRecord.savedFields.push_back(integerField("failure_first_operand", failure->firstOperand));
                savedRecord.savedFields.push_back(integerField("failure_second_operand", failure->secondOperand));
            }
            savedRecords.push_back(std::move(savedRecord));
        }
        return savedRecords;
    }

    std::vector<SavedRecord> SavedProcessRecords::version3Records(const SavedProcess& version3Process) const {
        std::vector<SavedRecord> savedRecords;
        savedRecords.reserve(1 + version3Process.variables.size() + version3Process.triggers.size());
        savedRecords.push_back(processRecord(version3Process.programHash, version3Process.mapInitialized));
        for (const SavedVariable& savedVariable: version3Process.variables) {
            savedRecords.push_back(SavedRecord{
                "variable",
                {field("name", savedVariable.name),
                 integerField("value_type_index",
                              static_cast<std::uint8_t>(savedVariable.valueType.value_or(ValueType::integer))),
                 integerField("value", savedVariable.value.value_or(0))}});
        }
        for (const SavedTrigger& savedTrigger: version3Process.triggers) {
            SavedRecord savedRecord{"trigger",
                                    {field("name", savedTrigger.name), field("on", savedTrigger.on.value_or(true))}};
            if (const std::optional<SavedFailure>& savedFailure = savedTrigger.failure) {
                savedRecord.savedFields.push_back(
                    integerField("failure_kind_index", static_cast<std::uint8_t>(savedFailure->runtimeErrorKind)));
                addFailureDetails(savedRecord.savedFields, *savedFailure);
            }
            savedRecords.push_back(std::move(savedRecord));
        }
        return savedRecords;
    }
}
