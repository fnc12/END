#include "end_triggers/virtual_machine.h"

#include "execution_run.h"
#include "nested_run.h"

namespace etg {

    VirtualMachine::VirtualMachine(const FunctionTable& functionTable, std::uint32_t instructionBudget) :
        functionTable(functionTable), instructionBudget(instructionBudget) {}

    StartResult VirtualMachine::start(const Program& program, const Links& links, EngineFunctions& engineFunctions) {
        StartResult startResult;
        Process& process = startResult.process;
        process.variableValues.assign(program.programVariables.size(), 0);
        process.triggerStates.reserve(program.programTriggers.size());
        for (const ProgramTrigger& programTrigger: program.programTriggers) {
            process.triggerStates.push_back(TriggerState{programTrigger.initiallyOn, std::nullopt});
        }
        const NestedRun nestedRun(this->runNesting);
        ExecutionRun executionRun(this->functionTable,
                                  this->instructionBudget,
                                  this->runNesting,
                                  program,
                                  links,
                                  process,
                                  engineFunctions,
                                  0);
        startResult.runtimeError = executionRun.run(program.initializationEntry, EventResponses{});
        return startResult;
    }

    template<class Listens>
    PassResult VirtualMachine::runListening(const Program& program,
                                            const Links& links,
                                            Process& process,
                                            EngineFunctions& engineFunctions,
                                            const Listens& listens,
                                            const EventResponses& eventResponses,
                                            std::uint32_t frame) {
        PassResult passResult;
        const auto triggerCount = static_cast<std::uint32_t>(program.programTriggers.size());
        for (std::uint32_t triggerIndex = 0; triggerIndex < triggerCount; ++triggerIndex) {
            for (const TriggerEvent& triggerEvent: program.programTriggers.at(triggerIndex).triggerEvents) {
                if (!listens(triggerEvent)) {
                    continue;
                }
                std::optional<RuntimeError> error =
                    this->runTrigger(program, links, process, engineFunctions, triggerIndex, eventResponses, frame);
                if (error) {
                    passResult.triggerFailures.push_back(TriggerFailure{triggerIndex, *error});
                }
            }
        }
        return passResult;
    }

    PassResult VirtualMachine::runPass(const Program& program,
                                       const Links& links,
                                       Process& process,
                                       EngineFunctions& engineFunctions,
                                       std::uint32_t frame) {
        PassResult passResult;
        if (!process.mapInitialized) {
            process.mapInitialized = true;
            passResult = this->runListening(
                program,
                links,
                process,
                engineFunctions,
                [](const TriggerEvent& triggerEvent) {
                    return std::holds_alternative<MapInitializationEvent>(triggerEvent.event);
                },
                EventResponses{},
                frame);
        }
        if (frame > 0) {
            PassResult periodic = this->runListening(
                program,
                links,
                process,
                engineFunctions,
                [frame](const TriggerEvent& triggerEvent) {
                    const auto* periodicEvent = std::get_if<PeriodicEvent>(&triggerEvent.event);
                    return periodicEvent && frame % periodicEvent->periodFrames == 0;
                },
                EventResponses{},
                frame);
            passResult.triggerFailures.insert(passResult.triggerFailures.end(),
                                              periodic.triggerFailures.begin(),
                                              periodic.triggerFailures.end());
        }
        return passResult;
    }

    PassResult VirtualMachine::raiseEvent(const Program& program,
                                          const Links& links,
                                          Process& process,
                                          EngineFunctions& engineFunctions,
                                          FunctionId eventFunctionId,
                                          const EventResponses& eventResponses,
                                          std::uint32_t frame) {
        if (this->runNesting.depth >= maximumNestedRuns) {
            if (!this->runNesting.refusedEvent) {
                this->runNesting.refusedEvent = eventFunctionId;
            }
            return PassResult{};
        }
        return this->runListening(
            program,
            links,
            process,
            engineFunctions,
            [eventFunctionId](const TriggerEvent& triggerEvent) {
                const auto* engineEvent = std::get_if<EngineEvent>(&triggerEvent.event);
                return engineEvent && engineEvent->functionId == eventFunctionId;
            },
            eventResponses,
            frame);
    }

    std::optional<RuntimeError> VirtualMachine::runTrigger(const Program& program,
                                                           const Links& links,
                                                           Process& process,
                                                           EngineFunctions& engineFunctions,
                                                           std::uint32_t triggerIndex,
                                                           const EventResponses& eventResponses,
                                                           std::uint32_t frame) {
        const ProgramTrigger& programTrigger = program.programTriggers.at(triggerIndex);
        if (!programTrigger.enabled || !process.triggerStates.at(triggerIndex).on) {
            return std::nullopt;
        }
        std::optional<RuntimeError> error;
        {
            const NestedRun nestedRun(this->runNesting);
            ExecutionRun executionRun(this->functionTable,
                                      this->instructionBudget,
                                      this->runNesting,
                                      program,
                                      links,
                                      process,
                                      engineFunctions,
                                      frame);
            error = executionRun.run(programTrigger.conditionsEntry, eventResponses);
        }
        // The run's events may have run other triggers: the state is read again.
        TriggerState& triggerState = process.triggerStates.at(triggerIndex);
        if (error && !triggerState.failure) {
            triggerState.failure = error;
        }
        return error;
    }

    std::uint32_t VirtualMachine::nestedRuns() const {
        return this->runNesting.depth;
    }
}
