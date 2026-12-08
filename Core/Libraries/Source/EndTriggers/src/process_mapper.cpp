#include "end_triggers/process_mapper.h"

#include <cstddef>
#include <set>

namespace etg {

    SavedProcess ProcessMapper::save(const Program& program, std::string_view programHash, const Process& process) const {
        SavedProcess savedProcess;
        savedProcess.programHash = std::string(programHash);
        savedProcess.mapInitialized = process.mapInitialized;
        for (std::size_t index = 0; index < program.programVariables.size(); ++index) {
            const ProgramVariable& programVariable = program.programVariables.at(index);
            SavedVariable savedVariable;
            savedVariable.name = programVariable.name;
            savedVariable.valueType = programVariable.valueType;
            savedVariable.value = process.variableValues.at(index);
            const auto place = static_cast<std::size_t>(savedVariable.value);
            if (programVariable.valueType == ValueType::text && savedVariable.value >= 0 && place < program.textConstants.size()) {
                savedVariable.text = program.textConstants.at(place);
            } else if (programVariable.valueType == ValueType::trigger && savedVariable.value >= 0 &&
                       place < program.programTriggers.size()) {
                savedVariable.triggerName = program.programTriggers.at(place).name;
            }
            savedProcess.variables.push_back(std::move(savedVariable));
        }
        for (std::size_t index = 0; index < program.programTriggers.size(); ++index) {
            const TriggerState& triggerState = process.triggerStates.at(index);
            SavedTrigger savedTrigger;
            savedTrigger.name = program.programTriggers.at(index).name;
            savedTrigger.on = triggerState.on;
            if (const std::optional<RuntimeError>& failure = triggerState.failure) {
                SavedFailure savedFailure;
                savedFailure.runtimeErrorKind = failure->runtimeErrorKind;
                savedFailure.frame = failure->frame;
                savedFailure.instructionIndex = failure->instructionIndex;
                if (failure->instructionIndex < program.instructions.size()) {
                    const Instruction& instruction = program.instructions.at(failure->instructionIndex);
                    savedFailure.linePath = program.instructionSources.at(instruction.sourceIndex).linePath;
                }
                savedFailure.firstOperand = failure->firstOperand;
                savedFailure.secondOperand = failure->secondOperand;
                savedTrigger.failure = std::move(savedFailure);
            }
            savedProcess.triggers.push_back(std::move(savedTrigger));
        }
        return savedProcess;
    }

    std::variant<SavedProcess, std::string> ProcessMapper::fromPlaces(const Program& program, std::string_view programHash,
                                                                      const Process& placedProcess) const {
        if (placedProcess.variableValues.size() != program.programVariables.size()) {
            return "the save has " + std::to_string(placedProcess.variableValues.size()) + " variables, its trigger set compiled now has " +
                   std::to_string(program.programVariables.size());
        }
        if (placedProcess.triggerStates.size() != program.programTriggers.size()) {
            return "the save has " + std::to_string(placedProcess.triggerStates.size()) + " trigger states, its trigger set compiled now has " +
                   std::to_string(program.programTriggers.size()) + " triggers";
        }
        // The values that are places of the program (texts, triggers) are named by this program's: the same
        // trigger set keeps its triggers in file order and its texts in the order they are written.
        SavedProcess savedProcess = this->save(program, programHash, placedProcess);
        // The saved layout kept no line path: a failed mark keeps only its instruction.
        for (SavedTrigger& savedTrigger: savedProcess.triggers) {
            if (savedTrigger.failure) {
                savedTrigger.failure->linePath.clear();
            }
        }
        return savedProcess;
    }

    std::variant<Process, std::string> ProcessMapper::restore(const Program& program, std::string_view programHash,
                                                              const SavedProcess& savedProcess) const {
        const bool sameProgram = savedProcess.programHash == programHash;
        Process process;
        process.mapInitialized = savedProcess.mapInitialized;
        process.variableValues.assign(program.programVariables.size(), 0);
        process.triggerStates.assign(program.programTriggers.size(), TriggerState{});

        std::set<std::uint32_t> restoredVariables;
        for (const SavedVariable& savedVariable: savedProcess.variables) {
            const std::optional<std::uint32_t> index = this->findVariable(program, savedVariable.name);
            if (!index) {
                return "the save's variable \"" + savedVariable.name + "\" is not in its trigger set compiled now";
            }
            if (!restoredVariables.insert(*index).second) {
                return "the save has the variable \"" + savedVariable.name + "\" twice";
            }
            const ProgramVariable& programVariable = program.programVariables.at(*index);
            if (programVariable.valueType != savedVariable.valueType) {
                return "the variable \"" + savedVariable.name + "\" is " + std::string(valueTypeName(savedVariable.valueType)) +
                       " in the save and " + std::string(valueTypeName(programVariable.valueType)) + " in its trigger set compiled now";
            }
            std::variant<std::int32_t, std::string> value = this->restoreValue(program, savedVariable);
            if (std::string* problem = std::get_if<std::string>(&value)) {
                return std::move(*problem);
            }
            process.variableValues.at(*index) = std::get<std::int32_t>(value);
        }
        for (std::size_t index = 0; index < program.programVariables.size(); ++index) {
            if (restoredVariables.count(static_cast<std::uint32_t>(index)) == 0) {
                return "the variable \"" + program.programVariables.at(index).name + "\" of its trigger set compiled now is not in the save";
            }
        }

        std::set<std::uint32_t> restoredTriggers;
        for (const SavedTrigger& savedTrigger: savedProcess.triggers) {
            const std::optional<std::uint32_t> index = this->findTrigger(program, savedTrigger.name);
            if (!index) {
                return "the save's trigger \"" + savedTrigger.name + "\" is not in its trigger set compiled now";
            }
            if (!restoredTriggers.insert(*index).second) {
                return "the save has the trigger \"" + savedTrigger.name + "\" twice";
            }
            TriggerState& triggerState = process.triggerStates.at(*index);
            triggerState.on = savedTrigger.on;
            if (const std::optional<SavedFailure>& savedFailure = savedTrigger.failure) {
                std::uint32_t instructionIndex = 0;
                if (sameProgram) {
                    if (savedFailure->instructionIndex >= program.instructions.size()) {
                        return "the failed mark of the trigger \"" + savedTrigger.name + "\" names instruction " +
                               std::to_string(savedFailure->instructionIndex) + " of a program of " +
                               std::to_string(program.instructions.size());
                    }
                    instructionIndex = savedFailure->instructionIndex;
                } else {
                    instructionIndex = this->failureInstruction(program, *index, savedFailure->linePath);
                }
                triggerState.failure = RuntimeError{savedFailure->runtimeErrorKind, savedFailure->frame, instructionIndex,
                                                    savedFailure->firstOperand, savedFailure->secondOperand};
            }
        }
        for (std::size_t index = 0; index < program.programTriggers.size(); ++index) {
            if (restoredTriggers.count(static_cast<std::uint32_t>(index)) == 0) {
                return "the trigger \"" + program.programTriggers.at(index).name + "\" of its trigger set compiled now is not in the save";
            }
        }
        return process;
    }

    std::optional<std::uint32_t> ProcessMapper::findVariable(const Program& program, std::string_view name) const {
        for (std::size_t index = 0; index < program.programVariables.size(); ++index) {
            if (program.programVariables.at(index).name == name) {
                return static_cast<std::uint32_t>(index);
            }
        }
        return std::nullopt;
    }

    std::optional<std::uint32_t> ProcessMapper::findTrigger(const Program& program, std::string_view name) const {
        for (std::size_t index = 0; index < program.programTriggers.size(); ++index) {
            if (program.programTriggers.at(index).name == name) {
                return static_cast<std::uint32_t>(index);
            }
        }
        return std::nullopt;
    }

    std::optional<std::uint32_t> ProcessMapper::findText(const Program& program, const TextConstant& textConstant) const {
        for (std::size_t index = 0; index < program.textConstants.size(); ++index) {
            if (program.textConstants.at(index) == textConstant) {
                return static_cast<std::uint32_t>(index);
            }
        }
        return std::nullopt;
    }

    std::uint32_t ProcessMapper::failureInstruction(const Program& program, std::uint32_t triggerIndex, std::string_view linePath) const {
        std::optional<std::uint32_t> firstOfTrigger;
        for (std::size_t index = 0; index < program.instructions.size(); ++index) {
            const InstructionSource& instructionSource = program.instructionSources.at(program.instructions.at(index).sourceIndex);
            if (instructionSource.triggerIndex != triggerIndex) {
                continue;
            }
            if (!linePath.empty() && instructionSource.linePath == linePath) {
                return static_cast<std::uint32_t>(index);
            }
            if (!firstOfTrigger) {
                firstOfTrigger = static_cast<std::uint32_t>(index);
            }
        }
        return firstOfTrigger.value_or(program.programTriggers.at(triggerIndex).conditionsEntry);
    }

    std::variant<std::int32_t, std::string> ProcessMapper::restoreValue(const Program& program, const SavedVariable& savedVariable) const {
        if (savedVariable.text) {
            const std::optional<std::uint32_t> index = this->findText(program, *savedVariable.text);
            if (!index) {
                return "the text \"" + savedVariable.text->utf8 + "\" of the variable \"" + savedVariable.name +
                       "\" is not in its trigger set compiled now";
            }
            return static_cast<std::int32_t>(*index);
        }
        if (savedVariable.triggerName) {
            const std::optional<std::uint32_t> index = this->findTrigger(program, *savedVariable.triggerName);
            if (!index) {
                return "the trigger \"" + *savedVariable.triggerName + "\" of the variable \"" + savedVariable.name +
                       "\" is not in its trigger set compiled now";
            }
            return static_cast<std::int32_t>(*index);
        }
        return savedVariable.value;
    }
}
