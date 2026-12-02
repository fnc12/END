#include "end_triggers/virtual_machine.h"

#include "execution_run.h"

#include <cstddef>

namespace etg {

    VirtualMachine::VirtualMachine(const FunctionTable& functionTable, std::uint32_t instructionBudget) :
        functionTable(functionTable), instructionBudget(instructionBudget) {}

    StartResult
    VirtualMachine::start(const Program& program, const Links& links, EngineFunctions& engineFunctions) const {
        StartResult startResult;
        Process& process = startResult.process;
        process.variableValues.assign(program.programVariables.size(), 0);
        process.triggerStates.reserve(program.programTriggers.size());
        for (const ProgramTrigger& programTrigger: program.programTriggers) {
            process.triggerStates.push_back(TriggerState{programTrigger.initiallyOn, std::nullopt});
        }
        ExecutionRun
            executionRun(this->functionTable, this->instructionBudget, program, links, process, engineFunctions, 0);
        startResult.runtimeError = executionRun.run(program.initializationEntry, EventResponses{});
        return startResult;
    }

    PassResult VirtualMachine::runPass(const Program& program,
                                       const Links& links,
                                       Process& process,
                                       EngineFunctions& engineFunctions,
                                       std::uint32_t frame) const {
        PassResult passResult;
        const auto triggerCount = static_cast<std::uint32_t>(program.programTriggers.size());
        const auto runListening = [&](const auto& listens, const EventResponses& eventResponses) {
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
        };

        if (!process.mapInitialized) {
            process.mapInitialized = true;
            runListening(
                [](const TriggerEvent& triggerEvent) {
                    return std::holds_alternative<MapInitializationEvent>(triggerEvent.event);
                },
                EventResponses{});
        }

        // Events raised while the pass runs are appended and handled in this pass, up to the limit.
        std::size_t handledEvents = 0;
        while (handledEvents < process.queuedEvents.size() && handledEvents < maximumEventsPerPass) {
            const QueuedEvent queuedEvent = process.queuedEvents.at(handledEvents);
            ++handledEvents;
            runListening(
                [&queuedEvent](const TriggerEvent& triggerEvent) {
                    const auto* engineEvent = std::get_if<EngineEvent>(&triggerEvent.event);
                    return engineEvent && engineEvent->functionId == queuedEvent.functionId;
                },
                queuedEvent.eventResponses);
        }
        process.queuedEvents.erase(process.queuedEvents.begin(),
                                   process.queuedEvents.begin() + static_cast<std::ptrdiff_t>(handledEvents));

        if (frame > 0) {
            runListening(
                [frame](const TriggerEvent& triggerEvent) {
                    const auto* periodicEvent = std::get_if<PeriodicEvent>(&triggerEvent.event);
                    return periodicEvent && frame % periodicEvent->periodFrames == 0;
                },
                EventResponses{});
        }
        return passResult;
    }

    std::optional<RuntimeError> VirtualMachine::runTrigger(const Program& program,
                                                           const Links& links,
                                                           Process& process,
                                                           EngineFunctions& engineFunctions,
                                                           std::uint32_t triggerIndex,
                                                           const EventResponses& eventResponses,
                                                           std::uint32_t frame) const {
        const ProgramTrigger& programTrigger = program.programTriggers.at(triggerIndex);
        if (!programTrigger.enabled || !process.triggerStates.at(triggerIndex).on) {
            return std::nullopt;
        }
        ExecutionRun
            executionRun(this->functionTable, this->instructionBudget, program, links, process, engineFunctions, frame);
        std::optional<RuntimeError> error = executionRun.run(programTrigger.conditionsEntry, eventResponses);
        TriggerState& triggerState = process.triggerStates.at(triggerIndex);
        if (error && !triggerState.failure) {
            triggerState.failure = error;
        }
        return error;
    }
}
