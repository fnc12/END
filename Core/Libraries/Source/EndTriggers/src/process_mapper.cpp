#include "end_triggers/process_mapper.h"

#include <cstddef>
#include <set>

namespace etg {

    SavedProcess
    ProcessMapper::save(const Program& program, std::string_view programHash, const Process& process) const {
        SavedProcess savedProcess;
        savedProcess.programHash = std::string(programHash);
        savedProcess.mapInitialized = process.mapInitialized;
        for (std::size_t index = 0; index < program.programVariables.size(); ++index) {
            const ProgramVariable& programVariable = program.programVariables.at(index);
            SavedVariable savedVariable;
            savedVariable.name = programVariable.name;
            savedVariable.valueType = programVariable.valueType;
            savedVariable.value = process.variableValues.at(index);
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
        for (const SuspendedRun& suspendedRun: process.suspendedRuns) {
            // The instruction before the resume is the run's wait (CompilePass: the suspend, then the next line).
            const Instruction& waitInstruction = program.instructions.at(suspendedRun.resumeInstruction - 1);
            SavedSuspendedRun savedSuspendedRun;
            savedSuspendedRun.triggerName = program.programTriggers.at(suspendedRun.triggerIndex).name;
            savedSuspendedRun.linePath = program.instructionSources.at(waitInstruction.sourceIndex).linePath;
            savedSuspendedRun.resumeFrame = suspendedRun.resumeFrame;
            savedSuspendedRun.eventResponses = suspendedRun.eventResponses;
            savedProcess.suspendedRuns.push_back(std::move(savedSuspendedRun));
        }
        return savedProcess;
    }

    std::variant<RestoredProcess, std::string> ProcessMapper::restore(const Program& program,
                                                                      std::string_view programHash,
                                                                      const SavedProcess& savedProcess,
                                                                      const Process& newGameProcess) const {
        if (newGameProcess.variableValues.size() != program.programVariables.size() ||
            newGameProcess.triggerStates.size() != program.programTriggers.size()) {
            return "the new game's process is not of this program";
        }
        const bool sameProgram = savedProcess.programHash == programHash;
        RestoredProcess restoredProcess;
        Process& process = restoredProcess.process;
        process = newGameProcess;
        process.mapInitialized = savedProcess.mapInitialized;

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
            if (savedVariable.valueType && programVariable.valueType != *savedVariable.valueType) {
                return "the variable \"" + savedVariable.name + "\" is " +
                       std::string(valueTypeName(*savedVariable.valueType)) + " in the save and " +
                       std::string(valueTypeName(programVariable.valueType)) + " in its trigger set compiled now";
            }
            if (savedVariable.value) {
                process.variableValues.at(*index) = *savedVariable.value;
            } else {
                restoredProcess.newGameValues.push_back("the value of the variable \"" + savedVariable.name + "\"");
            }
        }
        for (std::size_t index = 0; index < program.programVariables.size(); ++index) {
            if (restoredVariables.count(static_cast<std::uint32_t>(index)) == 0) {
                restoredProcess.newGameValues.push_back("the variable \"" + program.programVariables.at(index).name +
                                                        "\"");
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
            if (savedTrigger.on) {
                triggerState.on = *savedTrigger.on;
            } else {
                restoredProcess.newGameValues.push_back("the on/off state of the trigger \"" + savedTrigger.name +
                                                        "\"");
            }
            triggerState.failure.reset();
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
                triggerState.failure = RuntimeError{savedFailure->runtimeErrorKind,
                                                    savedFailure->frame,
                                                    instructionIndex,
                                                    savedFailure->firstOperand,
                                                    savedFailure->secondOperand};
            }
        }
        for (std::size_t index = 0; index < program.programTriggers.size(); ++index) {
            if (restoredTriggers.count(static_cast<std::uint32_t>(index)) == 0) {
                restoredProcess.newGameValues.push_back("the trigger \"" + program.programTriggers.at(index).name +
                                                        "\"");
            }
        }

        // The runs that wait: the new game has none, the save's come back in their order.
        process.suspendedRuns.clear();
        for (const SavedSuspendedRun& savedSuspendedRun: savedProcess.suspendedRuns) {
            const std::optional<std::uint32_t> index = this->findTrigger(program, savedSuspendedRun.triggerName);
            if (!index) {
                return "the save's run waiting in the trigger \"" + savedSuspendedRun.triggerName +
                       "\" is not in its trigger set compiled now";
            }
            const std::optional<std::uint32_t> waitInstruction =
                this->findWait(program, *index, savedSuspendedRun.linePath);
            if (!waitInstruction) {
                return "the save's run waiting at " + savedSuspendedRun.linePath + " of the trigger \"" +
                       savedSuspendedRun.triggerName + "\" has no wait there in its trigger set compiled now";
            }
            process.suspendedRuns.push_back(SuspendedRun{*index,
                                                         *waitInstruction + 1,
                                                         savedSuspendedRun.resumeFrame,
                                                         savedSuspendedRun.eventResponses});
        }
        return restoredProcess;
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

    std::optional<std::uint32_t>
    ProcessMapper::findWait(const Program& program, std::uint32_t triggerIndex, std::string_view linePath) const {
        for (std::size_t index = 0; index < program.instructions.size(); ++index) {
            const Instruction& instruction = program.instructions.at(index);
            const InstructionSource& instructionSource = program.instructionSources.at(instruction.sourceIndex);
            if (std::holds_alternative<Suspend>(instruction.operation) &&
                instructionSource.triggerIndex == triggerIndex && instructionSource.linePath == linePath) {
                return static_cast<std::uint32_t>(index);
            }
        }
        return std::nullopt;
    }

    std::uint32_t ProcessMapper::failureInstruction(const Program& program,
                                                    std::uint32_t triggerIndex,
                                                    std::string_view linePath) const {
        std::optional<std::uint32_t> firstOfTrigger;
        for (std::size_t index = 0; index < program.instructions.size(); ++index) {
            const InstructionSource& instructionSource =
                program.instructionSources.at(program.instructions.at(index).sourceIndex);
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
}
