#include "execution_run.h"

#include "end_triggers/virtual_machine_version.h"

#include <stdexcept>

namespace etg {

    ExecutionRun::ExecutionRun(const FunctionTable& functionTable,
                               std::uint32_t instructionBudget,
                               RunNesting& runNesting,
                               const Program& program,
                               const Links& links,
                               Process& process,
                               EngineFunctions& engineFunctions,
                               std::uint32_t frame,
                               std::optional<std::uint32_t> triggerIndex) :
        functionTable(functionTable), instructionBudget(instructionBudget), runNesting(runNesting), program(program),
        links(links), process(process), engineFunctions(engineFunctions), frame(frame), triggerIndex(triggerIndex) {}

    std::optional<RuntimeError> ExecutionRun::run(std::uint32_t entryInstruction,
                                                  const EventResponses& eventResponses) {
        this->registers.assign(this->program.registerCount, 0);
        this->eventResponses = eventResponses;
        this->nextInstruction = entryInstruction;
        this->halted = false;
        std::uint32_t executed = 0;
        while (!this->halted) {
            this->currentInstruction = this->nextInstruction;
            if (executed == this->instructionBudget) {
                return this->runtimeError(RuntimeErrorKind::instructionBudget, static_cast<std::int32_t>(executed), 0);
            }
            ++executed;
            const Instruction& instruction = this->program.instructions.at(this->currentInstruction);
            this->nextInstruction = this->currentInstruction + 1;
            std::optional<RuntimeError> error = std::visit(
                [this](const auto& operation) {
                    return this->execute(operation);
                },
                instruction.operation);
            if (error) {
                return error;
            }
        }
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const LoadInteger& loadInteger) {
        this->registerAt(loadInteger.targetRegister) = loadInteger.value;
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const LoadLink& loadLink) {
        this->registerAt(loadLink.targetRegister) = this->links.values.at(loadLink.linkIndex);
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const LoadVariable& loadVariable) {
        this->registerAt(loadVariable.targetRegister) = this->process.variableValues.at(loadVariable.variableIndex);
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const StoreVariable& storeVariable) {
        this->process.variableValues.at(storeVariable.variableIndex) = this->registerAt(storeVariable.sourceRegister);
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const LoadPredefinedVariable& loadPredefinedVariable) {
        const std::span<const std::int32_t> keys =
            this->registerRange(loadPredefinedVariable.firstKeyRegister, loadPredefinedVariable.keyCount);
        const std::optional<std::int32_t> value =
            this->engineFunctions.readPredefinedVariable(loadPredefinedVariable.predefinedVariableIndex, keys);
        if (!value) {
            std::int32_t firstKey = 0;
            if (!keys.empty()) {
                firstKey = keys.front();
            }
            return this->runtimeError(RuntimeErrorKind::noSuchEntry, firstKey, 0);
        }
        this->registerAt(loadPredefinedVariable.targetRegister) = *value;
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const StorePredefinedVariable& storePredefinedVariable) {
        const std::span<const std::int32_t> keys =
            this->registerRange(storePredefinedVariable.firstKeyRegister, storePredefinedVariable.keyCount);
        const std::int32_t value = this->registerAt(storePredefinedVariable.sourceRegister);
        std::int32_t firstKey = 0;
        if (!keys.empty()) {
            firstKey = keys.front();
        }
        const PredefinedVariableEntry& predefinedVariableEntry =
            this->functionTable.predefinedVariableAt(storePredefinedVariable.predefinedVariableIndex);
        if (predefinedVariableEntry.range && !predefinedVariableEntry.range->contains(value)) {
            return this->runtimeError(RuntimeErrorKind::outOfRange, value, firstKey);
        }
        if (!this->engineFunctions.writePredefinedVariable(storePredefinedVariable.predefinedVariableIndex,
                                                           keys,
                                                           value)) {
            return this->runtimeError(RuntimeErrorKind::noSuchEntry, firstKey, value);
        }
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const LoadEventResponse& loadEventResponse) {
        std::int32_t value = 0;
        switch (loadEventResponse.responses) {
            case Responses::object:
                value = this->eventResponses.object;
                break;
            case Responses::killer:
                value = this->eventResponses.killer;
                break;
            case Responses::deathType:
                value = this->eventResponses.deathType;
                break;
            case Responses::killScored:
                value = this->eventResponses.killScored;
                break;
            case Responses::attacker:
                value = this->eventResponses.attacker;
                break;
            case Responses::attackingPlayer:
                value = this->eventResponses.attackingPlayer;
                break;
            case Responses::player:
                value = this->eventResponses.player;
                break;
            default:
                throw std::logic_error("an event response the compiler does not load");
        }
        this->registerAt(loadEventResponse.targetRegister) = value;
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const ApplyBinaryOperator& applyBinaryOperator) {
        const std::int32_t leftValue = this->registerAt(applyBinaryOperator.leftRegister);
        const std::int32_t rightValue = this->registerAt(applyBinaryOperator.rightRegister);
        const BinaryOperator binaryOperator = applyBinaryOperator.binaryOperator;
        std::int32_t result = 0;
        if (isArithmetic(binaryOperator)) {
            const ArithmeticResult arithmeticResult = this->arithmetic.apply(binaryOperator, leftValue, rightValue);
            if (arithmeticResult.arithmeticError == ArithmeticError::overflow) {
                return this->runtimeError(RuntimeErrorKind::overflow, leftValue, rightValue);
            }
            if (arithmeticResult.arithmeticError == ArithmeticError::divisionByZero) {
                return this->runtimeError(RuntimeErrorKind::divisionByZero, leftValue, rightValue);
            }
            result = arithmeticResult.value;
        } else {
            bool holds = false;
            switch (binaryOperator) {
                case BinaryOperator::equal:
                    holds = leftValue == rightValue;
                    break;
                case BinaryOperator::notEqual:
                    holds = leftValue != rightValue;
                    break;
                case BinaryOperator::less:
                    holds = leftValue < rightValue;
                    break;
                case BinaryOperator::lessOrEqual:
                    holds = leftValue <= rightValue;
                    break;
                case BinaryOperator::greater:
                    holds = leftValue > rightValue;
                    break;
                case BinaryOperator::greaterOrEqual:
                    holds = leftValue >= rightValue;
                    break;
                case BinaryOperator::logicalAnd:
                    holds = leftValue != 0 && rightValue != 0;
                    break;
                case BinaryOperator::logicalOr:
                    holds = leftValue != 0 || rightValue != 0;
                    break;
                default:
                    break;
            }
            if (holds) {
                result = 1;
            }
        }
        this->registerAt(applyBinaryOperator.targetRegister) = result;
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const ApplyUnaryOperator& applyUnaryOperator) {
        const std::int32_t value = this->registerAt(applyUnaryOperator.sourceRegister);
        if (applyUnaryOperator.unaryOperator == UnaryOperator::logicalNot) {
            std::int32_t result = 0;
            if (value == 0) {
                result = 1;
            }
            this->registerAt(applyUnaryOperator.targetRegister) = result;
            return std::nullopt;
        }
        const ArithmeticResult arithmeticResult = this->arithmetic.negate(value);
        if (arithmeticResult.arithmeticError) {
            return this->runtimeError(RuntimeErrorKind::overflow, value, 0);
        }
        this->registerAt(applyUnaryOperator.targetRegister) = arithmeticResult.value;
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const ApplyFixedOperator& applyFixedOperator) {
        const std::int32_t leftValue = this->registerAt(applyFixedOperator.leftRegister);
        const std::int32_t rightValue = this->registerAt(applyFixedOperator.rightRegister);
        const ArithmeticResult arithmeticResult =
            this->arithmetic.applyFixed(applyFixedOperator.binaryOperator, leftValue, rightValue);
        if (arithmeticResult.arithmeticError == ArithmeticError::overflow) {
            return this->runtimeError(RuntimeErrorKind::overflow, leftValue, rightValue);
        }
        if (arithmeticResult.arithmeticError == ArithmeticError::divisionByZero) {
            return this->runtimeError(RuntimeErrorKind::divisionByZero, leftValue, rightValue);
        }
        this->registerAt(applyFixedOperator.targetRegister) = arithmeticResult.value;
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const Jump& jump) {
        this->nextInstruction = jump.targetInstruction;
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const JumpIfFalse& jumpIfFalse) {
        if (this->registerAt(jumpIfFalse.conditionRegister) == 0) {
            this->nextInstruction = jumpIfFalse.targetInstruction;
        }
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const JumpIfTrue& jumpIfTrue) {
        if (this->registerAt(jumpIfTrue.conditionRegister) != 0) {
            this->nextInstruction = jumpIfTrue.targetInstruction;
        }
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const CallFunction& callFunction) {
        const FunctionEntry& functionEntry = this->functionTable.at(callFunction.functionId);
        const std::span<const std::int32_t> arguments =
            this->registerRange(callFunction.firstArgumentRegister, callFunction.argumentCount);
        if (arguments.size() != functionEntry.parameters.size()) {
            throw std::logic_error("a call with another number of arguments than its function has parameters");
        }
        for (std::size_t argumentNumber = 0; argumentNumber < arguments.size(); ++argumentNumber) {
            const std::optional<Range>& range = functionEntry.parameters[argumentNumber].range;
            const std::int32_t argument = arguments[argumentNumber];
            if (range && !range->contains(argument)) {
                return this->runtimeError(RuntimeErrorKind::outOfRange,
                                          argument,
                                          static_cast<std::int32_t>(argumentNumber));
            }
        }
        std::int32_t result = 0;
        if (functionEntry.builtin == Builtin::none) {
            result = this->engineFunctions.call(this->program, callFunction.functionId, arguments);
            // An event this call raised was refused (too deep): this run is the innermost one.
            if (const std::optional<FunctionId> refusedEvent = this->runNesting.refusedEvent) {
                this->runNesting.refusedEvent.reset();
                return this->runtimeError(RuntimeErrorKind::eventDepth,
                                          static_cast<std::int32_t>(maximumNestedRuns),
                                          static_cast<std::int32_t>(*refusedEvent));
            }
        } else {
            result = this->callBuiltin(functionEntry.builtin, arguments);
        }
        this->registerAt(callFunction.targetRegister) = result;
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const Halt&) {
        this->halted = true;
        return std::nullopt;
    }

    std::optional<RuntimeError> ExecutionRun::execute(const Suspend& suspend) {
        const std::int32_t seconds = this->registerAt(suspend.secondsRegister);
        const std::optional<std::uint32_t> frames = this->arithmetic.waitFrames(seconds);
        if (!frames) {
            return this->runtimeError(RuntimeErrorKind::outOfRange, seconds, 0);
        }
        if (this->process.suspendedRuns.size() >= maximumSuspendedRuns) {
            return this->runtimeError(RuntimeErrorKind::tooManyWaits,
                                      static_cast<std::int32_t>(maximumSuspendedRuns),
                                      0);
        }
        if (!this->triggerIndex) {
            throw std::logic_error("a wait outside a trigger's actions");
        }
        this->process.suspendedRuns.push_back(
            SuspendedRun{*this->triggerIndex, this->nextInstruction, this->frame + *frames, this->eventResponses});
        this->halted = true;
        return std::nullopt;
    }

    std::int32_t ExecutionRun::callBuiltin(Builtin builtin, std::span<const std::int32_t> arguments) {
        switch (builtin) {
            case Builtin::minimum:
                return this->arithmetic.minimum(arguments[0], arguments[1]);
            case Builtin::maximum:
                return this->arithmetic.maximum(arguments[0], arguments[1]);
            case Builtin::clamp:
                return this->arithmetic.clamp(arguments[0], arguments[1], arguments[2]);
            case Builtin::distance:
                return this->arithmetic.distance(arguments[0], arguments[1]);
            case Builtin::fixedOfInteger:
                return this->arithmetic.fixedOfInteger(arguments[0]);
            case Builtin::degreesToRadians:
                return this->arithmetic.degreesToRadians(arguments[0]);
            case Builtin::radiansToDegrees:
                return this->arithmetic.radiansToDegrees(arguments[0]);
            case Builtin::enableTrigger:
                this->process.triggerStates.at(static_cast<std::size_t>(arguments[0])).on = arguments[1] != 0;
                return 0;
            default:
                throw std::logic_error("a builtin the compiler does not call");
        }
    }

    RuntimeError ExecutionRun::runtimeError(RuntimeErrorKind runtimeErrorKind,
                                            std::int32_t firstOperand,
                                            std::int32_t secondOperand) const {
        return RuntimeError{runtimeErrorKind, this->frame, this->currentInstruction, firstOperand, secondOperand};
    }

    std::int32_t& ExecutionRun::registerAt(std::uint32_t registerIndex) {
        return this->registers.at(registerIndex);
    }

    std::span<const std::int32_t> ExecutionRun::registerRange(std::uint32_t firstRegister, std::uint32_t count) {
        if (count == 0) {
            return {};
        }
        // .at() throws for a range past the registers; the span is then within them.
        this->registers.at(firstRegister + count - 1);
        return std::span<const std::int32_t>(this->registers).subspan(firstRegister, count);
    }
}
